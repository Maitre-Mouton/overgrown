#!/bin/bash
# Builds dist/Overgrown-<version>-beta-mac.dmg: a disk image holding an installer for the
# VST3 and the AU (Apple Silicon + Intel), and a short read-me.
#
#   cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DOVERGROW_BUILD_TESTS=OFF
#   cmake --build build-release -j --target Overgrow_VST3 Overgrow_AU
#   tools/make_installer.sh [build-dir]          (default: build-release)
#
# The installer is not signed with an Apple Developer ID, so on first open macOS asks the
# user to allow it (System Settings > Privacy & Security > Open Anyway); the read-me says how.
set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${1:-$REPO/build-release}"
ART="$BUILD/Overgrow_artefacts/Release"
VERSION="$(sed -n 's/^project(Overgrow VERSION \([0-9.]*\).*/\1/p' "$REPO/CMakeLists.txt")"
NAME="Overgrown-$VERSION-beta-mac"
OUT="$REPO/dist"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

VST3="$ART/VST3/Overgrown.vst3"
AU="$ART/AU/Overgrown.component"
for b in "$VST3" "$AU"; do
    [ -d "$b" ] || { echo "Missing $b: build the plugin first (see the top of this script)." >&2; exit 1; }
    { lipo "$b/Contents/MacOS/Overgrown" -verify_arch arm64 && lipo "$b/Contents/MacOS/Overgrown" -verify_arch x86_64; } \
        || { echo "$b is not universal: configure with -DCMAKE_OSX_ARCHITECTURES=\"arm64;x86_64\"." >&2; exit 1; }
    codesign --verify --strict "$b"
done

# One component package per format.
mkdir -p "$WORK/pkgs" "$WORK/scripts-au" "$WORK/res" "$WORK/dmg"
build_component() { # format bundle install-location [scripts]
    local fmt="$1" bundle="$2" loc="$3" scripts="${4:-}"
    mkdir -p "$WORK/root-$fmt"
    ditto "$bundle" "$WORK/root-$fmt/$(basename "$bundle")"
    # Not relocatable: otherwise Installer "updates" any other Overgrown bundle it can find
    # (a build folder, a copy in Downloads) instead of putting it in the plug-in folder.
    pkgbuild --analyze --root "$WORK/root-$fmt" "$WORK/$fmt.plist" >/dev/null
    /usr/libexec/PlistBuddy -c "Add :0:BundleIsRelocatable bool false" "$WORK/$fmt.plist"
    # Betas share a version number: always replace what is there.
    /usr/libexec/PlistBuddy -c "Set :0:BundleIsVersionChecked false" "$WORK/$fmt.plist"
    pkgbuild --root "$WORK/root-$fmt" --component-plist "$WORK/$fmt.plist" \
        --identifier "com.overgrown.plugin.$fmt" --version "$VERSION" \
        --install-location "$loc" ${scripts:+--scripts "$scripts"} \
        "$WORK/pkgs/Overgrown-$fmt.pkg" >/dev/null
}

# Before 0.1.1 the plug-in was called Overgrow, with the same plug-in IDs: remove that bundle
# from the folder being installed into, or hosts would list the plug-in twice.
mkdir -p "$WORK/scripts-vst3"
for dir in "$WORK/scripts-vst3" "$WORK/scripts-au"; do
    cat > "$dir/preinstall" <<'SH'
#!/bin/sh
# $2 is the folder the plug-in is installed into.
rm -rf "$2/Overgrow.vst3" "$2/Overgrow.component"
exit 0
SH
    chmod +x "$dir/preinstall"
done

cat > "$WORK/scripts-au/postinstall" <<'SH'
#!/bin/sh
# Lets hosts see the new Audio Unit without logging out.
killall -9 AudioComponentRegistrar 2>/dev/null || true
exit 0
SH
chmod +x "$WORK/scripts-au/postinstall"

build_component vst3 "$VST3" "/Library/Audio/Plug-Ins/VST3" "$WORK/scripts-vst3"
build_component au "$AU" "/Library/Audio/Plug-Ins/Components" "$WORK/scripts-au"

cat > "$WORK/res/welcome.html" <<HTML
<html><body style="font-family: -apple-system, Helvetica; font-size: 13px;">
<h2>Overgrown $VERSION beta</h2>
<p>A generative audio effect that grows a living soundscape around anything you play.</p>
<p>This installs the <b>VST3</b> and <b>Audio Unit</b> versions for Apple Silicon and Intel Macs (macOS 12 or later).</p>
<p>Overgrown plays straight away with a built-in kit of sounds made with Stable Audio Open Small.
Generating new sounds live on your Mac is optional: see <i>AI sounds</i> in the README on GitHub.</p>
<p style="color: #777;">Powered by Stability AI. Built with JUCE.</p>
</body></html>
HTML

cat > "$WORK/res/conclusion.html" <<'HTML'
<html><body style="font-family: -apple-system, Helvetica; font-size: 13px;">
<h2>Overgrown is installed</h2>
<p>Quit and reopen your DAW if it was open, then look for <b>Overgrown</b> in your audio effects
(manufacturer: Overgrown).</p>
<p>Turn the big Overgrown knob up and play.</p>
<p>Source, AI sounds setup and updates: <b>github.com/Maitre-Mouton/overgrown</b></p>
</body></html>
HTML

cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>Overgrown $VERSION beta</title>
    <welcome file="welcome.html" mime-type="text/html"/>
    <conclusion file="conclusion.html" mime-type="text/html"/>
    <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_localSystem="true" enable_currentUserHome="true"/>
    <allowed-os-versions><os-version min="12.0"/></allowed-os-versions>
    <choices-outline>
        <line choice="vst3"/>
        <line choice="au"/>
    </choices-outline>
    <choice id="vst3" title="VST3" description="For Ableton Live, Bitwig, Reaper, Cubase, FL Studio and most other DAWs.">
        <pkg-ref id="com.overgrown.plugin.vst3"/>
    </choice>
    <choice id="au" title="Audio Unit" description="For Logic Pro, GarageBand, and other DAWs that use Audio Units.">
        <pkg-ref id="com.overgrown.plugin.au"/>
    </choice>
    <pkg-ref id="com.overgrown.plugin.vst3" version="$VERSION" onConclusion="none">Overgrown-vst3.pkg</pkg-ref>
    <pkg-ref id="com.overgrown.plugin.au" version="$VERSION" onConclusion="none">Overgrown-au.pkg</pkg-ref>
</installer-gui-script>
XML

productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" \
    --package-path "$WORK/pkgs" "$WORK/dmg/Install Overgrown.pkg" >/dev/null

cat > "$WORK/dmg/Read Me First.txt" <<TXT
Overgrown $VERSION beta
A generative audio effect that grows a living soundscape around anything you play.
VST3 and Audio Unit, macOS 12 or later, Apple Silicon and Intel.

INSTALL
1. Double-click "Install Overgrown.pkg" and follow the steps.
2. If macOS says it can't verify the developer (this beta isn't signed by Apple yet):
   click Done, open System Settings > Privacy & Security, scroll down, click "Open Anyway"
   next to "Install Overgrown.pkg" and confirm. Then run the installer again.
3. Quit and reopen your DAW. Overgrown is in your audio effects (manufacturer: Overgrown).
   Overgrown used to be called Overgrow: the installer replaces the old version, and your
   projects that used it open with Overgrown.

AI SOUNDS (optional)
Overgrown plays straight away with a built-in kit of sounds made with Stable Audio Open Small.
To have it generate new sounds live on your Mac, follow "AI sounds" in the README:
https://github.com/Maitre-Mouton/overgrown#ai-sounds-stability-ai-stable-audio-open-small

UNINSTALL
Delete Overgrown.vst3 from /Library/Audio/Plug-Ins/VST3 and Overgrown.component from
/Library/Audio/Plug-Ins/Components (or from the same folders in your home Library if you
installed it for yourself only).

Powered by Stability AI. Built with JUCE.
https://github.com/Maitre-Mouton/overgrown
TXT

mkdir -p "$OUT"
rm -f "$OUT/$NAME.dmg"
hdiutil create -volname "Overgrown $VERSION beta" -srcfolder "$WORK/dmg" -ov -format UDZO "$OUT/$NAME.dmg" >/dev/null
echo "$OUT/$NAME.dmg"

#!/bin/bash
# Builds the Mac installers, as disk images holding an installer package and a short read-me:
#
#   dist/Overgrown-<version>-beta-mac.dmg              the VST3 and the AU (Apple Silicon + Intel)
#   dist/Overgrown-Generative-Edition-<version>-beta-mac.dmg   the same plus the AI runtime (Python + the
#                                                      Stable Audio model, Apple Silicon only), so
#                                                      AI sounds work with nothing else to install
#
#   cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DOVERGROW_BUILD_TESTS=OFF
#   cmake --build build-release -j --target Overgrow_VST3 Overgrow_AU
#   tools/make_installer.sh [build-dir]                       (default: build-release)
#   tools/make_ai_runtime.sh && tools/make_installer.sh --ai build-ai/Runtime [build-dir]
#
# The installers are not signed with an Apple Developer ID, so on first open macOS asks the
# user to allow them (System Settings > Privacy & Security > Open Anyway); the read-me says how.
set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
RUNTIME=""
if [ "${1:-}" = "--ai" ]; then
    RUNTIME="$(cd "$2" && pwd)"
    shift 2
fi
BUILD="${1:-$REPO/build-release}"
ART="$BUILD/Overgrow_artefacts/Release"
VERSION="$(sed -n 's/^project(Overgrow VERSION \([0-9.]*\).*/\1/p' "$REPO/CMakeLists.txt")"
if [ -n "$RUNTIME" ]; then
    NAME="Overgrown-Generative-Edition-$VERSION-beta-mac"
    TITLE="Overgrown Generative Edition $VERSION beta"
else
    NAME="Overgrown-$VERSION-beta-mac"
    TITLE="Overgrown $VERSION beta"
fi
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
if [ -n "$RUNTIME" ]; then
    for f in python/bin/python3 overgrow_gen.py hf-cache LICENSE-Stability-AI-Community.md NOTICE.txt; do
        [ -e "$RUNTIME/$f" ] || { echo "$RUNTIME has no $f: run tools/make_ai_runtime.sh." >&2; exit 1; }
    done
fi

# One component package per part.
mkdir -p "$WORK/pkgs" "$WORK/scripts-vst3" "$WORK/scripts-au" "$WORK/scripts-ai" "$WORK/res" "$WORK/dmg"
build_component() { # id root install-location scripts
    local id="$1" root="$2" loc="$3" scripts="$4"
    # Not relocatable: otherwise Installer "updates" any copy of a bundle it can find elsewhere
    # (a build folder, a copy in Downloads) instead of installing where it should.
    pkgbuild --analyze --root "$root" "$WORK/$id.plist" >/dev/null
    local i=0
    while /usr/libexec/PlistBuddy -c "Print :$i" "$WORK/$id.plist" >/dev/null 2>&1; do
        /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$WORK/$id.plist" 2>/dev/null \
            || /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$WORK/$id.plist"
        # Betas share a version number: always replace what is there.
        /usr/libexec/PlistBuddy -c "Set :$i:BundleIsVersionChecked false" "$WORK/$id.plist" 2>/dev/null || true
        i=$((i + 1))
    done
    pkgbuild --root "$root" --component-plist "$WORK/$id.plist" \
        --identifier "com.overgrown.plugin.$id" --version "$VERSION" \
        --install-location "$loc" --scripts "$scripts" \
        "$WORK/pkgs/Overgrown-$id.pkg" >/dev/null
}

# Before 0.1.1 the plug-in was called Overgrow, with the same plug-in IDs: remove that bundle
# from the folder being installed into, or hosts would list the plug-in twice.
for dir in "$WORK/scripts-vst3" "$WORK/scripts-au"; do
    cat > "$dir/preinstall" <<'SH'
#!/bin/sh
# $2 is the folder the plug-in is installed into.
rm -rf "$2/Overgrow.vst3" "$2/Overgrow.component"
exit 0
SH
done
cat > "$WORK/scripts-au/postinstall" <<'SH'
#!/bin/sh
# Lets hosts see the new Audio Unit without logging out.
killall -9 AudioComponentRegistrar 2>/dev/null || true
exit 0
SH
cat > "$WORK/scripts-ai/preinstall" <<'SH'
#!/bin/sh
# $2 is the runtime folder: start clean, so nothing from an older runtime is left behind.
case "$2" in
    */Overgrown/Runtime) rm -rf "$2" ;;
esac
exit 0
SH
chmod +x "$WORK"/scripts-*/*

mkdir -p "$WORK/root-vst3" "$WORK/root-au"
ditto "$VST3" "$WORK/root-vst3/Overgrown.vst3"
ditto "$AU" "$WORK/root-au/Overgrown.component"
build_component vst3 "$WORK/root-vst3" "/Library/Audio/Plug-Ins/VST3" "$WORK/scripts-vst3"
build_component au "$WORK/root-au" "/Library/Audio/Plug-Ins/Components" "$WORK/scripts-au"

AI_CHOICE_LINE=""
AI_CHOICE=""
AI_LICENSE=""
if [ -n "$RUNTIME" ]; then
    build_component ai "$RUNTIME" "/Library/Application Support/Overgrown/Runtime" "$WORK/scripts-ai"
    AI_SIZE="$(du -sh "$RUNTIME" | cut -f1)"
    cp "$RUNTIME/LICENSE-Stability-AI-Community.md" "$WORK/res/license.txt"
    AI_LICENSE='<license file="license.txt" mime-type="text/plain"/>'
    AI_CHOICE_LINE='<line choice="ai"/>'
    AI_CHOICE="<choice id=\"ai\" title=\"AI sounds (Stable Audio Open Small)\" start_selected=\"appleSilicon()\" start_enabled=\"appleSilicon()\"
            description=\"Lets Overgrown write new sounds on your Mac while you play, offline: Python and the Stable Audio Open Small model ($AI_SIZE). Apple Silicon only.\">
        <pkg-ref id=\"com.overgrown.plugin.ai\"/>
    </choice>
    <pkg-ref id=\"com.overgrown.plugin.ai\" version=\"$VERSION\" onConclusion=\"none\">Overgrown-ai.pkg</pkg-ref>"
fi

if [ -n "$RUNTIME" ]; then
    AI_WELCOME="<p>It also installs <b>AI sounds</b>: the Stable Audio Open Small model and everything it needs, so Overgrown
writes new sounds on your Mac while you play. Nothing is downloaded and no account is needed. AI sounds need an
Apple Silicon Mac (M1 or later); on an Intel Mac, Overgrown plays its built-in sounds.</p>
<p>The next screen shows the model's license (Stability AI Community License).</p>"
else
    AI_WELCOME="<p>Overgrown plays straight away with a built-in kit of sounds made with Stable Audio Open Small.
For AI sounds generated live on your Mac, install the <b>Overgrown Generative Edition</b> instead.</p>"
fi

cat > "$WORK/res/welcome.html" <<HTML
<html><body style="font-family: -apple-system, Helvetica; font-size: 13px;">
<h2>$TITLE</h2>
<p>A generative audio effect that grows a living soundscape around anything you play.</p>
<p>This installs the <b>VST3</b> and <b>Audio Unit</b> versions for Apple Silicon and Intel Macs (macOS 12 or later).</p>
$AI_WELCOME
<p style="color: #777;">Powered by Stability AI. Built with JUCE.</p>
</body></html>
HTML

cat > "$WORK/res/conclusion.html" <<'HTML'
<html><body style="font-family: -apple-system, Helvetica; font-size: 13px;">
<h2>Overgrown is installed</h2>
<p>Quit and reopen your DAW if it was open, then look for <b>Overgrown</b> in your audio effects
(manufacturer: Overgrown).</p>
<p>Turn the big Overgrown knob up and play.</p>
<p>Source and updates: <b>github.com/Maitre-Mouton/overgrown</b></p>
</body></html>
HTML

cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>$TITLE</title>
    <welcome file="welcome.html" mime-type="text/html"/>
    $AI_LICENSE
    <conclusion file="conclusion.html" mime-type="text/html"/>
    <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_localSystem="true" enable_currentUserHome="true"/>
    <allowed-os-versions><os-version min="12.0"/></allowed-os-versions>
    <script>
        function appleSilicon() { return system.sysctl('hw.optional.arm64') == 1; }
    </script>
    <choices-outline>
        <line choice="vst3"/>
        <line choice="au"/>
        $AI_CHOICE_LINE
    </choices-outline>
    <choice id="vst3" title="VST3" description="For Ableton Live, Bitwig, Reaper, Cubase, FL Studio and most other DAWs.">
        <pkg-ref id="com.overgrown.plugin.vst3"/>
    </choice>
    <choice id="au" title="Audio Unit" description="For Logic Pro, GarageBand, and other DAWs that use Audio Units.">
        <pkg-ref id="com.overgrown.plugin.au"/>
    </choice>
    <pkg-ref id="com.overgrown.plugin.vst3" version="$VERSION" onConclusion="none">Overgrown-vst3.pkg</pkg-ref>
    <pkg-ref id="com.overgrown.plugin.au" version="$VERSION" onConclusion="none">Overgrown-au.pkg</pkg-ref>
    $AI_CHOICE
</installer-gui-script>
XML

productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" \
    --package-path "$WORK/pkgs" "$WORK/dmg/Install Overgrown.pkg" >/dev/null
rm -rf "$WORK/pkgs" "$WORK/root-vst3" "$WORK/root-au" # free the space before the disk image copies it again

if [ -n "$RUNTIME" ]; then
    AI_README="AI SOUNDS
This installer includes AI sounds: the Stable Audio Open Small model and everything it needs.
Overgrown writes new sounds on your Mac while you play, offline, with no account to create.
Turn on \"AI sounds\" at the top of the plug-in. Needs an Apple Silicon Mac (M1 or later);
on an Intel Mac, Overgrown plays its built-in sounds."
    AI_UNINSTALL="
To remove AI sounds, delete /Library/Application Support/Overgrown/Runtime (or the same folder in
your home Library)."
else
    AI_README="AI SOUNDS
Overgrown plays straight away with a built-in kit of sounds made with Stable Audio Open Small.
For AI sounds generated live on your Mac, get the Overgrown Generative Edition (Apple Silicon):
https://github.com/Maitre-Mouton/overgrown/releases"
    AI_UNINSTALL=""
fi

cat > "$WORK/dmg/Read Me First.txt" <<TXT
$TITLE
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

$AI_README

UNINSTALL
Delete Overgrown.vst3 from /Library/Audio/Plug-Ins/VST3 and Overgrown.component from
/Library/Audio/Plug-Ins/Components (or from the same folders in your home Library if you
installed it for yourself only).$AI_UNINSTALL

Powered by Stability AI. Built with JUCE.
https://github.com/Maitre-Mouton/overgrown
TXT

mkdir -p "$OUT"
rm -f "$OUT/$NAME.dmg"
# LZFSE (macOS 10.11+): the package inside is compressed already, this keeps the image quick to open.
hdiutil create -volname "$TITLE" -srcfolder "$WORK/dmg" -ov -format ULFO "$OUT/$NAME.dmg" >/dev/null
echo "$OUT/$NAME.dmg"

#!/bin/bash
# Builds the AI runtime that the Generative installer puts in
# /Library/Application Support/Overgrown/Runtime (Apple Silicon only):
#
#   python/           a standalone Python 3.10 (uv's python-build-standalone, which can be moved,
#                     unlike a venv) with stable-audio-tools and its dependencies
#   overgrow_gen.py   the daemon
#   hf-cache/         Stable Audio Open Small and the T5 text encoder, packed by
#                     tools/pack_ai_models.py; the daemon loads them offline from here
#   LICENSE-Stability-AI-Community.md, NOTICE.txt
#
# Needs uv, and the model downloaded once on this machine (generator/setup_generator.sh --model).
#   tools/make_ai_runtime.sh [out-dir]          (default: build-ai/Runtime)
set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$REPO/build-ai/Runtime}"
HUB="${HF_HUB_CACHE:-$HOME/.cache/huggingface/hub}"

[ "$(uname -m)" = "arm64" ] || { echo "Build the runtime on an Apple Silicon Mac." >&2; exit 1; }
command -v uv >/dev/null || { echo "uv is needed (brew install uv)." >&2; exit 1; }
[ -d "$HUB/models--stabilityai--stable-audio-open-small" ] \
    || { echo "The model isn't downloaded: run generator/setup_generator.sh --model first." >&2; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT"

# 1. Python. cp -c clones on APFS, so the copy costs no disk until something changes.
uv python install 3.10 >/dev/null
FOUND="$(uv python find --python-preference only-managed 3.10)"
PYHOME="$(cd "$(dirname "$FOUND")/.." && pwd -P)"
cp -cR "$PYHOME" "$OUT/python"
rm -f "$OUT/python/lib/python3.10/EXTERNALLY-MANAGED"   # it's ours to install into
rm -rf "$OUT/python/lib/python3.10/test" "$OUT/python/lib/python3.10/idlelib" "$OUT/python/lib/python3.10/tkinter" \
       "$OUT/python/lib/python3.10/turtledemo"
PY="$OUT/python/bin/python3"

# 2. Packages, pinned like generator/setup_generator.sh.
uv pip install --python "$PY" --link-mode clone --quiet "stable-audio-tools==0.0.20" "numpy<2" "pytorch_lightning==2.5.5"
"$PY" "$REPO/generator/fix_macos_binaries.py" "$OUT/python/lib/python3.10/site-packages"

# 3. The daemon.
cp "$REPO/generator/overgrow_gen.py" "$OUT/overgrow_gen.py"

# 4. The models.
"$PY" "$REPO/tools/pack_ai_models.py" "$HUB" "$OUT/hf-cache"

# 5. The model's license, which the installer also shows, and the notice it asks for.
"$PY" - "$OUT/LICENSE-Stability-AI-Community.md" <<'PY'
import shutil, sys
from huggingface_hub import hf_hub_download
shutil.copyfile(hf_hub_download("stabilityai/stable-audio-open-small", "LICENSE"), sys.argv[1])
PY
cat > "$OUT/NOTICE.txt" <<'TXT'
This Stability AI Model is licensed under the Stability AI Community License, Copyright (c) Stability AI Ltd. All Rights Reserved.
Powered by Stability AI.

The model is Stable Audio Open Small (https://huggingface.co/stabilityai/stable-audio-open-small),
stored here in half precision. Its text encoder is the encoder of T5-base by Google
(https://huggingface.co/t5-base), Apache License 2.0.
TXT

find "$OUT" -name __pycache__ -type d -prune -exec rm -rf {} +
du -sh "$OUT" "$OUT/python" "$OUT/hf-cache"

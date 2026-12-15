#!/usr/bin/env python3
"""
Packs the models the generator needs into a small offline Hugging Face cache, for the
Generative installer (see tools/make_ai_runtime.sh):

  - Stable Audio Open Small, in half precision (stable-audio-tools loads it back into float32);
  - only the encoder of T5-base, the text encoder it conditions on, in half precision
    (stable-audio-tools runs it in float16 anyway).

About 1 GB instead of 2.6 GB. The layout (models--*/refs/main, models--*/snapshots/<rev>/) is a
Hugging Face cache, so the daemon finds it with HF_HUB_CACHE and HF_HUB_OFFLINE=1.

Usage: pack_ai_models.py <source hub cache> <output hub cache>
Needs the models downloaded once on this machine (generator/setup_generator.sh --model).
"""

import shutil
import sys
from pathlib import Path

import torch
from safetensors.torch import load_file, save_file

FP16_MAX = 65504.0


def snapshot(hub, repo):
    folder = hub / ("models--" + repo.replace("/", "--"))
    rev = (folder / "refs" / "main").read_text().strip()
    return folder, rev, folder / "snapshots" / rev


def pack(src_hub, dst_hub, repo, files, keep=lambda key: True):
    folder, rev, snap = snapshot(src_hub, repo)
    out_snap = dst_hub / folder.name / "snapshots" / rev
    out_snap.mkdir(parents=True, exist_ok=True)
    (dst_hub / folder.name / "refs").mkdir(exist_ok=True)
    (dst_hub / folder.name / "refs" / "main").write_text(rev)
    for name in files:
        shutil.copyfile(snap / name, out_snap / name)  # follows the cache's links into blobs/

    tensors = load_file(snap / "model.safetensors")
    packed, kept_full = {}, 0
    for key, value in tensors.items():
        if not keep(key):
            continue
        if value.is_floating_point() and value.abs().max().item() < FP16_MAX:
            packed[key] = value.to(torch.float16).contiguous()
        else:
            packed[key] = value.contiguous()
            kept_full += value.is_floating_point()
    save_file(packed, out_snap / "model.safetensors", metadata={"format": "pt"})
    size = (out_snap / "model.safetensors").stat().st_size / 1e6
    print(f"{repo}: {len(packed)} of {len(tensors)} tensors, {kept_full} kept at full precision, {size:.0f} MB")


def main():
    src_hub, dst_hub = Path(sys.argv[1]), Path(sys.argv[2])
    pack(src_hub, dst_hub, "stabilityai/stable-audio-open-small", ["model_config.json", "base_model_config.json"])
    pack(src_hub, dst_hub, "t5-base", ["config.json", "spiece.model", "tokenizer.json"],
         keep=lambda key: key == "shared.weight" or key.startswith("encoder."))


if __name__ == "__main__":
    main()

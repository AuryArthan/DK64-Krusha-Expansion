#!/usr/bin/env python3
"""Verify the player-owned USA ROM and v1.2.2 patch before preparing build inputs."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "installer"))
from assemble import apply_bps, verified

rom_path, patch_path = map(Path, sys.argv[1:])
clean = verified(rom_path.read_bytes(),
    "b6347d9f1f75d38a88d829b4f80b1acf0d93344170a5fbe9546c484dae416ce3", "Clean USA ROM")
patch = verified(patch_path.read_bytes(),
    "7268d2b49b996ba3556405968e043669f6032194300d09239a202da92cb1e556", "v1.2.2 patch")
expanded = verified(apply_bps(clean, patch),
    "7bdff379b297b5f94dc06ddf187dcb9f9c6bab9b7f05b06000c5abccc9777f9f", "Expanded ROM")
inputs = root / "build/inputs"
inputs.mkdir(parents=True, exist_ok=True)
(inputs / "baserom.us.z64").write_bytes(clean)
(inputs / "expanded.z64").write_bytes(expanded)
(inputs / "source.bps").write_bytes(patch)
subprocess.run([sys.executable,
    root / "upstream/rekongpiled/lib/dk64_decomp/tools/generate_decompressed_rom.py"],
    cwd=inputs, check=True)

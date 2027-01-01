#!/usr/bin/env python3
"""Verify the player-owned USA ROM and v1.2.3 patch before preparing build inputs."""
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
    "b95e8902cf8673f628a2407d7d6b85e841c36ced22970b41d0493a5156f921ab", "v1.2.3 patch")
expanded = verified(apply_bps(clean, patch),
    "5eb93b95c3931aa5b58b5dbb7ed38321ed0e6916cd96371020ad46127fc7cb43", "Expanded ROM")
inputs = root / "build/inputs"
inputs.mkdir(parents=True, exist_ok=True)
(inputs / "baserom.us.z64").write_bytes(clean)
(inputs / "expanded.z64").write_bytes(expanded)
(inputs / "source.bps").write_bytes(patch)
subprocess.run([sys.executable,
    root / "upstream/rekongpiled/lib/dk64_decomp/tools/generate_decompressed_rom.py"],
    cwd=inputs, check=True)

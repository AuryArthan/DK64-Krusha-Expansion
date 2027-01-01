# Build the Rekongpiled mod

The source build uses Python 3.11 or newer with Pillow, Git, Bash, patch, tar, LLVM 19 Clang and LLD with MIPS support, CMake 3.20 or newer, a C/C++ toolchain with C++20, and GNU readelf. The reference build used Clang 19.1.1 and the pinned RecompModTool on Linux x86-64.

From the main source checkout, fetch the ROM hack tag and enter this directory.

```sh
git fetch origin tag v1.2.0
cd rekongpiled-mod
./tools/checkout-sources.sh
cmake -S upstream/n64recomp -B build/toolchain -DCMAKE_BUILD_TYPE=Release
cmake --build build/toolchain --parallel 4 --target RecompModTool
DK64_ROM="/path/to/Donkey Kong 64 (USA).z64" ./tools/build-mod.sh
```

By default the build uses `../release-assets/v1.2.3/DK64-Krusha-Expansion.bps`. Set `KRUSHA_PATCH` to an absolute path if your copy of that patch is elsewhere. The build extracts the original asset generators, data, and C sources from the original **v1.2.0** tag into its ignored build directory. You can point `KRUSHA_ROM_SOURCE` to an existing checkout of that exact tagged source instead.

Keep the mod directory inside the project when building. Both editions build the Adventure model from the current checkout’s `../assets/krusha/adventure-model.vcdiff` using `../build/adventure_model.py`. They also share `../build/krusha_barrel_motion.py` for tag barrel transitions and `../build/fairy_stars.py` for the Banana Fairy effect.

If the checked-out dependencies already exist outside this project, place symlinks to the pinned trees at `upstream/rekongpiled`, `upstream/n64recomp`, and `upstream/tag-anywhere`. You can reuse compiled tools by passing `CLANG_MIPS`, `LLD_MIPS`, and `RECOMP_MOD_TOOL` as environment variables with the tools’ absolute paths. `PYTHON` selects the Python interpreter for the compiler build. No Rekongpiled executable build is needed for an external mod.

The build writes `build/prototype/krusha-expansion.nrm`. Install that local file in the stock player to test. The published release includes the `.nrm` directly.

To reproduce and verify the optional local assembly kit, run the following from the same directory.

```sh
python3 tools/make-local-kit.py
python3 tools/test-local-kit.py
```

The kit is written to `build/local-kit/krusha-expansion-rekongpiled-v1.0.3.zip`. Its recipe strips locally sourced assets and reused native code from the compiler’s executable template. The portable test reconstructs the four NRM members in a clean directory, compares them with the compiler output, checks that a second run preserves an existing output, and rejects mismatched ROM and BPS input. NRM comparisons use the members, since compiler archives can have different timestamps.

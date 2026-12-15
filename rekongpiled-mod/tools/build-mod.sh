#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
dest=build/prototype
rom="${DK64_ROM:-$PWD/../rom/dk64.z64}"
patch_file="${KRUSHA_PATCH:-$PWD/../release-assets/v1.2.1/DK64-Krusha-Expansion.bps}"
clang="${CLANG_MIPS:-clang-19}"
linker="${LLD_MIPS:-ld.lld-19}"
mod_tool="${RECOMP_MOD_TOOL:-$PWD/build/toolchain/RecompModTool}"
python="${PYTHON:-python3}"
if [[ -z ${KRUSHA_ROM_SOURCE:-} ]]; then
    rom_sources="$PWD/build/rom-source-v1.2.0"
    if [[ ! -f $rom_sources/.source-commit ]]; then
        tag=v1.2.0
        commit=$(git -C .. rev-parse "$tag^{commit}")
        if [[ $commit != dccc48c9dd536bd8b19dcdec97822e72efa08c99 ]]; then
            echo "Expected the published Krusha Expansion $tag source commit." >&2
            exit 1
        fi
        mkdir -p "$rom_sources"
        git -C .. archive "$commit" assets bin/Nintendo_Krusha.png build data include src | tar -xf - -C "$rom_sources"
        printf '%s\n' "$commit" > "$rom_sources/.source-commit"
    fi
    KRUSHA_ROM_SOURCE="$rom_sources"
fi
export KRUSHA_ROM_SOURCE
"$python" tools/prepare-rom-inputs.py "$rom" "$patch_file"
mkdir -p "$dest"
"$python" src/assets.py
flags=(-target mips -mips2 -mabi=32 -G0 -mno-abicalls -fno-pic -O2 -ffreestanding -fno-builtin -I upstream/tag-anywhere/include -I "$dest")
"$clang" "${flags[@]}" -c "$dest/assets.S" -o "$dest/assets.o"
"$clang" "${flags[@]}" -c "$dest/native.S" -o "$dest/native.o"
"$clang" "${flags[@]}" -c src/game.c -o "$dest/game.o"
"$clang" "${flags[@]}" -c src/funky.c -o "$dest/funky.o"
"$clang" "${flags[@]}" -c src/gb-roster.c -o "$dest/gb-roster.o"
"$clang" "${flags[@]}" -c src/cage.c -o "$dest/cage.o"
"$clang" "${flags[@]}" -c src/opacity.c -o "$dest/opacity.o"
rom_source="$KRUSHA_ROM_SOURCE"
prisonflags=(-iquote "$rom_source/src" -iquote "$rom_source/include" -D_LANGUAGE_C -DF3DEX_GBI_2 -I upstream/rekongpiled/lib/dk64_decomp/include/2.0L -include src/prison/bridge.h)
"$clang" "${flags[@]}" "${prisonflags[@]}" -mno-check-zero-division -DwidescreenPauseSprite=func_global_asm_806AB4EC -DwidescreenPauseFraction=func_global_asm_806AA09C -DwidescreenImage=displayImage -c "$rom_source/src/krusha_recruitment_pause.c" -o "$dest/colored-keys.o"
"$clang" "${flags[@]}" "${prisonflags[@]}" -c "$dest/krusha_prison.c" -o "$dest/krusha_prison.o"
"$clang" "${flags[@]}" "${prisonflags[@]}" -c "$rom_source/src/krusha_prison_visit.c" -o "$dest/krusha_prison_visit.o"
"$clang" "${flags[@]}" "${prisonflags[@]}" -c src/prison/room.c -o "$dest/room.o"
"$clang" "${flags[@]}" "${prisonflags[@]}" -c src/prison/scene.c -o "$dest/scene.o"
"$clang" "${flags[@]}" -c "$rom_source/src/krusha_prison_turnin.c" -o "$dest/turnin.o"
for unit in audio move stage framing candy; do
    "$clang" "${flags[@]}" -iquote "$rom_source/include" -D_LANGUAGE_C -DF3DEX_GBI_2 -I upstream/rekongpiled/lib/dk64_decomp/include/2.0L \
        -I "$rom_source/include" -I "$rom_source/assets/krusha" -c "src/roar/$unit.c" -o "$dest/$unit.o"
done
"$clang" "${flags[@]}" -iquote "$rom_source/include" -D_LANGUAGE_C -DF3DEX_GBI_2 -I upstream/rekongpiled/lib/dk64_decomp/include/2.0L -c src/encounter.c -o "$dest/encounter.o"
"$clang" "${flags[@]}" -D_LANGUAGE_C -I upstream/rekongpiled/lib/dk64_decomp/include/2.0L -c src/save-wait.c -o "$dest/save-wait.o"
"$clang" "${flags[@]}" -c src/blueprint.c -o "$dest/blueprint.o"
"$clang" "${flags[@]}" -c src/progression.c -o "$dest/progression.o"
"$clang" "${flags[@]}" -c src/travel.c -o "$dest/travel.o"
"$clang" "${flags[@]}" -c src/supplies.c -o "$dest/supplies.o"
"$clang" "${flags[@]}" -c src/animals.c -o "$dest/animals.o"
"$clang" "${flags[@]}" -c src/animal-edges.S -o "$dest/animal-edges.o"
"$clang" "${flags[@]}" -c src/boulder.S -o "$dest/boulder.o"
"$clang" "${flags[@]}" -c src/quota.S -o "$dest/quota.o"
"$clang" "${flags[@]}" -c src/silver.c -o "$dest/silver.o"
"$clang" "${flags[@]}" -c src/keys.c -o "$dest/keys.o"
"$clang" "${flags[@]}" -c src/speed.c -o "$dest/speed.o"
"$clang" "${flags[@]}" -c src/mirror.c -o "$dest/mirror.o"
"$clang" "${flags[@]}" -c src/mirror-aim.c -o "$dest/mirror-aim.o"
"$clang" "${flags[@]}" -c src/file-card.c -o "$dest/file-card.o"
"$clang" "${flags[@]}" -c src/pause.c -o "$dest/pause.o"
"$clang" "${flags[@]}" -D_LANGUAGE_C -DF3DEX_GBI_2 -I upstream/rekongpiled/lib/dk64_decomp/include/2.0L \
    -I upstream/rekongpiled/lib/rt64/include -c src/title.c -o "$dest/title.o"
tag_source=upstream/tag-anywhere
patch --batch --fuzz=0 -o "$dest/tag_anywhere.c" "$tag_source/src/tag_anywhere.c" < src/controls.patch
tag_flags=(-D_LANGUAGE_C -DMIPS -DF3DEX_GBI -I "$tag_source/dk64_decomp/include/2.0L")
"$clang" "${flags[@]}" "${tag_flags[@]}" -DKRUSHA_BUILTIN_TAG -c "$dest/tag_anywhere.c" -o "$dest/tag-anywhere.o"
"$clang" "${flags[@]}" "${tag_flags[@]}" -c "$tag_source/src/bans.c" -o "$dest/tag-bans.o"
"$linker" "$dest"/{turnin,scene,colored-keys,progression,quota,boulder,supplies,travel,animals,animal-edges,room,krusha_prison,krusha_prison_visit,keys,pause,title,file-card,speed,tag-anywhere,tag-bans,mirror,mirror-aim,blueprint,silver,game,funky,cage,gb-roster,opacity,native,assets,encounter,save-wait,audio,move,stage,framing,candy}.o -nostdlib -T upstream/tag-anywhere/mod.ld --unresolved-symbols=ignore-all --emit-relocs -e 0 --no-nmagic -o "$dest/mod.elf"
"$python" - "$dest/thumb.dds" <<'PY'
import sys
from PIL import Image

with Image.open("assets/thumbnail.png") as thumbnail:
    thumbnail.convert("RGBA").save(sys.argv[1], format="DDS")
PY
"$mod_tool" src/mod.toml "$dest"

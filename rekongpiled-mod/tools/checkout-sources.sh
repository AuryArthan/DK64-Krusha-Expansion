#!/usr/bin/env bash
# Fetch the pinned headers, symbols and mod tools.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
mkdir -p upstream
checkout() {
    local dir=$1 repo=$2 ref=$3
    if [[ ! -d "$dir/.git" ]]; then
        git init -q "$dir"
        git -C "$dir" remote add origin "https://github.com/$repo.git"
        git -C "$dir" fetch --depth 1 origin "$ref"
        git -C "$dir" checkout --detach FETCH_HEAD
    fi
    if [[ $(git -C "$dir" rev-parse HEAD) != "$ref" ]]; then
        echo "Unexpected revision in $dir. Inspect that checkout before continuing." >&2
        return 1
    fi
}
checkout upstream/rekongpiled Rainchus/Donkey-Kong-64-Recompiled 3b0c36d3fbfeb0b5d2c47923f35cf84b31edcbf7
checkout upstream/n64recomp N64Recomp/N64Recomp 2b6f05688de2abc7d86da5b4a89b84c2c6acbabe
checkout upstream/tag-anywhere Killklli/DK64TagAnywhereRecomp 418efd140c819f65308770171de38353aebf48c1
git -C upstream/rekongpiled submodule update --init --depth 1 lib/dk64_decomp lib/rt64
git -C upstream/tag-anywhere submodule update --init --depth 1 dk64_decomp
git -C upstream/n64recomp submodule update --init --recursive --depth 1 --jobs 4

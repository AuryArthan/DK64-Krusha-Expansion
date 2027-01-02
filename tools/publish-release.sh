#!/usr/bin/env bash
# Runs in the publication repository root on a GitHub-hosted runner.
set -euo pipefail
tag=${1:?supply the release tag}
asset=DK64-Krusha-Expansion.bps
rom_version=$tag
repo=AuryArthan/DK64-Krusha-Expansion
case "$tag" in
  v1.0.0) [[ $(git rev-parse "$tag^{commit}") == 2199402915fbbe0463c58a87b7054a2c84f408db ]] ;;
  v1.0.1|v1.0.2|v1.1.0|v1.1.1|v1.1.2|v1.1.3|v1.2.0|v1.2.1|v1.2.2|v1.2.3) [[ $(git rev-parse "$tag^{commit}") == $(git rev-parse HEAD) ]] ;;
  rekongpiled-v1.0.1)
    [[ $(git rev-parse "$tag^{commit}") == $(git rev-parse HEAD) ]]
    rom_version=v1.2.1
    ;;
  rekongpiled-v1.0.4)
    [[ $(git rev-parse "$tag^{commit}") == $(git rev-parse HEAD) ]]
    rom_version=v1.2.3
    ;;
  *) exit 2 ;;
esac
manifest=$(git show "$tag:docs/releases/$tag.json")
patch="release-assets/$rom_version/$asset"
if [[ "$tag" == rekongpiled-* ]]; then
  # The ROM does not change for a mod-only update. Reuse its original file.
  [[ $(jq -er .release_tag <<< "$manifest") == "$tag" ]]
  [[ $(jq -er .version <<< "$manifest") == "$rom_version" ]]
  [[ $(git rev-parse "$rom_version:$patch") == $(git rev-parse "$tag:$patch") ]]
fi
[[ $(jq -r .bps_filename <<< "$manifest") == "$asset" ]]
digest=$(jq -er .bps_sha256 <<< "$manifest")
printf '%s  %s\n' "$digest" "$patch" | sha256sum -c -

mod_asset=
title="Krusha Expansion $tag"
if [[ "$rom_version" == v1.2.1 || "$rom_version" == v1.2.2 || "$rom_version" == v1.2.3 ]]; then
  [[ $(jq -er .version <<< "$manifest") == "$rom_version" ]]
  mod_version=$(jq -er .rekongpiled.version <<< "$manifest")
  [[ "$mod_version" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]
  mod_asset=krusha-expansion.nrm
  [[ $(jq -er .rekongpiled.nrm_filename <<< "$manifest") == "$mod_asset" ]]
  mod_file="release-assets/$tag/$mod_asset"
  mod_digest=$(jq -er .rekongpiled.nrm_sha256 <<< "$manifest")
  printf '%s  %s\n' "$mod_digest" "$mod_file" | sha256sum -c -
  if [[ "$tag" == rekongpiled-* ]]; then
    [[ "$tag" == "rekongpiled-$mod_version" ]]
  fi
  if [[ "$tag" == rekongpiled-* || "$tag" == v1.2.2 || "$tag" == v1.2.3 ]]; then
    [[ $(unzip -p "$mod_file" mod.json | jq -er .version) == "${mod_version#v}" ]]
    unzip -p "$mod_file" thumb.dds >/dev/null
  fi
  title="Krusha Expansion · ROM patch $rom_version + Rekongpiled mod $mod_version"
fi

# Read the approved notes from the tag. GitHub release pages need absolute links.
notes=$(mktemp)
trap 'rm -f -- "$notes"' EXIT
git show "$tag:docs/releases/$tag.md" | sed \
  -e "s|(../../README.md)|(https://github.com/$repo/tree/$tag#readme)|g" \
  -e "s|(../../rekongpiled-mod/README.md)|(https://github.com/$repo/blob/$tag/rekongpiled-mod/README.md)|g" \
  -e "s|($tag.json)|(https://github.com/$repo/blob/$tag/docs/releases/$tag.json)|g" > "$notes"

if ! gh release view "$tag" -R "$repo" --json id >/dev/null; then
  gh release create "$tag" -R "$repo" --verify-tag --draft \
    --title "$title" --notes-file "$notes"
fi
metadata=$(gh release view "$tag" -R "$repo" --json databaseId,isDraft)
id=$(jq -er .databaseId <<< "$metadata")
draft=$(jq -r .isDraft <<< "$metadata")
asset_field() {
  local name=$1 field=$2
  gh api "repos/$repo/releases/$id/assets" --paginate \
    --jq ".[] | select(.name == \"$name\") | .$field"
}
actual=$(asset_field "$asset" digest)
if [[ "$actual" != "sha256:$digest" ]]; then
  if [[ "$draft" == true ]]; then
    gh release upload "$tag" "$patch" -R "$repo" --clobber
  elif [[ "$tag" == v1.0.2 && "$id" == 454685667 && "$digest" == eddb2d5e1afeebd41b1ebf2c531c777a32f9df21198c2f50ad793098c670a2c6 ]]; then
    # Stage and verify the replacement before retiring the original download.
    original=sha256:c5e513d084855e8484f69402b22aad1012ce3d9a1d3b3e7ddd59dd0066d8ee5d
    staged="DK64-Krusha-Expansion-${digest:0:12}.bps"
    pending=$(asset_field "$staged" digest)
    if [[ "$actual" == "$original" ]]; then
      if [[ -z "$pending" ]]; then
        scratch=$(mktemp -d)
        trap 'rm -f -- "$notes" "$scratch/$staged"; rmdir -- "$scratch"' EXIT
        cp -- "$patch" "$scratch/$staged"
        gh release upload "$tag" "$scratch/$staged" -R "$repo"
      fi
      [[ $(asset_field "$staged" digest) == "sha256:$digest" ]]
      old_id=$(asset_field "$asset" id)
      [[ "$old_id" =~ ^[0-9]+$ ]]
      gh api --method DELETE "repos/$repo/releases/assets/$old_id" --silent
    elif [[ -n "$actual" || "$pending" != "sha256:$digest" ]]; then
      echo "Unexpected v1.0.2 assets. Inspect the release before retrying." >&2
      exit 1
    fi
    # A retry after deletion can promote the already verified upload.
    staged_id=$(asset_field "$staged" id)
    [[ "$staged_id" =~ ^[0-9]+$ ]]
    gh api --method PATCH "repos/$repo/releases/assets/$staged_id" -f name="$asset" --silent
  else
    echo "Published $tag has a missing or different BPS. Check its assets." >&2
    exit 1
  fi
  [[ $(asset_field "$asset" digest) == "sha256:$digest" ]]
fi

if [[ -n "$mod_asset" ]]; then
  actual_mod=$(asset_field "$mod_asset" digest)
  if [[ "$actual_mod" != "sha256:$mod_digest" ]]; then
    if [[ "$draft" != true ]]; then
      echo "Published $tag has a missing or different Rekongpiled mod. Check its assets." >&2
      exit 1
    fi
    gh release upload "$tag" "$mod_file" -R "$repo" --clobber
    [[ $(asset_field "$mod_asset" digest) == "sha256:$mod_digest" ]]
  fi
fi

if [[ "$draft" == true ]]; then
  gh release edit "$tag" -R "$repo" --draft=false --latest
fi

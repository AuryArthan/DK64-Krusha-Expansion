# DK64 Model Workshop

Inspect the original playable Kongs and Krusha, edit a rigged character in Blender, and compare the result in motion. The workshop builds an offline HTML viewer on your computer from your own original **Donkey Kong 64 USA** cartridge image. The source directory contains the tools and editing skill. Your extracted assets, edits, and review library belong in your local workspace.

## Open the viewer

From the repository root, enter the workshop. The extractor needs Python 3.10+ and Pillow. Use the same Python environment that you use for the ROM build, or install Pillow in a virtual environment.

```sh
cd tools/model-workshop
python3 tools/extract.py ../../rom/dk64.z64
```

Open `local/library/index.html` in a browser. On Linux, run `xdg-open local/library/index.html`. The library works offline, including when opened directly from disk. The original USA cartridge supplies Adventure and Multiplayer versions of the five Kongs, Multiplayer Krusha, their textures and the stock animations. The extractor verifies the original ROM after normalizing its byte order.

### Include Adventure Krusha

If you have a patched ROM with the higher-detail Adventure model, supply it as a second input. Use a big-endian `.z64` file. The extractor reads Adventure Krusha and his texture bank from that ROM. The other eleven models and the animation library still come from the verified original.

```sh
python3 tools/extract.py ../../rom/dk64.z64 --patched-rom /path/to/your/patched.z64 --out local/expanded
xdg-open local/expanded/index.html
```

The higher-detail model is present in **v1.2.0-rc2**. The extractor also supports the earlier stage 40 prototype. **v1.1.3** uses the original Multiplayer model for Krusha in both modes, so use the base-ROM command for that version. Each extraction writes a new directory and preserves existing libraries and edits.

The viewer opens on Krusha. Choose **Adventure** or **Multiplayer**, select an animation, pause and scrub to a frame. **Show weapon** switches hands and equipment. Use the textured, solid and mesh-edge views to inspect seams in motion. The source `index.html` also accepts a loose OBJ for a static preview.

## Edit a model in Blender

From the workshop directory, import the extracted OBJ with its adjacent rig sidecar and textures. These commands were tested with Blender 4.0.2.

```sh
blender -b --python-exit-code 1 --python tools/blender_model.py -- import local/expanded/adventure/krusha.obj local/edits/krusha-base.blend
```

For the stock Multiplayer model, use `local/library/shared/krusha.obj` as the input. Open the packed scene in Blender, save a working copy as `local/edits/krusha-edit.blend`, and edit the mesh in Edit Mode. To see the edit animated, export the working copy.

```sh
blender -b --python-exit-code 1 --python tools/blender_model.py -- export local/edits/krusha-edit.blend local/edits/krusha-edit.dkmodel.json
```

Choose **Open local edit…** in the generated library containing that actor. The edit appears under **Local edits**. Switch between it and the original while paused to compare at the same frame and angle. The export carries the skeleton binding, equipment groups and texture pixels. Native ROM installation is a separate, actor-specific build step. For AI-assisted edits, ask Codex to use the repository’s [DK64 model editing skill](../../.agents/skills/dk64-model-editing/SKILL.md).

## Keep a progression

Loose imports last for the current browser session. To keep named stages and candidates across sessions, put a review manifest alongside the exported edits and give it to the local review builder. Paths are relative to the manifest. For example, a file at `local/edits/review.json` could contain the following once those two edits exist.

```json
{
  "progression": [{"name": "1 · Broad shoulders", "file": "broad-shoulders.dkmodel.json"}],
  "variants": [{"name": "Raised collar", "file": "raised-collar.dkmodel.json"}]
}
```

```sh
python3 tools/review.py local/expanded local/edits/review.json
```

Refresh the generated index. Review entries appear in groups in the Character menu. It opens on the latest listed progression entry. To promote a candidate, move its entry to the end of the progression, give it the chosen stage name, then rebuild the review. Removing an entry from the manifest removes it from the menu. The editable sources stay in place.

For a local comparison, an entry can reference an extracted base model with `"actor": "adventure/krusha"` in place of `file`. Use `group` to give its menu section a custom name and `"selected": true` on the entry you want to open by default.

## Scope of the native preview

- The original USA ROM supplies eleven player models and 465 distinct motion resources across the supported mappings. A compatible patched input adds the twelfth model. Every character uses hex labels such as `Player slot 03 [25F]`. The slot is shared across the player table. The bracketed value is the selected character's native clip ID. Multiple slots can point to the same clip. Extra clips without a slot appear at the end as `Native clip [693]`.
- Switch characters on the same slot to compare their corresponding moves. The viewer carries over the camera, playback state and frame, clamped to the target clip's length. An unavailable slot opens in bind pose. The preview uses 30 stored samples per second. Gameplay also controls timing, blending, world movement and attached effects. Clip IDs that lack the tracks required by the selected rig are skipped.
- The display-list decoder covers the stock actors and the supported Adventure Krusha formats. The default preview uses the first texture of each dynamic segment. Additional decoded textures are in the generated texture directory. Camera-generated highlights use fixed reference UVs.

## Local files

Keep generated libraries, review manifests and Blender scenes under `local/`, which Git ignores. The generated `library.js` embeds geometry, texture pixels and motions, and `review.js` can embed edited models. Share the workshop source so other people can generate their own libraries from their ROMs.

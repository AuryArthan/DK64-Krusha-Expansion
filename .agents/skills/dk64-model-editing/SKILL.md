---
name: dk64-model-editing
description: Edit DK64 playable characters in Blender, diagnose joint and material defects, compare animated variants in the ROM-derived Model Workshop, and prepare native actor handoffs when the host project supplies a compatible writer.
---

# Edit DK64 character models

## Choose the source and export path

Start from the exact scene the user accepted. Record the actor, game mode, equipment state and any inherited texture overrides. Branch every candidate from that scene. For a fresh character, extract the user's ROM and import the OBJ with its adjacent rig JSON using the workshop Blender helper. Keep ROM-derived assets and review bundles local. [Workshop setup and commands](../../../tools/model-workshop/README.md)

Choose the export path before editing bones or assigning faces.

| Deliverable | Source and behavior |
| --- | --- |
| Workshop preview | The public Blender helper exports an animated `.dkmodel.json`. Its face attribute `dk64_draw_state` uses 0 for body, 1 for equipment, 2 for gripping hand and 3 for free hand. The preview supports up to two bone influences. |
| Stock-style in-game actor | Start from the host project's native artist scene and writer for that actor. The tested Krusha writer takes one owner per vertex and the face attribute `DK64 draw group` with 0 for shared body, 1 for equipped hand **and** weapon, and 2 for free hand. A numeric copy between the two schemas would send faces to the wrong branch. |
| Existing custom actor | Inspect its runtime contract first. The legacy stage 44 Adventure Krusha uses extra blend matrices on its K40! path. The later rigid Krusha uses the original 23-joint palette and stock draw path. Other Kongs have their own donors, tracks and equipment branches. |

The public kit supplies ROM extraction and viewer export. When the task includes native packaging, locate the host project's writer, donor and accepted package. The detailed Krusha example gives an export and verification sequence for workspaces that have them. [Native Krusha reference](references/native-krusha.md)

## Shape joints in motion

- Freeze the reported clip, one-based frame, camera and hand state. Compare the parent, candidate and original donor from that same angle. Also check the reverse angle and bind pose. Stock Krusha is a useful reference for joint motion even when an Adventure Kong is a closer reference for body proportions.
- Preserve the donor's joint IDs, parents, bind origins and animation-track mapping. The workshop maps Y-up OBJ coordinates to Blender as `(x, -z, y)`. Keep rest positions in the source space expected by the exporter. Applying the joint translation a second time can displace an entire limb during playback.
- For a notch or flap at a rigid shoulder, inspect the triangles spanning the torso and upper arm. Give the inner ring of points to the torso and the outer ring to the arm, then bridge them with faces. Each corner follows its own joint. Fit the rings to the character's volume and carry the shirt edge and armhole trim through the bend. Stock Krusha uses six points per ring and twelve bridge triangles as one working example.
- A dominant-weight conversion is useful for isolating the effect of losing blends. It can turn a rounded underarm into a wedge. For a final edit, reshape or simplify the local bridge and check the bind silhouette and the opposite pose. At UV or normal seams, duplicated corners on a continuous surface should retain matching physical positions and bone ownership.
- If a hand appears detached in crouch, trace the active wrist bridge in wireframe, then inspect the shoulder from the same camera. An abrupt shoulder notch gave that impression even with an intact wrist. For a weapon edit, check both openings, hoops and attachments in the grip; toggle stowed and equipped to inspect each hand.

## Paint for the game's lighting

Use the donor's material behavior as the starting point. On lit skin, the native vertex bytes carry signed normals and the combiner multiplies the sampled texture by lit shade. Put permanent markings in the pigment texture or in the UVs selecting it. Preserve smooth corner normals across continuous skin and author hard edges where the form calls for them. Disabling lighting to darken cloth or skin changes how it reads under the tag-barrel spotlight and in outdoor and indoor levels.

Choose the least involved edit that gives the requested appearance.

- **Gentle markings** such as darker palms, shoulder blades or feet can sample an existing color ramp. V stays at the center of the pigment row and U selects the tone at each corner. The mesh interpolates the marking. This worked for Deep palms with the same texture bytes and native vertex-load counts as its parent.
- **Small defined features** such as nostrils or individual scales need an area of texture mapped across the feature. Inspect the active UVs first. Baking a face full of vertex colors onto a single shared swatch coordinate collapses those colors to one texel. For a nostril, strengthening the blue-gray center and rim in its existing wrap can be sufficient.
- **Camouflage and shared atlases** need a usage check. Recolored texels affect every face sampling them. Preserve the fabric repeat, the blue portion of mixed armhole wraps, and any skin swatches sharing the tile. For a new patch, allow for UV wrapping and sampling at the edges. Review the color after encoding to the donor's texture format.
- Inspect textured and solid views to separate surface color from the silhouette. For alternating bad texture rows, check the N64 odd-row word swap in the decoder. If exterior faces disappear only in-game, inspect the installed material's culling, winding and inherited render state on both draw paths before remodeling. A front-cull flag caused the stage 44 missing skin.

## Compare, measure and promote

Open a local edit or build a review manifest using the workshop README. The public viewer shows generic player slots and native clip IDs and lists imported edits in the Character menu. Compare at the same frame and zoom. These examples use Krusha's native clip IDs.

| Area | Poses that expose the change |
| --- | --- |
| Shoulder and upper back | Slow walk [261], frame 7, rear-left. Crouch hold [284] from behind. Ledge hang [294] from the back and side. |
| Underarm and shirt edge | Tag barrel selected [693], frames 52 and 65. Tag barrel waiting [691], frame 137 with both arms up. |
| Rear upper arm | Underwater stroke [69B], frame 17, rear-quarter view. |
| Wrist, hand and weapon | Bazooka walk [69E] and fire [6A3]. Inspect the grip, free hand and recoil. |
| Feet, face and pigment | Bind pose from front, side and slightly above. Inspect planted feet in walk [25F] and facial markings as the jaw moves. |

For a performance question, count the **active branch per draw**. Shared body plus free hand is the stowed cost; shared body plus gripping hand and weapon is the equipped cost. Report triangles and loaded native vertex records separately. A single Blender point can require different records for UV seams or split normals, and a cache reload counts again. For batching changes also inspect vertex-load commands, matrix changes and texture uploads. Time the target scene when a frame-rate claim matters.

Promote the selected export and preserve its editable scene and material inputs. Update the local review manifest if used and verify the opening selection. For a game handoff, record which checks ran on the source, the serialized actor, and the actual installed ROM. An earlier build's emulator results apply to that build. [Native package and QA](references/native-krusha.md)

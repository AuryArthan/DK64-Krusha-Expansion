# A stock-style Adventure Krusha handoff

This is the US Adventure Krusha pipeline used for the stage 52 handoff. Use the actual target actor's donor, converter, material manifest and resource routing when applying the method elsewhere. These native tools are host-project dependencies. The public Model Workshop itself ends at the viewer export.

## Preserve the rig and draw roles

The artist scene has 23 native joints, one joint owner per point and authored corner normals. At the weapon wrist, joints 12 and 13 coincide in bind pose. Joint 12 uses track 22 for the weapon attachment; joint 13 uses track 9 for the free hand. Welding by position alone can break equip or recoil. Keep both hand branches and the weapon in the rest mesh. Extract before applying visibility masks. Apply intended mesh-generating modifiers on a working copy.

Inspect the `DK64 draw group` face attribute after splits, joins or remeshing. New triangles need the draw role of the surface they extend. A wristband can span two joints while belonging to one hand branch. For the exported weapon-only OBJ, separate weapon surfaces from the gripping hand and wristband; a shared attachment bone does not distinguish them.

Keep the donor material setup for opaque skin, mixed wraps, alpha cutouts and the dynamic eye segment. Use the active corner UV map, preserve winding and export signed normals for lit surfaces. Confirm that the three blink frames have distinct payloads and still resolve in both hand states. Author the regular actor and generate the mirror winding once.

## Rebuild a known baseline

For an edit intended for native installation, first rebuild the accepted actor using the project's matching native writer, scene and texture overrides. Compare the normal and mirrored actor binaries and the encoded texture bank against the baseline. The public workshop provides a ROM-derived editable scene and a browser export. The original authoring scene and the native writer are separate inputs for rebuilding the game asset.

A paint-only edit can produce identical actor binaries and a changed texture payload. A UV-only edit can do the reverse. Check the expected differences in the encoded artifacts. For native RGBA5551, check the dimensions, big-endian channel packing and one-bit alpha. In the corrected Adventure build, the skin tile is 32 × 64. Use the dimensions in the actor's display list when sampling it.

For scale, stage 52 has 568 authoring vertices and 995 triangles across all stored sections. It draws 797 triangles and loads 914 vertex records stowed, or 943 and 1,162 equipped. Treat these as measurements of one model. For edits intended to preserve cost, compare the two candidate draw paths to their own parent.

## Deliver and check the installed actor

Package the packed scene, searchable mesh and draw roles, editable texture PNGs, both native actor binaries, all encoded textures and the token-to-slot manifest. Include the writer or a reproducible host build command, checksums and a README with the tested runtime path. An OBJ with an MTL is useful for inspection; the rigged source and native hand branches carry information that OBJ cannot express.

For the stage 52 integration, Adventure resolves the regular and mirrored actors at table 29 entries 255 and 256. The private texture bank maps token 10003 to entry 260 for the lit skin tile. Entries 261–263 are reserved. Install both actors and the complete stage-matched texture bank together. Keep the original Multiplayer actor at table 5 entry 0xDA. Stage 52 uses the stock load/draw path. When migrating a build that supports the legacy K40! actors, follow the package README for routing those separately.

In the built ROM, compare the installed normal actor hash to the candidate hash, check the mirror transform and compare the referenced texture payloads to the supplied manifest. For this layout the packaged checker accepts the ROM with `--entry 29:255 --mirror-entry 29:256 --slots path/to/native/texture_slots.json`. Record the ROM hash alongside any gameplay evidence.

For a runtime acceptance pass, cold-boot the exact candidate ROM, inspect outdoor and indoor lighting, stow/equip/fire, blinking and Mirror Mode, then confirm that Multiplayer still loads its donor. For a joint fix, add the reported move and camera to that pass. A viewer pose comparison checks shape and motion; the serialized audit checks draw branches, normals, texture references and mirror winding; gameplay checks the actual renderer, lighting and timing. Mark pending checks in the handoff so the integration session can finish them.

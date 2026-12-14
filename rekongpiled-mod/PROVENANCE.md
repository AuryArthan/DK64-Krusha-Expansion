# Source and asset provenance

Arthan directed and playtested Krusha Expansion and supplied the Adventure model, voice recording and artwork. Codex assisted the ROM hack and the Rekongpiled implementation, debugging, tests and documentation. [Project credits](../README.md#behind-the-hack)

| Input | Pinned revision and purpose |
| --- | --- |
| [DK64 Rekongpiled](https://github.com/Rainchus/Donkey-Kong-64-Recompiled/tree/3b0c36d3fbfeb0b5d2c47923f35cf84b31edcbf7) | `3b0c36d3fbfeb0b5d2c47923f35cf84b31edcbf7` supplies the 1.0.3 runtime references and symbols. The checkout pins the DK64 decompilation at `cf8b767257f1e4067fe1bad9e8c3b9db51a9db3f` and RT64 at `e437f2a5010b813cf5827b84fa249997ea910903`. |
| [N64Recomp](https://github.com/N64Recomp/N64Recomp/tree/2b6f05688de2abc7d86da5b4a89b84c2c6acbabe) | `2b6f05688de2abc7d86da5b4a89b84c2c6acbabe` builds RecompModTool. |
| [Tag Anywhere for Rekongpiled](https://github.com/Killklli/DK64TagAnywhereRecomp/tree/418efd140c819f65308770171de38353aebf48c1) | `418efd140c819f65308770171de38353aebf48c1` supplies the CC0 controller, headers and linker script. `src/controls.patch` adapts its controller for six characters. The upstream pin retains its credits and license notice. |
| [Krusha Expansion ROM hack v1.2.0](https://github.com/AuryArthan/DK64-Krusha-Expansion/tree/v1.2.0) | `dccc48c9dd536bd8b19dcdec97822e72efa08c99` supplies shared source, assets and placement data. DK64 Randomizer and DonkViewer contributed to the underlying mirror and geometry work. [ROM hack notices](../THIRD_PARTY.md) |

The repository’s [license grant](../LICENSE.md) covers original Krusha Expansion software contributions. Upstream files retain their own licenses. The provided mod thumbnail is release artwork. This source directory contains the mod code, installer code, thumbnail and source adapters. The shared ROM hack sources and assets are imported from their existing public tag during compilation.

The installer uses the v1.2.1 release BPS to reconstruct the expanded ROM in memory. The local, installed NRM contains game-derived resources and adapted native routines. Keep it, both ROMs, extracted overlays, generated assets and headers, object files, runtime checkout, saves and QA captures out of source Git. The distributable installer contains a recipe and a mod template with the locally sourced game regions removed. It reconstructs those bytes privately from the player’s inputs and verifies the four resulting members. Keep the regenerated kit as a release artifact.

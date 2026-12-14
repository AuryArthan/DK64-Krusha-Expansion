# Assemble Krusha Expansion v1.0.0 locally

The steps here use the optional local assembly kit produced by the source build. Players can install the released `.nrm` directly. [Direct download and installation](https://github.com/AuryArthan/DK64-Krusha-Expansion/tree/v1.2.1/rekongpiled-mod)

You need Python 3, the clean big-endian USA DK64 ROM you use for Rekongpiled, and the published **Krusha Expansion v1.2.1 BPS**. The clean ROM’s SHA-1 is `cf806ff2603640a748fca5026ded28802f1f4a50`. The two version numbers belong to different releases. [Get the v1.2.1 BPS](https://github.com/AuryArthan/DK64-Krusha-Expansion/releases/download/v1.2.1/DK64-Krusha-Expansion.bps)

1. Extract this installer ZIP. Open a terminal in the extracted folder.
2. Run the command below with the paths to your ROM and BPS. On Windows, use `py -3` in place of `python3` if that is how you launch Python.

   ```sh
   python3 assemble.py --kit krusha.recipe --rom "Donkey Kong 64 (USA).z64" --patch "DK64-Krusha-Expansion.bps" --output krusha-expansion.nrm
   ```

3. Open DK64 Rekongpiled 1.0.3 and load the clean USA ROM. Open **Mods → Manage Mods → Install Mods**, select `krusha-expansion.nrm`, then enable **Krusha Expansion**. [Get DK64 Rekongpiled 1.0.3](https://github.com/Rainchus/Donkey-Kong-64-Recompiled/releases/tag/v1.0.3)
4. Use **Configure** to set **Tag Anywhere**, **Speed Mode** or **Mirror Mode**. All three default to Off. Choose **Back** to save. For widescreen, set the host’s **Settings → Graphics → Aspect Ratio** to **Expand**.
5. Start the game and choose Adventure. The mod uses a separate Adventure save. Opening a slot with Speed Mode enabled permanently unlocks the characters and their abilities in that slot. Leave it off to play the recruitment quest.

If you already applied the exact v1.2.1 patch, you can pass `--expanded-rom "path/to/patched.z64"` instead of `--patch`. Keep `--rom` pointed at the clean ROM. The installer verifies its inputs and writes the NRM to a new file.

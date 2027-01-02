# Test a change

## Checks from a fresh clone

| What you changed | Run from the repository root |
| --- | --- |
| Ground pickup positions | Build the ROM and run `/usr/bin/python3 tools/check-build.py`. It reads the actual map setup tables. For balloons, also test the flight path and shoot one in game. |
| Save fields or compatibility | Run `/usr/bin/python3 tools/audit-save-layout.py` with your original USA ROM at `rom/dk64.z64`. This checks the allocation against the game’s 2 KiB EEPROM and the current header. |
| Key collection or turn-ins | Compile and run the host regression below. It links the same C state machine and turn-in controller as the ROM. |
| Exact release reproduction | After a clean build, run `/usr/bin/python3 tools/check-build.py --release`. This also checks the ROM and BPS against the approved SHA-256 values. |

```sh
mkdir -p runtime/tests
cc -Wall -Wextra -Werror -O2 tests/krusha-prison-turnin-test.c \
  src/krusha_recruitment.c src/krusha_prison_turnin.c -o runtime/tests/turnins
./runtime/tests/turnins
```

The host test covers key/lock ordering across files, interrupted turn-ins, duplicate visits and preservation of adjacent save bits. The emulator covers rendering, collision, music, transitions and EEPROM persistence on cold boot.

## Gameplay regressions before a release

From the repository root, run the following after building the USA ROM and setting up Mupen64Plus.

```sh
/usr/bin/python3 tests/gameplay-regressions.py
```

The suite boots an erased EEPROM for the existing Speed Mode test. It checks immediate instrument use, charges for all six characters, and the stock after a restart. It then copies that disposable save, stages Krusha with six coins and neither shop move, and uses the Options menu to switch to ordinary Tag Anywhere.

- **Funky and Candy.** Krusha buys the bazooka, shows the equip animation, and fires one round outside. Candy then demonstrates Primitive Roar, leaves his wallet alone, and grants a roar he can use outside. Each shop checks for the other shop’s animation too.
- **Primitive Roar and death on DK Isles.** Krusha needs Candy’s lesson even on his pad. On the sand 60 units from the pad center, one roar takes both his energy and the HUD counter from ten to nine without summoning Big Klump. With no energy he cannot roar just outside it. On the pad he summons Big Klump and keeps all eight charges. The test gives Krusha one health, waits for Big Klump to kill him and checks that all eight charges survive the respawn. It then sets energy to zero. While the map clock is still below the original roar timestamp, the first Z + C-Up on the pad must start the roar, keep energy at zero and return control.
- **Crown arena.** With Chunky’s Isles blueprint uncollected, check his green-haired Kasplat in Galleon’s lobby and his black-haired opponent in Bish Bash Brawl. Enter the arena through the pad in Snide’s room and check the native drop flag.

Run this after changing shop purchases, roar handling, Kasplats or map transitions, and before preparing a release. A failed check exits nonzero. The terminal prints the new profile under `runtime/tests/gameplay-*/`. Its `logs/gameplay.json` records the ROM SHA-256, observations and outcome. The nested Speed Mode profile keeps its own report.

The original shop and respawn checks passed on v1.1.2. The free pad checks target builds after ROM patch v1.2.1 and Rekongpiled mod v1.0.1.

For one scenario, append `--case respawn`, `--case shops` or `--case crown`. To skip the Speed Mode setup for a focused run, also pass `--seed /path/to/save.eep` with an Isles-ready K14.0 Adventure in file 1. The test works on a copy. Use `DK64_TEST_ROM` to select another build with a matching adjacent `.sym`; keep the original USA ROM at `rom/dk64.z64` for the native shop doorway coordinates. `DK64_TOOL_ROOT` can point at an existing emulator installation and `DK64_DISPLAY` at a free private X display.

### Check Primitive Roar in both editions

The automated suite runs the ROM. Repeat these checks in the [locally built Rekongpiled mod](../rekongpiled-mod/BUILDING.md) with a disposable save.

1. Before learning Primitive Roar, try Z + C-Up on Krusha’s pad. It should do nothing.
2. After the lesson, step just off the pad and use the last charge. Big Klump should stay away. A second attempt there should fail. Another Kong’s instrument pad follows the same rule for Krusha.
3. Stand on Krusha’s pad with zero energy and summon Big Klump. Roar again after regaining control. Only one Big Klump should be present.
4. Repeat with energy remaining and verify that the count stays unchanged. Defeat Big Klump and collect his Golden Banana. Revisit the map and check that the reward cannot be earned twice.

## Start a new Adventure in the emulator

After setting up the bundled Mupen64Plus, run `/usr/bin/python3 tests/fresh-adventure.py`. It opens a private X display on Linux, creates its own erased EEPROM, selects ordinary tagging through Options and reaches the Training Grounds as DK. The test checks the default options, locked roster, empty quest and healthy engine, and records a screenshot and report under `runtime/tests/`. It stages DK at the ordinary Treehouse exit. Supply ImageMagick’s `import` for screenshots. Set `DK64_DISPLAY` to an unused X display if another test is running.

Run `/usr/bin/python3 tests/speed-roar.py` to start a separate Speed Mode file, play DK’s instrument, tag to Krusha and use his roar. It checks starting energy for all six characters, the cost of each use, and the starting stock after reopening the file.

## Gameplay checks

Use Mupen64Plus with Glide64mk2 for the local launcher, or Mupen64Plus-Next with GLideN64 in RetroArch. Set 8 MB expansion memory, EEPROM 16K and CountPerOp 1. Enable framebuffer emulation for GLideN64. For widescreen, select 16:9 in the game and emulator display, and leave the emulator’s separate widescreen hack off.

`./tools/play-krusha.sh --info` prints the ROM hash, save directory and numbered slots. To run a disposable test, set `DK64_RUNTIME` to an absolute directory reserved for that test. Start a fresh file or copy a compatible native EEPROM you own into that profile. Load emulator save states only on the exact ROM that made them. The recruitment campaign uses save signature `K14.0`. The older pre-recruitment release uses a different format.

For recruitment changes, exercise a wrong-owner key touch, collect the same key after returning from far away, visit with fewer than five keys, and finish the fifth turn-in after a cold reload. Check that Krusha appears in the tag barrel and that his collectibles become available. Try Tag-Anywhere OFF, ON and Speed Mode on separate files because Speed Mode permanently grants rescue. For display changes, check standard and widescreen, with Mirror Mode active and inactive.

Two past bugs make good regression targets. A state that moved Chunky directly from underwater to dry land carried the underwater lighting into a key screenshot. Use a normal land approach for that check. Mini Tiny once came out of prison at the right size with the wrong music. Leave with crystals, listen for the Mini theme, and use up the last crystal to check that the local music returns.

Testing has concentrated on emulated Adventure mode. Physical N64 hardware, the full multiplayer mode and a complete start-to-111% playthrough remain unverified.

## ROM patch v1.2.3 and Rekongpiled mod v1.0.4 verification

The original v1.2.3 BPS reproduced the same ROM byte for byte. All 26 gameplay checks and the 13 Speed Mode checks passed again.

On Linux with DK64 Rekongpiled 1.0.3, the packaged mod loaded a v1.0.3 Adventure save. All six faces started together on the Character Totals wheel, with no measurable median lead for Krusha across six turns in each direction. Tests also covered switching pages, resuming play and reopening the menu.

In Jungle Japes, a test helper monitored the music player during quick and delayed silver blueprint pickups and a temporarily blocked spawn. The drop tune started once on successful creation and the pickup tune started on contact in each case. The package also started with Asset Expansion 1.0.0 in both load orders. [Release fingerprints](releases/rekongpiled-v1.0.4.json)

## ROM patch v1.2.3 and Rekongpiled mod v1.0.3 verification

A clean rebuild and a separate application of the BPS to the USA ROM reproduced the tested ROM byte for byte. All 26 gameplay checks and the nested 13 Speed Mode checks passed. The mod build verified the Adventure model and its textures against the patched ROM.

The packaged mod ran on Linux with DK64 Rekongpiled 1.0.3. Standalone tests covered repeated tagging, shooting, pausing and roaring, then reloading the same Adventure file with Speed Mode off. The new mod also loaded an Adventure save from v1.0.2 with Mirror Mode enabled. In both editions, Krusha’s stars appeared during the Banana Fairy sequence and play resumed after the photo.

With Autocomplete Bonus Barrels 1.0.0, Start with All Kongs 1.0.1 and GB Dance Skips 1.0.1 enabled together, Big Klump took eight hits, awarded one Golden Banana and returned control to the player. A scan of 39 other registry packages found no conflicting function replacements or hooks. Gameplay coverage varies by mod. [Release fingerprints](releases/v1.2.3.json)

## ROM patch v1.2.2 and Rekongpiled mod v1.0.2 verification

Applying the BPS to the clean USA ROM reproduced the tested build byte for byte. All 26 gameplay checks and the nested 13 Speed Mode checks passed. The pad tests covered the first lesson, energy use, summoning Big Klump and roaring at zero energy after respawning.

The packaged mod ran in DK64 Rekongpiled 1.0.3 on Linux. Standalone checks covered tagging, repeated firing and roaring, pausing, opening a second Adventure file, restarting with Speed Mode off and reloading a manual save. With Silikong Graphics enabled, both load orders reached DK Isles, switched to Krusha and completed a roar. Silikong’s replacement models can render incorrectly in Mirror Mode. [Release fingerprints](releases/v1.2.2.json)

## Rekongpiled mod v1.0.1 verification

The stock Linux player v1.0.3 loaded the release NRM on its own and with Ballaam’s Asset Expansion v1.0.0. The standalone Mirror Mode test fired three bazooka rounds, used Primitive Roar three times, switched characters four times and opened the pause menu nine times. Both load orders reached DK Isles, switched to Krusha, completed Primitive Roar and reopened the pause menu. A separate standalone test loaded a copy of a v1.0.0 Adventure save with Speed Mode off. All three slots retained their Krusha progress and blueprint flags.

The ROM patch matches v1.2.1 byte for byte. All 19 gameplay checks and 13 Speed Mode checks passed again on the patched ROM. [Release fingerprints](releases/rekongpiled-v1.0.1.json)

## v1.2.1 verification

A clean public-source build reproduced the release ROM and BPS byte for byte. All 19 gameplay checks and 13 Speed Mode checks passed on that ROM. The pickup flight test covered ammo, DK’s banana, Krusha’s silver singles and bunches, silver coins, and crystals in mirrored widescreen. DK’s banana was also checked in 4:3 with Mirror Mode on and off.

The original `krusha-expansion.nrm` loaded in the stock Linux Rekongpiled v1.0.3 player and matched the compiler’s archive members. The DDS packaging update preserves the thumbnail pixels, mod binary, symbols, and manifest. The DDS was checked with RT64’s parser and previewed in the Mods menu. [Release fingerprints](releases/v1.2.1.json)

## v1.2.0 verification

A clean public-source build and the USA release patch both reproduced the final ROM byte for byte. All 19 gameplay checks and 13 Speed Mode checks passed on that ROM. The arena regression covers both blueprint ownership states, and a combat test confirmed the expected drops for arena, ordinary and silver Kasplats. Earlier release-candidate checks covered the following cases. The roof landing test passed for both normal and mirrored geometry. The Model Workshop extracted 12 character models and 465 animations from the original and patched ROMs. The Multiplayer Krusha actor matched the original USA actor byte for byte. A native v1.1.3 Adventure file also loaded on DK Isles with Krusha’s rescue and all five keys and locks intact. [Release fingerprints](releases/v1.2.0.json)

## v1.1.3 verification

A clean checkout reproduced the tested USA ROM and BPS byte for byte. The full gameplay regression suite passed on that ROM, including Funky’s first sale, Candy’s lesson, and the first roar after a same-map death. All 189 ground pickups matched the campaign data. Krusha collected each of the four raised Bananaport bunches for five bananas in its own world. [Release fingerprints](releases/v1.1.3.json)

## v1.1.2 verification

In standalone Mupen64Plus, Krusha bought his bazooka from Funky, DK bought his bongos from Candy, and Diddy bought Chimpy Charge from Cranky. Each sale deducted the displayed price in 4:3 and mirrored widescreen. Declining Funky’s offer kept Krusha’s 26 coins and left the bazooka locked. A clean build from the publication source and the release BPS both reproduced the reviewed ROM byte for byte. [Release fingerprints](releases/v1.1.2.json)

## v1.1.1 verification

The public source builds the same ROM as the approved two-tap release candidate. In standalone Mupen64Plus, all five colored keys played both metallic taps and their echoes. The lock-opening chime followed each turn. Start worked again after Primitive Roar finished. [Release fingerprints](releases/v1.1.1.json)

## v1.1.0 verification

The release ROM matches the build used to test Big Klump beside Candy’s in Crystal Caves. Across three approaches in standalone Mupen64Plus, his torso stayed outside the shop. Krusha could still enter Candy’s, and Big Klump also steered around the Factory tower. The release patch reproduces that ROM from the clean USA input. [Release fingerprints](releases/v1.1.0.json)

## v1.0.2 verification

The development and publication builds produced identical ROMs. Applying the release BPS to the original USA ROM reproduced the tested ROM byte for byte. In standalone Mupen64Plus, both Adventure arcade reward coins registered in normal and Mirror Mode. Chunky also unearthed a Rainbow Coin in each mode. [Release fingerprints](releases/v1.0.2.json)

## v1.0.1 verification

A clean build reproduced the tested ROM and patch. In RetroArch with Mupen64Plus-Next and GLideN64, the Factory lobby directory and the Training Area sign read correctly with Mirror Mode and widescreen enabled, including the sign after returning to the map. [Release fingerprints](releases/v1.0.1.json)

## v1.0.0 verification

The publication source reproduces the ROM and BPS recorded in the [release manifest](releases/v1.0.0.json). Applying the BPS to the original USA ROM reproduces the same playable file.

In standalone Mupen64Plus, DK collected the first Isles Golden Banana with only DK rescued and again with all six characters recruited. The face list showed one and six characters respectively. With the five original Kongs available, the barrel moved from Chunky to DK and back across Krusha’s locked gray question mark. The locked slot had no caption. After rescue, the barrel displayed KRUSHA and confirmed the selection into gameplay.

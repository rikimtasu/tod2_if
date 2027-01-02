# Tales of Destiny 2 — PS2 improvement mod

**Target:** original Japanese PS2 release `SLPS-25172`, PCSX2 CRC `A86BA5E4`. The [design and address log](ToD2_PS2_Improvement_Mod_Design_v1.0.md) tracks the rest of the roadmap.

**Playtest builds:** Choose one PS2 patch below or use [selectable PCSX2 cheats](cheats/SLPS-25172_A86BA5E4.pnach) on the clean game. Each disc patch passed a full encode/decode comparison. Boot and gameplay testing are pending.

| Download | What it changes |
| --- | --- |
| [Balanced](https://github.com/rikimtasu/tod2_if/raw/refs/heads/main/patches/TOD2-SLPS-25172-Balanced.xdelta) | 30 groups covering teammate, enemy and boss AI, combat, Final Prayer accuracy, movement, Grade, equipment, title growth and awards, practice credit, dialogue, encounters, airship handling and skit notifications. |
| [PSP QoL](https://github.com/rikimtasu/tod2_if/raw/refs/heads/main/patches/TOD2-SLPS-25172-PSP-QoL.xdelta) | 13 groups: title growth, finance minister titles, single-use Rebirth Doll, healing credit, PSP shop prices, lighter Grade losses in two paths, Judas's hidden finisher, reusable suspend saves, Fortuna's HP, easier restaurants, shorter event waits and fewer Barbatos III counters. Keeps the original movement and damage formulas. |
| [Balanced-Plus](https://github.com/rikimtasu/tod2_if/raw/refs/heads/main/patches/TOD2-SLPS-25172-Balanced-Plus.xdelta) | All 30 Balanced groups plus the seven PSP options for Judas, non-victory Grade, suspend saves, final boss HP, restaurants, timed events and Barbatos III. Uses Balanced shop prices and victory Grade. |

All three apply directly to the **same original PS2 ISO**. Do not stack the deltas. PSP QoL brings selected handheld features to PS2. It does not modify a PSP ISO. [Player reports and implementation notes](Player_Feedback.md) explain the changes and remaining limitations.

**Other discs:** [PS2 revision comparison and Destiny DC findings](PS2_Comparison.md). The optional comparison reads all five PS2 images. The patch builder only needs the original disc.

**[PSP bug-fix coverage](PSP_Bug_Fixes.md):** All three presets give new finance minister awards to all six characters and consume the equipped Rebirth Doll on revival. They also prevent negative title-growth overflow and the title-switch exploit, keeping PS2 bonuses and a growth cap of 127 raw units.

**Optional developer menu:** [Field Debug PNACH](developer/SLPS-25172_A86BA5E4-FieldDebug.pnach) enables the original map selector and an experimental party character viewer. Read the [controls and save precautions](PS2_Field_Debug.md) before use. The regular patch works independently.

**Save editor:** `build.cmd editor` builds the [Windows save editor](Save_Editor.md) for extracted version 9 slots. Edit Grade, formations, levels, stats, titles, techniques, enchants, supplies, equipment and difficulty. The full build reads your disc once to generate local stat tables. The resulting editor runs offline and exports to new files only.

**SCFOM script editing credit:** Thanks to [Sora3100](https://github.com/Sora3100) for [scfom_tool](https://github.com/Sora3100/scfom_tool), the decompiler and compiler for Tales of Destiny 2's `SFM_` scripts on PS2 and PSP. See the [script-editing notes](Player_Feedback.md#scfom-script-editing).

## Apply the standalone disc patch

Use your own **clean Japan/Asia SLPS-25172 ISO** (3,234,004,992 bytes). Check the source hash first. Other releases and translated images have not been validated. Use [xdelta3 v3.3.0](https://github.com/jmacd/xdelta/releases/tag/v3.3.0) and choose a new file for the patched copy. Example in Command Prompt from the project folder:

```bat
certutil -hashfile "original.iso" SHA256
xdelta3.exe -d -D -s "original.iso" "patches\TOD2-SLPS-25172-Balanced.xdelta" "TOD2-Balanced.iso"
certutil -hashfile "TOD2-Balanced.iso" SHA256
```

| File | SHA-256 |
| --- | --- |
| Original ISO, PCSX2 CRC `A86BA5E4` | `29dbb4b8f869f3e0bf6a4a87d265b2ae141dedbd6ccd8c953417fa6bbce6075c` |
| [Balanced patch](patches/TOD2-SLPS-25172-Balanced.xdelta), 19,183 bytes | `8c0afdfe92dd4831318661ba0144bf711921f47c560ea24144f64e7f6f5fdb52` |
| Balanced ISO, PCSX2 CRC `87822750` | `080e21898caa0c30225ddaa3c9c3648dd3433d3f730007fc059135d7f89d267d` |
| [PSP QoL patch](patches/TOD2-SLPS-25172-PSP-QoL.xdelta), 12,748 bytes | `0f1bfc4273aee31064dc2d45c6522ab5970bf80efc02b3b99def27a20e7e0fb0` |
| PSP QoL ISO, PCSX2 CRC `31759F27` | `2f4c504bead9ebdc8e1f0e4fcddd95c5b81d0e7f211a78a64af5a4beef917794` |
| [Balanced-Plus patch](patches/TOD2-SLPS-25172-Balanced-Plus.xdelta), 19,729 bytes | `afce8006d73b7b30094dd8f9d721dfff292409e3a08c20d460485639d908a1bf` |
| Balanced-Plus ISO, PCSX2 CRC `F4011C27` | `b0ceb2c7fe93223ab3c6779e69095893a99f849115dcb6c95fe98b377206fbee` |

For the other presets substitute `PSP-QoL` or `Balanced-Plus` for `Balanced` in the example filenames. Boot the resulting ISO with gameplay cheats disabled. **Zone - Off**, **Quick spell cancel** and Field Debug stay separate. Back up your memory card and load through the game menu after a cold boot. Save states can restore code from another build. Test suspend loading on a duplicate card.

**Balanced and Balanced-Plus controls:** Hold **L1** on the victory results screen to see total Grade. Release it for the battle award. Press **L1 + R1 + L3** together with no other buttons to cycle random encounters **normal → half → off → normal**. The setting has no on-screen indicator and resets at boot. Hold **R2** for faster dialogue and timed message waits. Release it before a choice. Story events, movie playback and scripted battles still use the game's rules.

**Skit cue:** Listen for a short menu sound when the first available skit changes. Press **Select** to open chat as usual. The cue does not start a skit or add an on-screen icon.

## Select individual groups on the original ISO

1. Check the serial and CRC in PCSX2's game properties. Back up your save before testing, especially before spending Grade on a clear save.
2. Copy [SLPS-25172_A86BA5E4.pnach](cheats/SLPS-25172_A86BA5E4.pnach) into your configured PCSX2 **cheats** folder. If you already have a file of that name, keep a backup and merge the named groups.
3. Enable cheats and select the **ToD2** groups you want in the game's properties. Choose **at most one each** of the Zone resource, Grade Shop and Victory Grade options. Boot from a powered-off VM. Use a full shutdown and reboot when changing groups; disabling a group leaves any code already written in memory until the overlay reloads.

| Group | Effect |
| --- | --- |
| Grade Shop | Changes 13 of 24 prices. Artes and spells cost 1,200 each, enchants 800, double EXP 400. |
| Victory Grade | First playthrough only: positive victory Grade ×1.5, negative ×0.5 after the original difficulty limits. Rounds down to hundredths. Includes the result and best-Grade record. Separate non-victory deductions stay unchanged. |
| SP economy | Backstep and Press Guard attempts cost 2 SP. Magic Guard requires 12 SP and drains about 0.299 per tick. Miss cost 4. Guard rewards 6/12. Double-recovery timer 45 frames. |
| Critical SP | +8 SP, keeping the +5 TP award. |
| Kill SP | Adds 4 base SP after the existing enemy-defeat refund, subject to regular SP limits. |
| TP recovery | +25% passive recovery and eligible normal-hit gain. |
| Zone - Balanced | Right-side positive SP/TP gains use 80.078125% of the front-side rate with a recovery ceiling of 80. |
| Zone - Off | Right-side SP/TP gains and ceilings match the front side. |
| Physical damage | For party physical hits on enemies, multiply the attack input by 21/16. Apply 13/16 enemy defense on Normal and higher. The original minimum divisor of 50 remains. The two effects stack; final damage depends on defense and rounding. |
| Physical stagger | Add one quarter of the move's physical hit reaction value before the regular modifiers. |
| Mobility | Party movement factor ×19/16 in two directions. The backstep timer changes from 32 to 28. |
| Spirit Blaster and Press Guard | One extra point every fourth ordinary party hit. Critical award 5→6. State-5 defense 10→12, with four fewer frames of party recovery when at least five remain. |
| Cancel timing | Open the state-10 player link check up to four animation frames early. |
| Encounter rate | L1 + R1 + L3 cycles the field and world map distance multiplier. Bottle scaling and suppression flags still apply. |
| Dialogue speed | R2 invokes fast text printing and advances automatic message waits by three ticks per frame. Locked messages keep the normal timing. |
| Melee enchant costs | Reduce base SP on secondary effects 24–29 and 31. Existing rank discounts and TP costs stay in place. |
| Title growth | Rebuild future stat growth from the character's original profile and the selected title, clamped to 0–127. |
| PSP - Finance minister titles | Talk to the minister in Heidelberg Castle with at most 1,000 Gald for 清貧一直線 or at least 9,000,000 for ビッグ富豪. All six characters receive the award. If Kyle already owns that title, the event skips it. |
| Healing practice | Count a healing cast through 75% target HP, including exactly 75%. |
| Missed arte credit | Give one use on the missed-arte recovery path when a party technique is recorded. Keep the original hit rewards and 9,998 cap. |
| Grade balance | Hold L1 on victory results to display total Grade. |
| Immediate equipment | Make the equipped effects and Rebirth Doll eligible when the menu closes. Keep the battle's equipment-change marker. |
| Loni finisher | Require the deck brush for the random comedy version. The Kyle and New Game+ checks still apply. |
| Final Prayer | Give Loni's active Final Prayer the normal mystic-arte accuracy marker. The initiating Senkou Bappa still uses its own accuracy. |
| Skit chime | Check for an available skit every 64 eligible field frames. A new candidate triggers a sound. |
| Airship | Increase full throttle by 25%, allow descent from 20 height units and reduce the landing footprint. Terrain and obstacle checks remain active. |
| Refining | Preserve rank when synthesis fills a missing secondary effect candidate. Existing recipe and duplicate-effect rules still apply. |
| Rebirth Doll | Consume the equipped doll directly and request a stat refresh. Avoid adding a spare to the bag or depending on free bag space. |
| Zone tactics | Use the front-side result for the enemy AI test of whether the target is to the right. The effect on actual guard frequency needs playtesting. |
| Teammate AI | When two or more allies fall below the healer's strategy threshold, try Resurrection first. If no healing spell is usable, try Raise Dead for a fallen ally. At 80+ SP, advance the decision timer an extra tick while at least nine ticks remain. |
| Enemy and boss AI | On even rolls for ordinary actions, if the chosen attack is out of range, try the first affordable, weighted move in reach from the same rule. Keep the initial choice if none qualifies. Odd rolls, special movement, one-shot moves and reaction rules keep their usual behavior. |
| Quick spell cancel - Optional | Recovery after cancelling a cast changes from 16 to 8 frames. Regular casting stays unchanged. PNACH only. |
| PSP - Judas | Second playthrough onward, 50% roll for the hidden finisher. The story condition is preserved. |
| PSP - Non-victory Grade | Halve non-victory losses. |
| PSP - Keep suspend save | Skip automatic slot removal after a valid resume load. The normal save editor still accepts regular and clear saves only. |
| PSP - Fortuna | 150,000 base HP before difficulty scaling. |
| PSP - Restaurants | Carry up to three dishes with Reala or Harold, ease the final serving round and allow more time for sushi with up to four input symbols. |
| PSP - Timed events | Shorter blacksmith, seed growth and Hope Town waits. Preserves save timestamps and the final garden deadline. |
| PSP - Barbatos III | Easy and Normal: reduce five special reaction weights from 100 to 50. Keeps TP requirements and higher difficulty behavior. |
| PSP - Grade Shop | Use the PSP cost for each matching PS2 option, including 3,000 each for artes and spells and 2,000 for enchants. |
| PSP - Victory Grade | Halve negative victory Grade on every playthrough; preserve positive awards. |

Both Zone resource options preserve the existing behavior for spending resources. Zone tactics is independent. The two SP guard rewards are selected by the defender's hit counter; the relationship to Press Guard timing still needs a playtest. Several routines are shared by both teams. Check party and enemy behavior in battle.

**AI playtest:** The two AI groups are independent on the clean ISO and included in Balanced and Balanced-Plus. PSP QoL keeps the original decision routines. On a copied save, compare healing with one, two and three wounded allies, then disable Resurrection. Try a regular enemy and a boss at close and long range. Check that enemies still close gaps, give you time to react, and use their scripted counters.

## Rebuild with FTLC

The repository includes the ready-to-use PCSX2 patch and C23 source. To rebuild it, supply your own ISO. The tools identify supported discs by the internal boot executable and PCSX2 CRC. Any ISO filename works. Directory scans check `.iso` files directly inside the specified folder, ignoring case and skipping unrelated images.

The tested compiler is [FTLC 0.5.11](https://github.com/rysana-os/ftlc/releases/tag/0.5.11) for x64 Windows, which upstream marks experimental. Put `ftlc-x64-windows` on `PATH` as `ftlc.exe` or set `FTLC` to your compiler executable. In Command Prompt, choose the command that fits your setup:

```bat
rem Build and test with relative defaults: PS2 for input, cheats for output
build.cmd

rem Supply an ISO or a directory, then optionally an output directory
build.cmd "my discs\original.iso" "my patches"
build.cmd "my discs"

rem Build a new standalone ISO, or check an existing copy against the source
build.cmd image create "original.iso" "balanced.iso"
build.cmd image verify "original.iso" "balanced.iso"

rem Rebuild, encode, decode and compare. Use a new directory and allow 6.5 GB.
rem Put xdelta3.exe 3.3.0 on PATH or set XDELTA3 to the executable.
build.cmd release "original.iso" "workspace\release"
build.cmd release "original.iso" "workspace\portable" PSP-QoL
build.cmd release "original.iso" "workspace\combined" Balanced-Plus

rem Optional extra tests with your own extracted PSP BOOT.BIN and PS2 suspend slot
tools\test.exe PS2 cheats "BOOT.BIN" "BISLPS-25172ToD2sv00"

rem Optional read-only comparison of all five discs
build.cmd compare "my discs"

rem Build the separate field developer patch and run its offline tests
build.cmd field-debug "my discs"

rem Check the existing field developer patch without regenerating it
build.cmd field-test "my discs"
```

`build.cmd` resolves relative paths from the project root. It compiles the generator and tests, reads the ISO without modifying it, regenerates the patch and checks the actual PNACH against the disc. [tools/balance.h](tools/balance.h), [tools/ai.h](tools/ai.h) and [tools/qol.h](tools/qol.h) define the edits. The release command retains both local images and publishes the `.xdelta` in the chosen directory only after a successful binary comparison. Distribute only the delta. FTLC's built-in C library supplies 64-bit file offsets and directory access.

After compilation, `tod2.exe [ISO-or-directory] [output-directory]`, `tod2.exe field-debug [ISO-or-directory] [output-directory]` and `tools\compare.exe [directory]` run independently of the compiler. Direct invocations resolve relative paths from the current directory. Developer output defaults to `developer/`.

## What has been checked

- The decompressed battle scene matches the raw copy in `FILE.FPB` byte for byte. Each patch group checks its overlay and all original values before writing. Tests model PCSX2's extended conditions and writes, including conflicting edits and 20 other overlays.
- The image writer copies the original ISO and applies the preset to the ELF, Grade Shop and both copies of the battle and world code. [The type-3 encoder](tools/pack.c) reuses intact token groups and accounts for references to edited bytes. The battle stream uses 210,093 bytes for Balanced, 210,324 for PSP QoL and 210,111 for Balanced-Plus of the original 210,331. The two airship presets use 102,332 of the original 102,349 world bytes. The encoder checks the decoded overlays byte for byte. The archive directory, scene offsets and field script files stay intact. The writer compares the full output with the clean image plus the selected edits.
- xdelta3 3.3.0 encoded and reconstructed all three full images. `tools\image.exe compare` checked all 3,234,004,992 bytes per pair, with zero differences. Tests matched all three disc presets to their PNACH selections.
- [tools/test.c](tools/test.c) runs selected original and patched MIPS paths with a small [test interpreter](tools/ee_test.h). It checks shop purchases/refunds, Grade math, the battle counter, resource gains and limits, critical hits, kills, and Gald totals.
- The finance minister test runs the PS2 event interpreter and checks all six character records across 48 Gald and ownership cases. The title-award handler selects the loop character only on the minister's map across 461 field scripts. Rebirth Doll tests cover empty and full bags and a second knockout.
- AI tests cover healing, revival, disabled spells, SP and TP thresholds. For 933 enemy templates, 2,818 rules × 100 rolls × three distance/TP setups gave 845,400 comparisons. All 38,769 changed choices were affordable, in range and weighted in the selected rule. These are simulated decisions; actual encounter frequency and difficulty still need playtesting.
- The project owner confirmed map wrapping and the character viewer in PCSX2 with the optional Field Debug patch. The viewer displays models; it cannot edit the battle party.
- **In-game checks still needed:** boot, load a copied save, enter two battles separated by a menu, and compare movement, guard behavior, physical damage and spell damage. Test the encounter chord on foot and on the world map. Check R2 during dialogue, timed pages and choices. Try a Rebirth Doll with zero and several spares, compare synthesis previews and results, and save/reload the copy. Test Grade checkout on a copied clear save. Translation compatibility remains unverified.

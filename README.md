# Tales of Destiny 2 — PS2 improvement mod prototype

**Target:** original Japanese PS2 release `SLPS-25172`, PCSX2 CRC `A86BA5E4`. The [design and address log](ToD2_PS2_Improvement_Mod_Design_v1.0.md) tracks the rest of the roadmap.

**Release format:** The current prototype uses PCSX2 `.pnach` cheats. The final disc patch will use [xdelta3 v3.3.0](https://github.com/jmacd/xdelta/releases/tag/v3.3.0). The prototype runs without xdelta3.

**Other discs:** [PS2 revision comparison and Destiny DC findings](PS2_Comparison.md). The optional comparison reads all five PS2 images. The patch builder only needs the original disc.

**Optional developer menu:** [Field Debug PNACH](developer/SLPS-25172_A86BA5E4-FieldDebug.pnach) enables the original map selector and an experimental party character viewer. Read the [controls and save precautions](PS2_Field_Debug.md) before use. The regular patch works independently.

**Save editor:** `build.cmd editor` builds the [Windows save editor](Save_Editor.md) for extracted version 9 slots. Prepare Grade Shop balances, switch battle formations, set HP, TP, Spirit Blaster gauge and learned technique counts, or compare two saves. The editor exports to new files only and runs without a disc.

## Try the patch

1. Check the serial and CRC in PCSX2's game properties. Back up your save before testing, especially before spending Grade on a clear save.
2. Copy [SLPS-25172_A86BA5E4.pnach](cheats/SLPS-25172_A86BA5E4.pnach) into your configured PCSX2 **cheats** folder. If you already have a file of that name, keep a backup and merge the named groups.
3. Enable cheats and select the **ToD2** groups you want in the game's properties. Choose **at most one** Zone option. Boot from a powered-off VM. Use a full shutdown and reboot when changing groups; disabling a group leaves any code already written in memory until the overlay reloads.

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

Both Zone options preserve the existing behavior for spending resources. They leave HP healing and enemy guard AI alone. The two guard rewards are selected by the defender's hit counter; the exact relationship to Press Guard timing still needs a playtest. The changes target shared combat routines. Check both party and enemy behavior in battle.

## Rebuild with FTLC

The repository includes the ready-to-use PCSX2 patch and C23 source. To rebuild it, supply your own ISO. The tools identify supported discs by the internal boot executable and PCSX2 CRC. Any ISO filename works. Directory scans check `.iso` files directly inside the specified folder, ignoring case and skipping unrelated images.

The tested compiler is [FTLC 0.5.11](https://github.com/rysana-os/ftlc/releases/tag/0.5.11) for x64 Windows, which upstream marks experimental. Put `ftlc-x64-windows` on `PATH` as `ftlc.exe` or set `FTLC` to your compiler executable. In Command Prompt, choose the command that fits your setup:

```bat
rem Build and test with relative defaults: PS2 for input, cheats for output
build.cmd

rem Supply an ISO or a directory, then optionally an output directory
build.cmd "my discs\original.iso" "my patches"
build.cmd "my discs"

rem Optional read-only comparison of all five discs
build.cmd compare "my discs"

rem Build the separate field developer patch and run its offline tests
build.cmd field-debug "my discs"

rem Check the existing field developer patch without regenerating it
build.cmd field-test "my discs"
```

`build.cmd` resolves relative paths from the project root. It compiles the generator and tests, reads the ISO without modifying it, regenerates the patch and checks the actual PNACH against the disc. Edit [tools/balance.h](tools/balance.h) to change the preset; rebuilding replaces the generated file. FTLC's built-in C library supplies 64-bit file offsets and directory access.

After compilation, `tod2.exe [ISO-or-directory] [output-directory]`, `tod2.exe field-debug [ISO-or-directory] [output-directory]` and `tools\compare.exe [directory]` run independently of the compiler. Direct invocations resolve relative paths from the current directory. Developer output defaults to `developer/`.

## What has been checked

- The decompressed battle scene matches the raw copy in `FILE.FPB` byte for byte. Each patch group checks its overlay and all original values before writing. Tests model PCSX2's extended conditions and writes, including conflicting edits and 20 other overlays.
- [tools/test.c](tools/test.c) runs selected original and patched MIPS paths with a small [test interpreter](tools/ee_test.h). It checks shop purchases/refunds, Grade math, the battle counter, resource gains and limits, critical hits, kills, and Gald totals.
- The project owner confirmed map wrapping and the character viewer in PCSX2 with the optional Field Debug patch. The viewer displays models; it cannot edit the battle party.
- The **balance patch and translation compatibility** still need in-game testing. Compare the Grade Shop prices and deduction on a copied clear save. On a first-playthrough save, check positive and negative victory Grade, then compare SP/TP on each side of an enemy. Reopen a different menu and enter another battle to check overlay reloads. Avoid renaming the patch to target a different CRC without verifying that revision.

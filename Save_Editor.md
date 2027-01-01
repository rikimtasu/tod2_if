# ToD2 save editor — first build

For the original Japanese PS2 release `SLPS-25172`, using an extracted `ToD2save` version 9 file. Run `build.cmd editor` with the [FTLC setup](README.md#rebuild-with-ftlc) to build `tod2-save.exe`. The editor runs offline without a game disc or emulator.

## Make a test copy

1. Close PCSX2. Back up the entire slot folder and keep the backup separate from your test card.
2. Open `tod2-save.exe`. Choose **Open save** and select the **extensionless file inside the slot folder**, for example `BISLPS-25172ToD2sv01` inside `BISLPS-25172ToD2sv01/`. You can also drop the folder onto the executable in Explorer.
3. Check the save type and balances, change the desired fields and choose **Export copy**. Give it a new filename outside the memory card. The editor verifies the exported bytes and refuses to replace existing files. **Reset edits** returns to the loaded values.
4. To playtest on a **duplicate folder card**, replace only the corresponding extensionless file in that duplicate with the export. Restore the exact original filename, with no `.save` extension. Keep the directory name, `icon.sys`, `icon.ico`, `_pcsx2_index` and `_pcsx2_meta` files. Use the duplicate card and load the slot through the game menu. A save state can restore an older memory image.

Whole `.ps2` card images, `.p2s` states, resume files and other regional formats are outside this build's scope. A directory ending in `.ps2` can be a PCSX2 folder card: select the **slot subfolder**. The payload has no independently verified region tag; use files from the target game only.

## Supported changes

| Field | Clear save | Regular save |
| --- | --- | --- |
| Grade | 0.00–99,999.00 | Same |
| Clear count | 1–99 | Existing positive counts only; a first playthrough stays at 0 |
| Gald / Lens | Display only | 0–9,999,999 / 0–100; experimental |
| Stored party | Display only | Reorder existing members; experimental |
| Level, HP, EXP, playtime, battles, best Grade | Display only | Display only |

New Game+ builds a new party and wallet. The editor leaves story progression, clear-save status, recruitment flags, stats and equipment alone. A stored character record does not establish that the character has joined. For party testing, use a regular save where the desired characters are already available.

### Grade Shop presets

Each preset **replaces** the balance. It does not buy anything or change prices. For a boundary test, `3199.99` gives only 3,199 spendable Grade. Fractional Grade stays in the balance after checkout.

| Preset | Grade | Intended test |
| --- | ---: | --- |
| Balanced | 3,200 | Artes 1,200 + spells 1,200 + enchants 800 with the separate Grade Shop cheat enabled |
| Original | 15,000 | Same three purchases at 5,000 each, using stock prices |
| Maximum | 99,999 | Test any permitted combination at the game's balance cap |

## Command line

```bat
tod2-save.exe inspect "saves\BISLPS-25172ToD2sv01"
tod2-save.exe edit "saves\BISLPS-25172ToD2sv01" "balanced.save" --grade 3200.00 --clears 2
tod2-save.exe compare "saves\BISLPS-25172ToD2sv01" "balanced.save"
```

For a regular save, use `--gald`, `--lens` and `--party` independently. Supply all current IDs exactly once. Example: `--party 3,1` swaps a two-member Kyle/Loni party. IDs: 1 Kyle, 2 Reala, 3 Loni, 4 Judas, 5 Nanaly, 6 Harold. Comparison counts every changed byte and reports up to 64 ranges, including CRC differences.

## Evidence and validation

The retail writer at EE `0x142F1C` copies `0x3038` bytes from `0x1B8278` to file offset `0x480`. Normal loading reverses the copy at `0x100C74` / `0x100CF0`. The New Game+ check at `0x100F04` tests flag `0x08` in this block at relative offset `0x1ED6`. The handler at `0x14C994` restores the clear count and Grade after resetting the game state.

| File offset | Representation |
| --- | --- |
| `0x0000`, `0x0008` | `ToD2save`, little-endian version 9; total size `0x7480` bytes |
| `0x0080`, `0x0480` | Preview and main character tables, stride `0x50` and `0x234`; display the six main records |
| `0x0300`, `0x1620` | Six roster IDs in the preview and game state |
| `0x0340`, `0x230C` / `0x0344`, `0x2310` | Gald / Lens, each stored twice |
| `0x0010`, `0x033E`, `0x2355` | Clear count in header, preview and game state |
| `0x2356` | Flags, including the clear-save bit; never edited |
| `0x2FE8` | Current Grade as a 32-bit little-endian count of hundredths |
| `0x037C`, `0x747C` | Preview CRC and full-file CRC |

CRC-32/BZIP2 uses `0x04C11DB7`, non-reflected, initial and final XOR `0xFFFFFFFF`. Compute the preview over `[0x80,0x380)` with its own CRC field zeroed, then the entire file including that preview CRC with the last four bytes zeroed. Invalid CRCs or mismatched editable preview fields stop editing.

`build.cmd save-test "slot" "disc-directory"` runs the original ELF's table initializer (`0x143A38`) and CRC routine (`0x143978`) in the test interpreter, compares both CRCs and verifies an unchanged round trip. With a clear save it also exercises the New Game+ transfer and the three Grade Shop purchases under both price sets. `tod2-save.exe --ui-test "slot"` checks the native dialog without writing files. A genuine clear save passed the offline checks. Regular-save edits have only been tested with a synthetic fixture. In-game loading and saving after edits still require a playtest.

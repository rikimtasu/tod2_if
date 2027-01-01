# ToD2 save editor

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
| Stored party | Display only | Reorder existing members; first four are the battle party |
| Current HP | Display only | 1 through current maximum for living members |
| Current TP / Spirit Blaster gauge | Display only | Whole TP 0–100 / gauge 0–999 |
| Arte and spell use counts | Display only | 0–9,998 for learned techniques |
| Stats, equipment, enchants, level, EXP, playtime, battles, best Grade | Display only | Display only |

New Game+ builds a new party and wallet. The editor leaves story progression, clear-save status, recruitment flags, stats and equipment alone. A stored character record does not establish that the character has joined. For party testing, use a regular save where the desired characters are already available.

### Combat setup

Click a character name to see that character's stats, equipment and techniques. The **Party order** list controls the lineup; use **Move up** and **Move down** to swap members between the first four positions and the reserves. Changing the party order leaves each character's individual data in place.

Choose a technique to see both enchant ID/level pairs and edit its use counter. Technical IDs come from the save, and the short English names follow the Japanese game table. Locked techniques are read-only. Changing a counter does not run the game's unlock events. Equipment rows show the item ID and two slot ID/level pairs. Zero denotes an empty slot. Equipment and enchant IDs, stat values and growth data are for inspection only.

Presets apply to the current in-memory edits. To combine them, choose a formation first and then a resource preset. **Reset edits** restores the entire slot. Use separate exports for independent comparisons.

| Button / CLI preset | Effect |
| --- | --- |
| Melee party / `melee` | Kyle, Loni, Judas and Nanaly; Reala and Harold in reserve. Requires six members. |
| Caster party / `casters` | Reala, Harold, Nanaly and Judas; Kyle and Loni in reserve. Requires six members. |
| 991 gauge / `guard` | Set the first four members' Spirit Blaster gauges to 991. With no other gauge changes, +8 reaches 999 while +10 crosses the activation threshold of 1,000. Other battle conditions may block activation. |
| 10 TP / `low-tp` | Set the first four members to 10 TP to compare recovery. Both resource presets preserve reserves. |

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
tod2-save.exe details "regular.save" 1
tod2-save.exe edit "regular.save" "magic-test.save" --preset casters --preset low-tp
tod2-save.exe edit "regular.save" "kyle-test.save" --hp 1:250 --tp 1:20 --sbm 1:991 --uses 1:1:99
```

For a regular save, use `--gald`, `--lens` and `--party` independently. Supply all current IDs exactly once. Example: `--party 3,1` swaps a two-member Kyle/Loni party. IDs: 1 Kyle, 2 Reala, 3 Loni, 4 Judas, 5 Nanaly, 6 Harold. Comparison counts every changed byte and reports up to 64 ranges, including CRC differences.

`--hp`, `--tp` and `--sbm` take `characterID:value`. `--uses` takes `characterID:techniqueID:count`. `details` lists available technique IDs for one character. Character options follow the character ID even after a formation change. TP can have a fractional value in the original; it stays byte-identical unless you change TP.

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

For character ID `i` (1–6), the base is `0x480 + (i-1) * 0x234`. The preview starts at `0x80 + (i-1) * 0x50`. The battle code at EE `0x2B5BBC` copies four IDs from the six-byte roster. At `0x2B5CF0`, it resolves the chosen character's record plus `0x34`.

| Character-relative offset | Evidence |
| --- | --- |
| `+0x3E`, `+0x42` | Current and maximum HP as halfwords. Current HP also updates preview `+0x18`. |
| `+0x46` through `+0x72`, stride 4 | Twelve displayed stat halfwords. Battle initialization transfers these at `0x2E699C`–`0x2E6A14`; the adjacent growth values stay untouched. |
| `+0x8C` | Spirit Blaster halfword read at `0x2E6B10` and written back at `0x2E6C84`. |
| `+0xD6`, stride 10, 21 records | ID, flags, two enchant pairs, use count at `+6`, then two preserved bytes. `0x2D3E50` locates the record and `0x2C9D28` increments the counter up to `0x270E`. The Grade Shop's carryover paths separate learned bit 0 and spell bit 3. |
| `+0x1A8`, stride 6, 7 records | Equipped item ID, two slot IDs and their levels. The status overlay reads these at `0x29C2B0`; the slot carryover code starts at `0x14CD88`. |
| `+0x220` | Current TP as a float, transferred into battle at `0x2E69BC`. Whole-value edits update preview `+0x1C` as well. |

CRC-32/BZIP2 uses `0x04C11DB7`, non-reflected, initial and final XOR `0xFFFFFFFF`. Compute the preview over `[0x80,0x380)` with its own CRC field zeroed, then the entire file including that preview CRC with the last four bytes zeroed. Invalid CRCs or mismatched editable preview fields stop editing.

`build.cmd save-test "slot" "disc-directory"` runs the original ELF's table initializer (`0x143A38`) and CRC routine (`0x143978`) in the test interpreter, compares both CRCs and verifies an unchanged round trip. A clear save exercises the New Game+ transfer and three Grade Shop purchases. A regular save exercises the battle roster copy, character lookup, HP, TP, gauge, stat transfers and learned technique counters. `tod2-save.exe --ui-test "slot"` checks the native dialog without writing files. Both a genuine clear save and a six-member regular save have been tested offline. Loading, entering battle and saving again in PCSX2 still need a playtest.

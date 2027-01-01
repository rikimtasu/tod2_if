# ToD2 save editor

For the original Japanese PS2 release `SLPS-25172`, using an extracted `ToD2save` version 9 file. Run `build.cmd editor "original.iso"` with the [FTLC setup](README.md#rebuild-with-ftlc) to build `tod2-save.exe`. `build.cmd editor` also looks for a clean disc in `PS2/`. The compiler uses a local numeric equipment and title catalog generated in `tools/retail.inc`. Keep that file local. A build without the catalog supports basic edits, inventory, learning and enchants; level changes, base stats, equipment swaps, equipped slots and titles require the catalog. Once compiled the editor runs offline without a game disc or emulator.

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
| Level / total EXP | Display only | 1–200 / 0–20,000,000, synchronized with the next-level counter and preview |
| Base stats / title | Display only | 13 base stats, owned titles, recalculated growth and displayed values |
| Techniques / enchants | Display only | Learn recorded moves, change enchant ranks 1–4, assign or clear compatible effects |
| Equipment / bag | Display only | Swap compatible gear; edit two slots per item; add or replace a bag entry |
| Supplies / difficulty | Display only | IDs 1–37 up to the save's capacity / setting 0–5 |
| Playtime, battles, best Grade | Display only | Display only |

New Game+ builds a new party and wallet. The editor leaves story progression, clear-save status and recruitment flags alone. A stored character record does not establish that the character has joined. For party testing, use a regular save where the desired characters are already available.

### Combat setup

Click a character name to see that character's stats, equipment and techniques. The **Party order** list controls the lineup; use **Move up** and **Move down** to swap members between the first four positions and the reserves. Changing the party order leaves each character's individual data in place.

Open **Battle notes** for a short reminder about SP, positioning, enchant slots and the mod controls. The [player feedback notes](Player_Feedback.md) include the differences between the PS2 presets.

Choose a technique to see both enchant ID/level pairs and edit its use counter. Technical IDs come from the save, and the short English names follow the Japanese game table. Learn a locked technique before setting its use count. Changing a counter does not run the game's unlock events. Equipment rows show the item ID and two slot ID/level pairs. Zero denotes an empty slot.

### Character and items

Select the member on the main screen and click **Character and items…**. Pick a category and an entry. The edit field shows its values with colons between them. For example, under **Base stats** select `atk`, enter `atk:350`, then click **Apply entry**. Check the updated preview. **Keep changes** returns applied entries to the main editor. **Cancel** discards changes from this visit. Finish with **Export copy**. Changing the category or pressing Keep changes without applying the entry discards any unsubmitted text.

- **Levels:** A level change starts that level at its minimum EXP. Editing total EXP calculates the matching level and preserves partial progress. Level projection uses the selected title's growth profile across the intervening levels. Historical title changes, event rewards, cooking experience and skill unlocks cannot be inferred. Set the title first, then level or EXP, then any individual base stats. Lowering maximum HP can also lower current HP.
- **Title repair:** Under **Owned titles**, apply the current title again to restore the character's original growth profile plus that title's modifiers. In the CLI, read the current ID with `details`, then use `--title ID:ownedTitle`. This repairs future growth and removes any accumulated title-switch bonuses. It preserves earned levels and base stats. A title with a penalty may still reduce growth to zero while equipped.
- **Stats:** `maxhp` 160–9,999, `atk` 10–800, `def` 10–600. `int`, `hit`, `evade`, `luck`, `spregen`, `spcost`, `tpregen`, `tpcost`, `cast` and `crit` accept 10–300. The permanent stat and the displayed total can differ because of gear and titles. An explicit stat edit uses whole points.
- **Learning:** Choose an existing technique or `all` to set the learned bit for this character's list. New technique records are never inserted. To assign an enchant, set its learned rank first. Assignment uses `technique:side:effect:rank`, with sides 1 and 2. Use `0:0` for the effect and rank to clear one side. Reduce assigned ranks before lowering a learned rank. Some techniques have restricted slots.
- **Equipment:** Positions 1–7 follow the main window. Bag numbers are 1–512. Use bag 0 to add to the first empty entry. Giving an occupied bag number replaces its item. Equipping swaps the entire six-byte item with the bag entry. Items are 120–468. Each effect uses an ID 1–88 and rank 1–8, or `0:0` for an empty slot. The editor sorts the effects by rank then ID. Item, enchant and title labels use numeric IDs. A valid numeric combination may be unavailable through regular play.
- **Difficulty:** 0 Easy, 1 Normal, 2 Second, 3 Hard, 4 Mania, 5 Unknown. Changing the setting leaves unlock flags intact. The game may reset a locked choice.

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
| Balanced | 3,200 | Artes 1,200 + spells 1,200 + enchants 800 on the Balanced disc or with the Grade Shop cheat enabled |
| PSP | 8,000 | Artes 3,000 + spells 3,000 + enchants 2,000 with PSP QoL. Balanced-Plus uses 3,200. |
| Original | 15,000 | Same three purchases at 5,000 each, using stock prices |
| Maximum | 99,999 | Test any permitted combination at the game's balance cap |

## Command line

```bat
tod2-save.exe inspect "saves\BISLPS-25172ToD2sv01"
tod2-save.exe edit "saves\BISLPS-25172ToD2sv01" "balanced.save" --grade 3200.00 --clears 2
tod2-save.exe compare "saves\BISLPS-25172ToD2sv01" "balanced.save"
tod2-save.exe details "regular.save" 1
tod2-save.exe inventory "regular.save"
tod2-save.exe edit "regular.save" "growth.save" --title 1:1 --level 1:100 --stat 1:atk:500
tod2-save.exe edit "regular.save" "progress.save" --exp 1:673541 --difficulty 3 --item 1:10
tod2-save.exe edit "regular.save" "techniques.save" --learn 6:84 --uses 6:84:99 --rank 1:1:4 --enchant 1:1:1:1:3
tod2-save.exe edit "regular.save" "gear.save" --gear 0:160:1:4:0:0 --slots 1:1:1:8:2:8
tod2-save.exe inventory "gear.save"
rem Use the actual bag number from inventory in place of 24
tod2-save.exe edit "gear.save" "equipped.save" --equip 1:1:24
tod2-save.exe edit "regular.save" "magic-test.save" --preset casters --preset low-tp
tod2-save.exe edit "regular.save" "kyle-test.save" --hp 1:250 --tp 1:20 --sbm 1:991 --uses 1:1:99
```

For a regular save, use `--gald`, `--lens` and `--party` independently. Supply all current IDs exactly once. Example: `--party 3,1` swaps a two-member Kyle/Loni party. IDs: 1 Kyle, 2 Reala, 3 Loni, 4 Judas, 5 Nanaly, 6 Harold. Comparison counts every changed byte and reports up to 64 ranges, including CRC differences.

`--hp`, `--tp` and `--sbm` take `characterID:value`. `--uses` takes `characterID:techniqueID:count`. `details` lists the character's available IDs. CLI options apply from left to right; the examples assume a party and move list that support the selected IDs. Character options follow the character ID even after a formation change. TP can have a fractional value in the original; it stays byte-identical unless you change TP.

## Evidence and validation

The retail writer at EE `0x142F1C` copies `0x3038` bytes from `0x1B8278` to file offset `0x480`. Normal loading reverses the copy at `0x100C74` / `0x100CF0`. The New Game+ check at `0x100F04` tests flag `0x08` in this block at relative offset `0x1ED6`. The handler at `0x14C994` restores the clear count and Grade after resetting the game state.

| File offset | Representation |
| --- | --- |
| `0x0000`, `0x0008` | `ToD2save`, little-endian version 9; total size `0x7480` bytes |
| `0x0381`, `0x038A` | Difficulty and read-only item cap |
| `0x162C`, `0x16AC` | Supply table indexed by ID and 512 six-byte bag entries |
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
| `+0x34`, `+0x38`, `+0x3C` | Total EXP, EXP to next level, level; preview `+0x10`, `+0x14`, `+0x0E`. Thresholds from `0x14F6F0` and `0x14F750`. |
| `+0x3E`, `+0x42` | Current and maximum HP as halfwords. Preview `+0x18`, `+0x1A`. |
| `+0x40` through `+0x72`, stride 4 | Base and displayed stat halfwords. HP uses whole units, other base stats use 1/16 points. Growth limits follow `0x14FA18`. |
| `+0x94`, `+0x210` | Signed growth bytes and current title. The owned-title bitset starts at `+0x20`. |
| `+0xA2` | 26 enchant ID/rank pairs. |
| `+0x8C` | Spirit Blaster halfword read at `0x2E6B10` and written back at `0x2E6C84`. |
| `+0xD6`, stride 10, 21 records | ID, flags, two enchant pairs, use count at `+6`, then two preserved bytes. `0x2D3E50` locates the record and `0x2C9D28` increments the counter up to `0x270E`. The Grade Shop's carryover paths separate learned bit 0 and spell bit 3. |
| `+0x1A8`, stride 6, 7 records | Equipped item ID, two slot IDs and their levels. The status overlay reads these at `0x29C2B0`; the slot carryover code starts at `0x14CD88`. |
| `+0x220` | Current TP as a float, transferred into battle at `0x2E69BC`. Whole-value edits update preview `+0x1C` as well. |

CRC-32/BZIP2 uses `0x04C11DB7`, non-reflected, initial and final XOR `0xFFFFFFFF`. Compute the preview over `[0x80,0x380)` with its own CRC field zeroed, then the entire file including that preview CRC with the last four bytes zeroed. Invalid CRCs or mismatched editable preview fields stop editing.

Build the full editor first. `build.cmd save-test "slot" "disc-directory"` runs the original ELF's table initializer (`0x143A38`) and CRC routine (`0x143978`) in the test interpreter, compares both CRCs and verifies an unchanged round trip. A clear save exercises the New Game+ transfer and three Grade Shop purchases. A regular save exercises the battle roster copy, character lookup, HP, TP, gauge, stat transfers and learned technique counters. The six-member fixture matched all 200 level thresholds and 1,680 retail stat refreshes at `0x154658`, including 959 compatible item swaps and 72 owned titles. The interpreter models the bulk copy and clear functions with host memory operations. `tod2-save.exe --ui-test "slot"` checks the native dialogs without writing files. Loading, entering battle and saving again in PCSX2 still need a playtest.

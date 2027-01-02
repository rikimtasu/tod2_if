# Tales of Destiny 2 — PSP bug fixes in the PS2 mod

**Balanced, PSP QoL and Balanced-Plus now award 清貧一直線 and ビッグ富豪 to all six characters.** All three presets also consume the equipped Rebirth Doll on revival, prevent negative growth overflow and remove a title-switch exploit that PSP retained in some cases.

Sources: [称号バグ (title bug)](https://w.atwiki.jp/talesofdic/pages/1806.html), [PSP wiki fix list](https://w.atwiki.jp/psp_tod2/pages/6.html) and the [SLPS-25172 generator](tools/patch.c#L138-L231). The [PNACH](cheats/SLPS-25172_A86BA5E4.pnach) column names selectable groups. **No** means no corresponding edit was found.

| Issue | PSP | Balanced | PSP QoL | Balanced-Plus | PNACH |
| --- | --- | --- | --- | --- | --- |
| Non-HP growth overflows at +8 | Fixed | Capped at +7.9375 | Capped at +7.9375 | Capped at +7.9375 | Title growth |
| Removing a title after growth was clamped to zero inflates the rate | Still possible with fewer titles | Fixed | Fixed | Fixed | Title growth |
| [Revised title bonuses](https://w.atwiki.jp/psp_tod2/pages/12.html) | Rebalanced | No | No | No | No |
| Only Kyle earns 清貧一直線 or ビッグ富豪 | Fixed | Fixed | Fixed | Fixed | PSP - Finance minister titles |
| [Rebirth Doll](https://w.atwiki.jp/tod2/pages/58.html) returns to inventory after revival | Fixed | Fixed | Fixed | Fixed | Rebirth Doll |
| [Tag timer runs while reading a sign; equipped Moon Selector fails to carry over](https://www.pluto-dm.com/tod2/psp01.html) | Reported fixed | No | No | No | No |
| [Follow-up spell triggered after a normal attack or arte](https://w.atwiki.jp/tod2/pages/27.html) | Reported fixed | No | No | No | No |
| Dialogue/skit typos, getting stuck in a wall in future Aigrette, entering the Egg of God (神のたまご) during the ending | Reported fixed | No | No | No | No |

## Checking the finance minister awards

Use a copy of a save from before Kyle earned the title. Speak to the [finance minister in Heidelberg Castle](https://www.pluto-dm.com/tod2/get06.html#fin) with 1,000 Gald or less for 清貧一直線, or 9,000,000 Gald or more for ビッグ富豪. Check all six title lists, save and reload. Between those thresholds, neither title should unlock.

**Existing saves:** Both games check Kyle's ownership before starting each award loop. If he already has a title, talking to the minister again skips that award. The patch leaves this check in place.

## What the original games and patch show

The [offline tests](tools/test.c#L419-L466) run the original and patched PS2 growth calculations for both examples from the linked article. The [optional PSP test](tools/test.c#L1052-L1064) checks the instructions and title data in the Japanese `BOOT.BIN` (3,466,076 bytes). PSP findings come from static comparison. Live gameplay remains untested. Addresses below are PS2 EE addresses and PSP file offsets, except for scripts.

- **Overflow.** Kyle's Grand Champion (`0x6D`) gives `64 + 96 = 160` raw attack growth (+10). Retail PS2 reads that byte back as −96 (−6); PSP stores all 160 in 16 bits. The [mod](tools/qol.h#L139-L154) caps it at 127 (+7.9375). Compare PS2 `0x1545C8–0x154608` and PSP `0xECBC8–0xECC30`; Kyle's profiles are at `0x1BE3F8` / `0x21AF30`, title rows at `0x1C3BB8` / `0x274C24`.
- **Switching titles.** On PS2, equipping Grand Chef (`0x48`) and returning to a neutral title changes Kyle's evasion growth from +1.75 to +3. The mod restores +1.75. PSP still subtracts the full old modifier from the clamped value. Grand Chef changes evasion by −48 raw units on PS2 and −16 on PSP (`0x1C3968` / `0x2749D4`). Kyle starts at 28, so the example no longer hits zero on PSP. Loni starts at 8 (`0x21B348`), so switching to a neutral title can still give `8 → 0 → 16`. The mod rebuilds from the original profile plus the selected PS2 bonus on each switch. It cannot recover missed level gains. [Tests cover 159 title IDs across six actors](tools/test.c#L457-L465).
- **Finance minister.** Both games loop over IDs 1–6. PS2 `SCED` member `0x1938` passes `81` (Kyle) at `0x215` / `0x2D2` for titles `0x65` / `0x64`. PSP `file.fpb` at `0x1406E254` (type 4, decompressed offsets `0x328` / `0x3E6`) passes the variable `24 2A` for both. The [PS2 award handler](tools/qol.h#L156-L179) redirects the call at `0x127CF4` to read that variable at `0x1CF232` for these two awards. The script stays byte-identical. The [event tests](tools/test.c#L636-L684) run the original and patched PS2 interpreter through 48 combinations of Gald, ownership and patch state and compare all six character records. The [map tests](tools/test.c#L703-L745) check both awards against all 461 scripts; only `0x1938` has the required text offset `0xFB2`.
- **Rebirth Doll.** PSP checks item `0x1B6` at `0x34904` and clears slot 7 via `0x560FC–0x56144` and `0xEC46C–0xEC484`. PS2 checks `0x1B0` at `0x2C5F60` and uses inventory transfers at `0x2E7E08`. The [mod](tools/qol.h#L188-L200) clears the equipped record at `0x2E7E2C` and preserves spares. [Tests](tools/test.c#L480-L493) cover empty/full bags and a second knockout. PSP QoL keeps the original delay before newly equipped items take effect.

**Unconfirmed:** The [Destiny 2 index](https://w.atwiki.jp/talesofdic/pages/4599.html) also names [命中バグ](https://w.atwiki.jp/tod2/pages/42.html): a missed follow-up counts toward a chain while the first attack is hitting. [One player reports it absent on PSP](https://m.ruliweb.com/game/78841/read/9329290). The PSP fix list names only the related spell glitch. No preset or PNACH explicitly fixes this chain behavior; [Missed arte credit](tools/qol.h#L232-L240) changes practice counts and [Final Prayer](tools/qol.h#L333-L351) changes one finisher's accuracy.

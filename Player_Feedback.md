# Player feedback and PSP options for the PS2 release

The [Game Catalog article on Tales of Destiny 2](https://w.atwiki.jp/gcmatome/pages/750.html) describes difficulties with the PS2 game under 「その他の問題点」 and lists handheld changes under 「追加、変更点(PSP版)」. These are player reports. The implementation below uses the Japanese PS2 retail routines and the numeric PSP shop data. See the [preset downloads and checksums](README.md) and [save editor](Save_Editor.md).

## What to try

| Issue | Change | Presets |
| --- | --- | --- |
| A title can leave a stat with permanently altered growth | Switching titles rebuilds future growth from the character's original profile. Reapply the current title in the editor to repair an existing save. This also removes accumulated title-switch bonuses. | All |
| Healing practice is difficult to earn | Healing counts when target HP is at most 75% of maximum. At 1,000 max HP, 750 qualifies and 751 does not. | All |
| An arte can miss and earn no practice | Count a recorded party technique once on its missed-attack recovery path. Normal swings and enemy attacks earn no player credit. An action interrupted before recovery may still miss the check. | Balanced, Balanced-Plus |
| Only Kyle gets the finance minister titles | The minister awards 清貧一直線 (up to 1,000 Gald) and ビッグ富豪 (at least 9,000,000 Gald) to all six characters. Each award requires that Kyle has yet to earn it. | All |
| A Rebirth Doll can return to the bag after revival | Consume the equipped doll and leave all spares in place. | All |
| Equipment effects take seconds to activate | The 180-frame swap timer starts at 1, the game's active state. This includes the Rebirth Doll check. | Balanced, Balanced-Plus |
| Total Grade is hidden during a playthrough | Hold **L1** on victory results. The renderer substitutes the full balance for the animated award and restores the award when released. The editor also shows total and spendable Grade. | Balanced, Balanced-Plus |
| Loni's strong finisher randomly becomes a joke attack | With a normal weapon the finisher stays reliable. The deck brush retains the 50% chance when Kyle and the prior-clear conditions are met. | Balanced, Balanced-Plus |
| Final Prayer misses more often than other mystic artes | Use the retail mystic-arte accuracy marker during Loni's finisher from [Senkou Bappa](https://www.pluto-dm.com/tod2/skl03.html). The initiating attack keeps its normal accuracy. | Balanced, Balanced-Plus |
| Players have to guess when chat is available | A short sound plays when the first eligible skit changes to a nonzero ID. Press **Select** as usual. Special skit exceptions outside the normal candidate list can still be silent. | Balanced, Balanced-Plus |
| The airship is slow and hard to land | Full throttle rises by 25%. The landing altitude tolerance rises from 14 to 20, and the two sample radii shrink from 2.5/3.5 to 2/3. Invalid terrain and nearby obstacles can still prevent landing. | Balanced, Balanced-Plus |
| Serving and sushi get very difficult, especially for Harold | Reala and Harold can carry three dishes. The last serving round has two fewer customers. The later patience calculations use a 50-second base. Sushi reduces the character-dependent time penalty from 60 to 45 per unit and caps the input set at four. | PSP QoL, Balanced-Plus |
| Some side events involve long waits | Faster smith development and commissions, earlier growth stages in Liene's garden and a shorter Hope Town waiting check. The overall clock and final garden deadline are unchanged. | PSP QoL, Balanced-Plus |
| Barbatos can counter almost every eligible action | In the third fight on Easy and Normal, five casting and technique reactions use 50% weight. The other rolls use the game's existing fallback. Higher difficulties retain their original weights. | PSP QoL, Balanced-Plus |
| Judas's hidden finisher requires several playthroughs | After one clear and the required story event, use the usual Circle hold during the preceding finisher. The standard roll changes from 1/5 to 1/2. | PSP QoL, Balanced-Plus |
| Loading a suspend save consumes it | After a valid resume CRC, go straight to the normal success state. Invalid data still fails validation. Keep a separate card backup and test a second load before relying on this. | PSP QoL, Balanced-Plus |
| The final boss has a long HP bar | Fortuna's base HP changes from 200,000 to 150,000 before normal difficulty adjustment. | PSP QoL, Balanced-Plus |
| Grade losses and expensive carryovers | PSP QoL uses the matching PSP prices and halves negative awards. Balanced-Plus keeps Balanced prices and victory scaling and adds half losses for non-victories. The loss factor is a tuning choice. | See [preset table](README.md) |
| Battle explanations appear only once | Open **Battle notes** in the desktop editor at any time. The reference below covers the essential mechanics. | External reference |

## Battle reference

- **SP:** Attacking when SP is low can hurt accuracy and evasion. Use short strings and guard to recover. Crossing the enemy line reduces SP and TP recovery on the original game. Balanced softens that penalty. The PNACH Zone - Off option removes the resource penalty.
- **Techniques:** The use counter belongs to each character's technique. Practice the move you want to customize. Check `tod2-save.exe details "regular.save" 1` for Kyle's use counts and enchant assignments. Changing a count alone does not trigger events or grant a technique.
- **Enchants:** The first slot modifies a move automatically. The second provides an action, such as an extension or mystic arte. Hold **Circle** during the relevant technique with enough SP and TP. Some actions require extra conditions, including specific story progress or party members. Ranks can affect costs and strength.
- **Spirit Blaster:** The gauge is separate from SP. For a controlled comparison use the editor's **991 gauge** preset. An ordinary defense adds 8. A state-5 defense adds 12 with Balanced, subject to the game's existing activation checks.

## Offline evidence

| Path | Test |
| --- | --- |
| `0x1545A8`, base growth `0x1BE3F8` + 512 per member | Exercise 159 title profiles for each of six characters starting with damaged growth. Check growth against the source table. A title can still temporarily reduce growth to zero. Switching away restores the appropriate rate. Previously missed level gains cannot be reconstructed. |
| `0x2D1B04`, `0x2D12C8`, `0x2C9D28` | 812 target HP cases, hit versus miss, missing move, enemy, cap and SP charge. |
| `0x2E4604`, `0x2C8D9C`, `0x2C5F70` | Compare a fresh swap with the delayed state for both effect lookup and revival. |
| `0x2EA160` | Verify sign, whole and fractional arguments at the retail Grade formatter and check the unmodified award and balance. Screen placement still needs a visual check. |
| `0x2CED34`, `0x2CED98` | Test weapon and party conditions, all 100 clear counts, either side of the story milestone, and ten possible roll inputs. |
| `0x2C4F6C`, `0x2CF5AC`, `0x2D3E50` | Resolve battle ID `0x86` to Loni's technique 22. Test 768 combinations of actor, owner, active effect, record and ordinary hit marker. The check preserves the rest of the hit resolver. |
| `0x11C290`, `0x1296FC` | Check the input and lock gates and a sequence of candidate lists. Verify the sound arguments, suppression of repeated IDs and the ordinary Select path to the game's random selector. The preview uses the first eligible candidate. Actual sound playback requires a playtest. |
| World `0x2D139C`, `0x2D17E4`–`0x2D1D5C` | All 256 throttle values, both height checks and radius pairs, plus a terrain rejection. World scene 2 is identical to its raw copy at `FILE.FPB` member `0x2324` before patching. |
| `0x11E23C` and `0x11E244` | Load and reload all 461 field scripts, checking every byte. Only `0x18DC` (serving), `0x1964` (sushi), `0x18D1` (blacksmith), `0x1903` (garden) and `0x1961` (Hope Town) change. Scripts are adjusted in memory during map setup. |
| `0x127CF4` | Run the finance minister event on both sides of each Gald threshold and check all six character records. Only the two awards on map `0x1938` use the loop character. See [PSP bug fixes](PSP_Bug_Fixes.md) for existing saves. |
| `0x2E857C`, `0x2DB19C` | Compare three retail Barbatos templates. Exercise the counter adjustment with and without Enemy and boss AI using 100 rolls × five rows × six difficulties × two TP conditions per version. Check the first two fights, higher difficulties and insufficient-TP fallback. |
| `0x13F9D8` | Run the game's CRC over a 261,512-byte `ToD2resm` payload. Compare original removal request, patched success and a corrupted copy in memory. Explicit deletion remains separate. |
| `0x2E8574` | Decode four retail enemy records. Change only Fortuna's copied template, including a control with the same original HP. |
| PSP `BOOT.BIN` table at `0x26D2F8` | Match 24 of 29 options by label, price and exclusion flag. Two labels use different encodings for HP and digits. Keep the original PS2 option order. |

## SCFOM script editing

Credit to **Sora3100** for [scfom_tool](https://github.com/Sora3100/scfom_tool), which supports SCFOM 1.02 (`SFM_`) on both PS2 and PSP. Its [documentation](https://github.com/Sora3100/scfom_tool/blob/master/README.md) is the reference for examining event scripts and checking edits against a byte-identical round trip. The upstream tool is distributed separately under GPL-3.0.

With [version 1.0.0](https://github.com/Sora3100/scfom_tool/releases/tag/1.0.0), all 89 standalone PS2 quiz scripts decompiled, recompiled and matched their original bytes. The investigation also used the tool's Destiny 2 character table to identify map text. The serving and sushi minigames use a separate field format, `SCED`. Their changes are in [tools/qol.h](tools/qol.h). No extracted game scripts, character tables or upstream binaries are included in the repository.

## What still needs a playtest

Use a duplicate card. Check that the cue can be heard without interrupting movement, that Select opens the skit, and that no sound repeats while the same candidate remains. Compare an ordinary Senkou Bappa with its Final Prayer extension. Try landing near a clear patch of ground, a town, an obstacle and open water. In the restaurants, check Harold's carry limit, final round, score and title award. At the blacksmith and garden, compare progress from the same unmodified save. Test Barbatos III at Normal and Hard.

## Scope

The patches preserve the PS2 save layout and its 512-entry equipment bag. Expanding that table to 999 would overlap other save fields. They leave story content and missable event conditions intact. The restaurant, side-event and counter values are tuning choices based on the review; the exact PSP values for those systems have not been verified. Skit alerts use sound only. PSP-exclusive shop options, extra battles, costumes, artwork and cinematics are outside this patch. No English-patched disc or live gameplay has been tested.

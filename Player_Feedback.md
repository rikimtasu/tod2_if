# Player feedback and PSP options for the PS2 release

The [Game Catalog article on Tales of Destiny 2](https://w.atwiki.jp/gcmatome/pages/750.html) describes difficulties with the PS2 game under 「その他の問題点」 and lists handheld changes under 「追加、変更点(PSP版)」. These are player reports. The implementation below uses the Japanese PS2 retail routines and the numeric PSP shop data. See the [preset downloads and checksums](README.md) and [save editor](Save_Editor.md).

## What to try

| Issue | Change | Presets |
| --- | --- | --- |
| A title can leave a stat with permanently altered growth | Switching titles rebuilds future growth from the character's original profile. Reapply the current title in the editor to repair an existing save. This also removes accumulated title-switch bonuses. | All |
| Healing practice is difficult to earn | Healing counts when target HP is at most 75% of maximum. At 1,000 max HP, 750 qualifies and 751 does not. | All |
| An arte can miss and earn no practice | Count a recorded party technique once on its missed-attack recovery path. Normal swings and enemy attacks earn no player credit. An action interrupted before recovery may still miss the check. | Balanced, Balanced-Plus |
| Equipment effects take seconds to activate | The 180-frame swap timer starts at 1, the game's active state. This includes the Rebirth Doll check. The separate single-use fix consumes the equipped doll without touching spares. | Balanced, Balanced-Plus |
| Total Grade is hidden during a playthrough | Hold **L1** on victory results. The renderer substitutes the full balance for the animated award and restores the award when released. The editor also shows total and spendable Grade. | Balanced, Balanced-Plus |
| Loni's strong finisher randomly becomes a joke attack | With a normal weapon the finisher stays reliable. The deck brush retains the 50% chance when Kyle and the prior-clear conditions are met. | Balanced, Balanced-Plus |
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
| `0x13F9D8` | Run the game's CRC over a 261,512-byte `ToD2resm` payload. Compare original removal request, patched success and a corrupted copy in memory. Explicit deletion remains separate. |
| `0x2E8574` | Decode four retail enemy records. Change only Fortuna's copied template, including a control with the same original HP. |
| PSP `BOOT.BIN` table at `0x26D2F8` | Match 24 of 29 options by label, price and exclusion flag. Two labels use different encodings for HP and digits. Keep the original PS2 option order. |

## Scope

The patches preserve the PS2 save layout and its 512-entry equipment bag. Expanding that table to 999 would overlap other save fields. They leave story content, missable events, airship handling, minigames, skit notifications, timed side events, Loni's Final Prayer accuracy and the third Barbatos counter logic unchanged. The PSP-exclusive shop options, extra battles, costumes, artwork and cinematics are outside this patch. No English-patched disc or live gameplay has been tested.

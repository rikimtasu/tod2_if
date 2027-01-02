# Tales of Destiny 2 (PS2) — Improvement Mod v1.0 Design Doc

## 1. Project Scope & Technical Baseline
- **Target Executable:** `SLPS_251.72` (Original JP PS2 release; broadest cheat/memory documentation and fan-translation compatibility).
- **Delivery strategy:** Use PCSX2 `.pnach` patches for prototyping and playtesting. Once the mod is complete, package the tested disc changes as a `.xdelta` patch with [jmacd/xdelta v3.3.0](https://github.com/jmacd/xdelta/releases/tag/v3.3.0). Keep the `.pnach` pack available for PCSX2.
- **Final release check:** Use `xdelta3` version `3.3.0` for both encoding and verification. Create the delta from the clean source ISO and a separate, tested modified image. Apply the delta to the clean source, compare the reconstructed image byte for byte with the tested image, and boot-test it. Publish the delta and source revision requirements only. Verify each supported translation or revision separately.
- **Translation Compatibility:** Keep changes to code and numeric tables. The disc loads type-3 compressed battle and world overlays. The builder re-encodes each changed stream within its original extent and updates the raw copy. Field scripts stay in place on disc. The restaurant and side-event options adjust selected `SCED` operands in memory, using the original Japanese layout. An English-patched image requires separate verification.
- **Current builds:** [Balanced, PSP QoL and Balanced-Plus](README.md) passed offline tests and full xdelta3 3.3.0 round trips. The disc builds are playtest candidates until boot and gameplay are checked. [Player feedback and PSP options](Player_Feedback.md) records the extra changes, test evidence and remaining limitations.

## 2. v1.0 Feature Roadmap

| Tier | Difficulty | Technique | Core Features |
| :--- | :--- | :--- | :--- |
| **Tier 1** | Easy | Data tables & constants | Cheaper Grade Shop, battle counter verification, SP/TP & Press Guard tweaks, reward multipliers |
| **Tier 2** | Easy–Medium | Single-function MIPS ASM | Zone Penalty nerf, physical scaling, battle mobility/backstep, SBM buildup, encounter toggle |
| **Tier 3** | Medium–Hard | Code caves & stateful hooks | Cancel/end-lag tuning, relaxed arte chaining, cutscene fast-forward, refine buff, bugfix toggles |
| **Tier 4** | Hard | HUD/GS rendering & archives | On-screen skit indicator (optional if not using EN patch), HUD-safe 16:9 |
| **v2.0+** | Very Hard | Engine/asset overhauls | Battle subtitles, Enchant UI redesign, PSP cameo battles |

### Tier 1 — Static Data & Constant Edits
Implemented below means a tested PCSX2 prototype. In-game balance and compatibility testing remain open. See the [build and playtest notes](README.md).

- [x] Lower Grade Shop costs for the 13 applicable PS2 entries (see Section 3.4)
- [x] Check the reported 10,000 battle cap. The original counter already reaches **7,654,321**. Keep the original limit.
- [x] Prototype SP action costs, recovery, critical and kill bonuses, and TP regeneration (Section 3.2). Confirm action labels and guard timing in game.
- [x] Scale victory Grade on the first playthrough (`1.5x` positive / `0.5x` negative). The separate non-victory deduction is unchanged.

### Tier 2 — Single-Function MIPS ASM Patches
- [x] Prototype selectable right-side SP/TP recovery penalties (`-19.92%` or `0%`) and recovery ceilings (`80` or `100`)
- [ ] Measure enemy guard frequency after normalizing the right-side AI condition. The change is implemented; its effect on guard rates is unconfirmed.
- [x] Apply party physical attack scaling, enemy P.DEF dampening and stagger increase (see Section 3.3)
- [x] *(Spirit of ToD:DC)* Boost the party movement factor (`+18.75%`) and trim backstep recovery (`4` frames)
- [x] *(Spirit of ToD:DC)* Shorten the remaining timer after successful state-5 defense
- [x] *(Spirit of ToD:DC)* Boost Spirit Blaster buildup from melee and state-5 defense
- [x] Add L1 + R1 + L3 encounter rate cycle (`1x` / `0.5x` / `0x`) on field and world map

### Tier 3 — Code Caves & Stateful Hooks
- [x] *(Spirit of ToD:DC)* Widen the state-10 player input window by four animation frames
- [x] *(Spirit of ToD:DC — Stretch)* Reduce seven melee enchant SP taxes
- [x] Accelerate glyph display and automatic message waits while holding R2, preserving message locks and script dispatch
- [x] Improve the fallback rank for inherited synthesis effects; verify recipe outcomes in game
- [x] Include title growth, the [finance minister's party awards](PSP_Bug_Fixes.md) and Rebirth Doll consumption fixes in all three presets. Quick spell cancel recovery is an optional PNACH group.
- [ ] *(Optional)* Quick Save / Save Anywhere in camp menu (with event-room lock protection to prevent softlocks)

### Tier 4 — Capstone / v1.5 Candidates
- [ ] On-screen skit indicator. Balanced and Balanced-Plus currently give an audible cue for new candidates.
- [ ] HUD-safe 16:9 widescreen (unstretched 2D sprites, portraits, and battle UI)

### Cut Line — Deferred to v2.0+
- Battle subtitles (audio-ID hooks + custom renderer + timing)
- PSP cameo battles & Battle Arena (zlib-to-LZSS asset/AI/script porting)
- Full Enchant / SBM tooltip UI rewrite

## 3. Numeric Balance Specification (Balanced v1.0 Preset)

### 3.1 Zone Penalty (Standing Behind / Right of Enemy)
| Parameter | Vanilla | Balanced v1.0 | "Arcade / Off" Toggle |
| :--- | :--- | :--- | :--- |
| **SP / TP regen penalty** | -50% (halved) | **-15% to -20%** (or 0% while comboing) | **0%** (NOP branch) |
| **Enemy guard rate bonus** | Steep spike on right side | **Removed** (use normal front-side guard rate) | **Removed** |

### 3.2 SP & TP Economy
- **SP Cap:** Keep at `100` (Guard: 51–100%, Parry: 11–50%, Guard Strike: 0–10%).
- **TP Cap:** Keep at `100`; increase passive TP regen / normal-attack TP gain by **+25% to +35%**.
- **Guard Strike Stagger:** Keep at `45` frames (0.75s) initially, or trim to **30 frames (0.5s)** if Hard/Unknown playtesting still feels overly punishing.

| Action / Event | Vanilla SP | Balanced v1.0 | Notes |
| :--- | :--- | :--- | :--- |
| **Backstep** | -5% | **-2%** | Encourages reactive spacing |
| **Press Guard (attempt)** | -6% in the PS2 action routine | **-2%** | Lower risk for Flash Guard–style timing |
| **Magic Guard** | -20% | **-12%** | Prevents instant SP crash vs. late-game spells |
| **Missed Attack** | -8% | **-4%** | Halves whiff penalty on fast strings |
| **Successful Guard** | +4% | **+6%** | Rewards clean defense |
| **Successful Press Guard** | +8% | **+12% to +15%** | Viable SP-refill & counter tool |
| **Critical Hit / Enemy Kill** | +5% / varies | **+8% / +3–5% bonus** | Rewards aggressive melee momentum |
| **Post-attack regen window** | 2x for 30f (0.5s) | **2x for 45f (0.75s)** | Smoother recovery between strings |

### 3.3 Physical vs. Magic Scaling
- **Physical Arte Damage Multiplier:** **+25% to +35%** (`1.30x` starting point) on non-spell attacks, ideally scaling gently with enemy level/defense so early bosses stay balanced.
- **Enemy P.DEF Dampener (Harder Modes):** Scale enemy P.DEF by **0.80x–0.85x** on Normal+ / Hard / Unknown to offset the `+20%` to `+100%` difficulty stat inflation.
- **Physical Hitstun / Guard-Break Boost:** Increase melee guard-break/stagger power by **+25% to +30%** (or cut enemy guard resistance vs. physical artes by ~20%).
- **Magic:** Leave spell damage and cast times unchanged in v1.0.

### 3.4 Grade Shop Costs & Base Grade Gain
- **Base Grade Gain:** **1.5x** positive Grade, **0.5x** negative Grade penalty on first playthroughs (targeting ~2,500–4,000 Grade by end of story).
- **PS2 scope:** Only 2x EXP is present among the three multiplier targets. 2x Gald and the Grade gain option are PSP additions. The [PS2 price list](https://www.pluto-dm.com/tod2/inf03.html) matches the 24 stock rows in the supplied disc. The builder uses their original order and prices in `tools/balance.h`.

| Grade Shop Option | PSP Reference | Balanced v1.0 Target |
| :--- | :--- | :--- |
| **Carry Over Artes (Specialties)** | 3,000 | **1,200** |
| **Carry Over Spells** | 3,000 | **1,200** |
| **Carry Over Enchants** | 2,000 | **800** |
| **Arte / Spell Usage Counts** | 500 | **200** |
| **Carry Over Slots / Special Items** | 500 each | **200 each** |
| **2x EXP / 2x Gald / 2x Grade** | 1,000 / 500 / 500 | **400 / 250 / 250** |
| **Max Items 20 / 30** | 500 / 1,000 | **200 / 400** |
| **Cooking Recipes / Skill** | 200 / 500 | **100 / 200** |
| **Chain Proc (Rensa Hatsudou)** | 200 | **100** |
| **Difficulties & Titles** | 100 | **50** |
| **Books / Map / Playtime** | 10 each | **10 each** |

### 3.5 "Spirit of ToD:DC" Combat Feel Tweaks
Brings ToD:DC's fast, aggressive, responsive combat rhythm into ToD2's TT-LMBS engine without rewriting the battle system:

| ToD:DC Feel | ToD2 Equivalent Tweak | Difficulty | Target Values |
| :--- | :--- | :--- | :--- |
| **Fast CC recovery** | Momentum-based SP refill | Easy | Covered in Section 3.2 (`-2%` backstep, `+12–15%` Press Guard, `+3–5%` kill bonus, `45f` 2x regen) |
| **Crisp movement / Flash Step** | Faster battle run & backstep | Easy–Med | `+15–20%` battle run speed; trim `3–5` recovery frames off backstep |
| **Flash Guard counters** | Buffed Press Guard | Easy–Med | `-2%` attempt cost, `+12–15%` SP reward, shorter blockstun on successful Press Guard |
| **Snappy combo flow** | Wider cancel windows / less end-lag | Medium | Shave `15–25%` off normal/base-arte recovery frames or widen cancel windows by `4–6` frames |
| **Reliable Blast Gauge** | Faster Spirit Breaker (SBM) buildup | Medium | `+20–30%` SBM gauge gain from melee hits and successful Press Guards |
| **Freeform CC chaining** | Relaxed melee arte chaining | Hard | Allow an extra link (e.g., `Base → Base → Arcane`) or lower SP tax on Enchant extensions |

## 4. Address & Research Log (`SLPS_251.72`)
See [PS2 revision comparison and Destiny DC findings](PS2_Comparison.md) for the later releases, the Big Chef title check, and the Spirit Blaster tests. The shipping prototype still targets the original Japan/Asia disc only.

Target CRC `A86BA5E4`. Addresses below are EE virtual addresses. The original ELF contains the `FILE.FPB` index at `0x1DC320` (file offset `0xDD320`). The Grade Shop overlay is member `0x1AA0` loaded at `0x29BB00`; battle is member `0x11`, scene 0, loaded at `0x2AEA80`. Its decompressed bytes match member `0x1F77`. The patch checks each overlay before writing because other scenes reuse these addresses.

| System | RAM / ELF Address | Original Instruction / Value | Patched Value | Status |
| :--- | :--- | :--- | :--- | :--- |
| Grade Shop price table | `0x29C428` + row × 12; price at +8 | 16-bit price, flags at +10 | 13 price halfwords | Selection, refund and checkout tested |
| Battle count | `0x1BA118`; increment `0x2B64D8`–`0x2B64F0` | Increments while count ≤ `0x74CBB0` | Unchanged | Tested through 10,000, 65,535, 99,999 and 7,654,321 |
| Victory Grade | `0x2E9050`–`0x2E90D0`; clears `0x1BA14D`; balance `0x1BADE0` | Signed hundredths, balance capped at 9,999,900 | First playthrough only; scale after clipping, round down | Both result paths tested |
| SP costs | `0x2D21B4`, `0x2D2078`, `0x2D243C`, `0x2D12BC` | −5, −6, −0.5/tick, −8 | −2, −2, −0.298828125/tick, −4 | Thresholds adjusted too; confirm actions in game |
| SP recovery | `0x2C5888`, `0x2C5898`, `0x2D1298` | +4/+8 by hit counter, 30 frames | +6/+12, 45 frames | Guard timing needs playtesting |
| Critical / kill SP | `0x2C5B38`–`0x2C5B54`, `0x2C6338`–`0x2C6384` | +5 SP and TP on critical; kill restores higher SP snapshot | +8 SP on critical, +4 base SP on kill | TP and Gald preservation tested |
| TP recovery | `0x2D0A40`–`0x2D0A58`, `0x2C6D28` | Passive 0.02 + burst 0.06; eligible hit +1 | 0.025 + 0.075; +1.25 | Tested offline |
| Zone SP/TP | `0x2C91E4`, `0x2C937C`, `0x2C9454`, `0x2C9578` | 0.5x, ceiling 50 | 0.80078125x / 80 or 1x / 100 | Gains, costs and ceilings tested |
| Zone AI | `0x2DADE4` | Target crosses zone boundary | Keep condition `0x80000` clear | Compare enemy guard rates and other AI responses in game |
| Teammate decisions | `0x2D5428`, `0x2D5434`, `0x2D8EF0`–`0x2D8F6C` | Extra timer tick at 100 SP; prioritize Resurrection for exactly two wounded; ignore KOs if healing fails | Extra tick at 80+ SP; prioritize Resurrection for two or more; fall back to Raise Dead | Tested healing thresholds, spell enable bits, TP and KOs |
| Enemy and boss decisions | `0x2DB19C`–`0x2DB298` | Weighted action and TP test before positioning | On even ordinary rolls, try an in-range alternative from the same rule before moving. Keep the original rule, target, RNG call and movement code. | 845,400 paired choices across 933 templates. Test difficulty and pacing in game. |
| Physical damage / stagger | `0x2C4CA4`, `0x2C6AD0` | ATK / max(2 × DEF, 50); move reaction byte | ATK ×21/16; enemy DEF ×13/16 on Normal+; reaction +25% | Physical branch, teams, difficulty, minimum divisor, spell exclusion tested |
| Battle movement / backstep | `0x2D0EA4`, `0x2D0F08`, `0x2D21F4` | Movement factor, 32 frames | ×19/16, 28 frames | Both directions tested |
| Press Guard | `0x2C5218` | State 5 on a successful defense | Party timer −4 when ≥5 | Compare state 5 and normal guards in game |
| SBM gauge | `0x2C51B0`, `0x2C5198`, `0x2C521C` | +1 ordinary, +5 critical, +10 state 5 | Every fourth party hit +2, critical +6, state 5 +12 | Six independent counters; ordinary defense still +8 |
| Spirit Blaster activation | `0x2C9690`; related state `0x2E4130` | Original has fewer checks | Investigate later-build flags 16/17 and byte `+0x198` | Tested offline; flag meanings pending |
| Big Chef title | `0x127C48` script handler; `0x1556A8` recipe counter | No party award loop in this handler | Study Mega Hits `0x12A9BC` | Check story vs. menu recipe unlocks |
| Cancel window | `0x2CFFC0` | Exact link frame | Link frame or four preceding frames | 1,152 cases, including the zero sentinel |
| Enchant extensions | `0x1F3CE4`–`0x1F3D10` | SP base from `0x151238` | Lower cost for 24–29 and 31 | 52 cost and rank cases |
| Encounter step counter | `0x11DAA4`, `0x11DB74` | Accumulate distance | Normal, half with carry, off | Field/world, bottle and suppression combinations tested |
| Dialogue | `0x11141C`, `0x1118C4`, `0x111A20` | Timed page counter, Cross reveal | R2 speeds display and automatic waits | Tested with locked and unlocked text |
| Refining | `0x1552F0` | Inherited fallback rank −1 | Keep rank | Ranks 1–8 tested |
| Title growth | `0x1545A8`–`0x154614` | Subtract previous modifier from clamped growth | Original profile + new title, clamp to 0–127 | 159 titles × 6 profiles, all 13 fields |
| Finance minister titles | `0x127CF4` → `0x1B6540` | `SCED 0x1938` awards titles `0x65` and `0x64` to Kyle six times | Use the loop ID at `0x1CF232` for each award | 48 event cases, both awards across 461 scripts |
| Rebirth Doll | `0x2E7E28`–`0x2E7E70` | Remove spare if present, unequip to bag | Clear equipped item and call `0x154658` | Six actors, full and empty bag, second KO branch |
| Quick spell cancel | `0x2D15D0` | 16 recovery frames | 8 recovery frames | Optional PNACH only |

Resident helpers use selected diagnostic strings near `0x20FCA0`, `0x210108`, `0x210788` and `0x213D68`. The retail logger at `0x14DB80` returns immediately. The skit cue redirects five sound-initialization diagnostic formats to an empty string before using their storage. The builder checks the original ELF CRC; PNACH verifies each installed helper before redirecting an overlay call. See [tools/qol.h](tools/qol.h) for exact locations and [player feedback](Player_Feedback.md) for the Final Prayer, airship, skit, restaurant, side-event and Barbatos checks.

# Tales of Destiny 2 (PS2) — Improvement Mod v1.0 Design Doc

## 1. Project Scope & Technical Baseline
- **Target Executable:** `SLPS_251.72` (Original JP PS2 release; broadest cheat/memory documentation and fan-translation compatibility).
- **Delivery strategy:** Use PCSX2 `.pnach` patches for prototyping and playtesting. Once the mod is complete, package the tested disc changes as a `.xdelta` patch with [jmacd/xdelta v3.3.0](https://github.com/jmacd/xdelta/releases/tag/v3.3.0). Keep the `.pnach` pack available for PCSX2.
- **Final release check:** Use `xdelta3` version `3.3.0` for both encoding and verification. Create the delta from the clean source ISO and a separate, tested modified image. Apply the delta to the clean source, compare the reconstructed image byte for byte with the tested image, and boot-test it. Publish the delta and source revision requirements only. Verify each supported translation or revision separately.
- **Translation Compatibility:** Keep v1.0 focused on **ELF/ASM and numeric data-table patches** (avoiding LZSS archive/script repacking) so the mod stacks cleanly on top of both Japanese and English-patched ISOs.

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
- [ ] Remove enemy guard-rate spike when attacking from behind (right side)
- [ ] Apply physical arte damage multiplier, enemy P.DEF dampener, and hitstun/guard-break boost (see Section 3.3)
- [ ] *(Spirit of ToD:DC)* Boost battle run speed (`+15–20%`) and trim backstep recovery (`3–5` frames)
- [ ] *(Spirit of ToD:DC)* Shorten blockstun after a successful Press Guard for Flash Guard–style counters
- [ ] *(Spirit of ToD:DC)* Boost Spirit Breaker Mode (SBM) buildup (`+20–30%`) from melee hits & Press Guards
- [ ] Add button-combo encounter rate toggle (`0x` / `0.5x` / `1x`) on field and world map

### Tier 3 — Code Caves & Stateful Hooks
- [ ] *(Spirit of ToD:DC)* Trim normal/base-arte end-lag (`15–25%`) or widen arte cancel windows (`4–6` frames)
- [ ] *(Spirit of ToD:DC — Stretch)* Relax melee arte chaining (e.g., `Base → Base → Arcane`) or reduce Enchant extension SP tax
- [ ] Cutscene/dialogue fast-forward (accelerate text and wait timers while holding a button to avoid skipping story flags)
- [ ] Buff Rune Bottle equipment refining odds/stat outcomes so crafted gear competes with late-game shops
- [ ] Backport original-release bug fixes (Title stat overflow, infinite Rebirth Doll) while keeping Spell Cancel as an optional toggle
- [ ] *(Optional)* Quick Save / Save Anywhere in camp menu (with event-room lock protection to prevent softlocks)

### Tier 4 — Capstone / v1.5 Candidates
- [ ] On-screen skit indicator (only if targeting clean JP ISOs; note that active EN patches already work on this)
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
| Zone SP/TP | `0x2C91E4`, `0x2C937C`, `0x2C9454`, `0x2C9578` | 0.5x, ceiling 50 | 0.80078125x / 80 or 1x / 100 | Gains, costs and ceilings tested; enemy guard AI pending |
| Physical Damage / Hitstun | `TBD` | — | — | Not started |
| Battle Run Speed / Backstep | `TBD` | — | — | Not started |
| Press Guard Blockstun | `TBD` | — | — | Not started |
| SBM Gauge Buildup | `0x2C95C8` gauge; `0x2C521C` state-5 bonus | +8 shared, +2 extra | Trial +8 shared, +4 extra | +20% in isolated tests on all four discs; confirm Press Guard in PCSX2 before adding to the patch |
| Spirit Blaster activation | `0x2C9690`; related state `0x2E4130` | Original has fewer checks | Investigate later-build flags 16/17 and byte `+0x198` | Tested offline; flag meanings pending |
| Big Chef title | `0x127C48` script handler; `0x1556A8` recipe counter | No party award loop in this handler | Study Mega Hits `0x12A9BC` | Check story vs. menu recipe unlocks |
| Arte End-Lag / Cancel Window | `TBD` | — | — | Not started |
| Arte Chaining State Machine | `TBD` | — | — | Not started |
| Encounter Step Counter | `TBD` | — | — | Not started |

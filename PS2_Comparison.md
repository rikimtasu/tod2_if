# Tales of Destiny 2 — PS2 revision comparison and Destiny DC findings

**Keep the original Japan/Asia disc as the v1.0 target.** Mega Hits is the best reference for backporting later fixes: it retains the original Japanese Grade Shop layout and has the same extra battle and recipe checks found in both regional builds. Destiny Director's Cut is most useful for choosing which actions should earn rewards.

## Recommended priorities

| Priority | Candidate | Evidence and next check |
| --- | --- | --- |
| 1 | Reward a successful Press Guard with 20% more Spirit Blaster gauge | The state-5 path has a separate bonus. In a test VM, raising that bonus from 2 to 4 changed the total from 10 to 12 on every ToD2 disc. The comparison defense stayed at 8 and the attacker stayed at −2. Confirm the state during player input and enemy defense in PCSX2. |
| 2 | Backport the Big Chef title check | Three later releases check for 30 registered basic recipes after a script operation and award title `0x47` to occupied party slots. Test learning recipe 30 through an event versus the menu. |
| 3 | Investigate the later Spirit Blaster safeguards | All three later releases suppress activation in three extra states. Identify those states in live battles, especially transitions and scripted encounters, before adopting them. |
| 4 | Try a small physical-arte hitstun increase | DC has an explicit effect for extending enemy hitstun from artes. Use a separate test option, with boss and spell controls, before combining this with the proposed damage and defense changes. |

The current `.pnach` is unchanged. All results below come from local discs, code inspection and selected MIPS paths executed with synthetic inputs. Gameplay, save compatibility and translation compatibility on these releases remain untested.

## Disc map

Addresses below are EE virtual addresses unless marked as file or scene offsets. Archive member numbers are hexadecimal and zero-based.

| Disc | Boot ELF | PCSX2 CRC | Shop member / base | Battle base / expanded bytes (hex) |
| --- | --- | --- | --- | --- |
| ToD2 Japan/Asia | `SLPS_251.72` | `A86BA5E4` | `1AA0` / `29BB00` | `2AEA80` / `5368C` |
| ToD2 Mega Hits | `SLPS_725.02` | `9350609D` | `1AA0` / `2AF400` | `2C2400` / `536CC` |
| ToD2 Asia | `SCAJ_200.28` | `E5AB2284` | `1AA1` / `298300` | `2AB180` / `5359C` |
| ToD2 Korea | `SCKA_200.08` | `D010FCF9` | `1AA3` / `299200` | `2AC100` / `536EC` |
| Destiny Director's Cut | `SLPS_258.42` | `8409FD51` | Separate `DAT.TBL` / `DAT.BIN` format | `3D4080` / `7A480` |

All four ToD2 discs use `FILE.FPB` member `0x11`, scene 0. The 24 stock shop prices and option flags match at relative offset `+0x928`, stride 12, price at `+8`. None has cheaper stock prices. The regional shops have different text lengths and pointers.

**Do not rename the existing patch for another CRC.** The comparison covers the original eight PNACH groups, with 65 distinct stock battle instruction sites. On each later disc, 62 matched word-for-word at their new locations. The other three load addresses for the Grade section. Some replacements also embed addresses: the kill bonus calls the SP routine, and Victory Grade builds a pointer into the save data. Both need revision-specific operands. A single offset cannot handle the shifts within the overlay. The additional groups and disc build target the original release only.

| First site in each group | Original | Mega Hits | Asia | Korea |
| --- | --- | --- | --- | --- |
| SP (backstep threshold) | `2D2198` | `2E5B48` | `2CE8D8` | `2CF848` |
| TP (passive base) | `2D0A54` | `2E4404` | `2CD194` | `2CE104` |
| Critical SP | `2C5B38` | `2D94B8` | `2C2248` | `2C31B8` |
| Kill SP | `2C6338` | `2D9CB8` | `2C2A48` | `2C39B8` |
| Zone (both choices) | `2C91E4` | `2DCB64` | `2C58F4` | `2C6864` |
| Victory Grade | `2E9050` | `2FCA10` | `2E57B8` | `2E6728` |

## ToD2 changes worth investigating

### Spirit Blaster: separate rewards from activation

On the original disc `0x2C95C8` modifies the actor's gauge at `+0x186`. A value above 1,000 can reach the activation routine at `0x2C9690`. At `0x2C51E0`, defender state `5` takes an extra `+2` path (`0x2C521C`) before the common `+8` (`0x2C5230`). The 6-SP action in the original that the prototype treats as Press Guard sets this state at `0x2D2098`. This is a stronger lead for a timed reward than the hit-counter check used for the existing SP refunds. SP and Spirit Blaster gauge are separate quantities.

The test starts both gauges at 500. It compares states 0 and 5 before and after an **in-memory trial** of `+4` at the bonus site. This leaves the shared reward alone. The original also calls the gauge helper on an enemy kill at `0x2C6828` with `s4 + 10`. Avoid adding a second independent kill-gauge award until the original contribution has been measured.

| Disc | Gauge helper | State-5 bonus | Activation | Related state transition |
| --- | --- | --- | --- | --- |
| Original | `2C95C8` | `2C521C` | `2C9690` | `2E4130` |
| Mega Hits | `2DCF48` | `2D8B9C` | `2DD010` | `2F7AE0` |
| Asia | `2C5CD8` | `2C192C` | `2C5DA0` | `2E0870` |
| Korea | `2C6C48` | `2C289C` | `2C6D10` | `2E17E0` |

With other vetoes clear, the original rejects flag bit 30 of battle state `+0x3190`. The later builds additionally reject bits 16 and 17 and a nonzero byte at `+0x198`. That byte also prevents a related write of `1` to `+0x1AA`. The tool exercises all 16 combinations on each disc, stopping at the first effect call or the return. This establishes the branch behavior; it does not identify the gameplay events that set those flags.

### Big Chef: an extra route to a party title

The original script handler at `0x127C48` returns the recipe operation's success flag. Mega Hits additionally calls the recipe counter at `0x12A9BC`, checks type `2` against `30`, walks six party slots and calls the title helper with ID `0x47` for each nonzero character ID. Asia and Korea have the same check at `0x127DA4` and `0x1281BC`. The original already has the counter at `0x1556A8`, and its cooking menu calls it. A backport should cover the missing script path and preserve the original return value and duplicate-title check.

The condition matches **Big Chef** (ビッグシェフ) in the [Kyle](https://www.pluto-dm.com/tod2/ttl01.html) and [Harold](https://www.pluto-dm.com/tod2/ttl06.html) title lists. Verify the displayed title in a clear test save. The disc presets leave acquisition alone. Their separate fix at `0x1545A8` rebuilds future growth from the original profile and clamps it to 0–127 during a title change.

### Lower-priority differences

- **Rebirth Doll:** the item `0x01B0` revive branch, quarter-HP restore and call to the equipment consumption helper have the same instruction pattern across these discs. On the original, `0x2E7E08` removes a spare if available and then requests unequipping to the bag. Balanced consumes the equipped item and requests a stat refresh. This local change still needs an in-game KO and save/reload test.
- **Memory allocation:** a battle allocation grew from 768 KiB to 1,280 KiB. Mega Hits also moves the 512 KiB buffer at `0x2FBB50` to allocation base plus `0xC0000`. Copying only the size change would miss the new layout. Revisit this if adding a HUD or large overlays.

## Destiny DC: what the effect descriptions say

The DC ELF contains a table of effect descriptions and labels with a 20-byte stride. The tool reads the font mapping from `DAT.BIN` member `0x0E` and checks the Japanese trigger phrases against the description pointers. The table establishes the design of the effects. It does not specify each numerical bonus or prove that every entry is obtainable.

| DC ELF file offset | Trigger and effect | ToD2 application |
| --- | --- | --- |
| `1851D0`, `1851E4` | Flash Guard: recover CC or HP | Favor immediate SP or gauge recovery on a successful defense. Leave HP alone initially. |
| `18525C`–`185298` | Charge: CC +1, brief evasion (`FLASH`), Blast gain, ally CC supply | `FLASH` belongs to charge. Keep automatic evasion out of the Press Guard change. |
| `185324`–`18534C` | Enemy defeat: gain HP, CC or Blast | The prototype already adds SP on kills. ToD2 also has a native gauge award. |
| `1853D8`, `185400` | Critical: extend stun or gain CC | The existing critical SP bonus covers the resource effect. Test extra stun separately. |
| `185428` | Heavy: extend enemy hitstun from artes | A good starting point for the physical-arte tuning goal. Keep spell timing unchanged. |

DC's battle overlay is `DAT.BIN` member `0x10`, subfile 0. Its message table references **Definite Strike**, **Strike Chain**, **Damage Break**, **Blast Caliber**, **Weak Point** and **Retry**. The labels alone do not establish portable battle logic. The different executable, actor code and archive layout make these design references for later work.

## Reproduce

Run `build.cmd compare "my discs"` with FTLC and a directory containing all five ISOs. The optional directory defaults to `PS2/`. After compilation, `tools\compare.exe` accepts the same directory argument. Filenames are arbitrary. The ordinary build only requires the original ToD2 ISO. The comparison reads the ISO9660 directory and ELF, checks the five expected PCSX2 CRCs, decompresses selected scenes in memory, then compares local instruction sequences while ignoring likely relocation fields. It reports exact stock words separately. No assets are extracted and no gameplay patch is generated by this command.

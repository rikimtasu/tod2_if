# ToD2 Japan/Asia — field debug menu

**Target: `SLPS_251.72`, Japan/Asia version 1.01, PCSX2 CRC `A86BA5E4`.** The retail disc contains `Change Map` and `Char Test`. The optional [Field Debug patch](developer/SLPS-25172_A86BA5E4-FieldDebug.pnach) adds an entry shortcut and redirects the character viewer to the six retail party files.

## Installation and first test

**Use a disposable save or a separate memory card.** The stock warp code uses fixed coordinates `(200, 300)`. Map changes can skip story flags, trigger events or strand the party. Leaving Char Test also requests a reload of the original map at those coordinates. Do not overwrite a normal save after either action.

1. Copy `SLPS-25172_A86BA5E4-FieldDebug.pnach` to PCSX2's configured cheats folder. Keep the suffix. The balance patch is optional.
2. Enable cheats and **ToD2 - Developer - Field Debug** in game properties. Boot from a full shutdown and load a test save. Start in a town or dungeon with free movement, away from doors, events and menus.
3. With both sticks centered, click **L3 + R3** on controller 1 with no other buttons held. Release both. The first test should be opening the menu, moving one entry, then pressing **Cross** to cancel. Check that normal movement resumes before trying a warp.
4. To remove the patch, disable the group and shut down the VM. Start fresh without loading a save state made with the patch active.

| Input | Function |
| --- | --- |
| L3 + R3 | Open the menu on a new press in the 2D field. Holding the combination does not repeatedly open it. |
| D-pad up/down | Choose `Change Map` or `Char Test`; inside the viewer, choose a parameter. |
| D-pad left/right | Change map index by one, with repeat and wraparound. |
| L1 or R1 + left/right | Change map index by ten. |
| Circle | Enter the selected map or open the viewer. |
| Cross | Cancel from the top menu, or exit the viewer and request a map reload. |
| Left/right on the viewer's Party row | Select one of slots 1–6. The initial slot 0 is empty; press right for the first character. |

The map display uses **indices 0–485**, corresponding to internal IDs 6–491. An index in range does not guarantee a safe spawn. The patch checks for a field actor, idle transition state and selected input-lock flags. These checks cannot guarantee that every story state is safe. It does not add a battle menu or world-map shortcut.

## Where the code lives

The ELF loader at EE `0x1014A8` selects scene 1 from `FILE.FPB` member `0x11` and loads it at `0x2AEA80`. The decoded field overlay is `0x3A850` bytes and matches raw member `0x18A0` byte for byte. These addresses are only meaningful while the field overlay is resident. Battle and other scenes reuse that memory.

| EE address | Role |
| --- | --- |
| `0x2DAD00` | Menu entry. Saves the current map and initializes a two-row cursor. |
| `0x2DFE08`, `0x2DFE0C` | Pointers to `Change Map %d (%s)` and `Char Test`. The map formatter is passed an empty string for the name. |
| `0x2DAEF8` | Reads the field pad state at `0x2E06D8`, wraps the cursor and map index, and reports confirmation. |
| `0x2E089C`, `0x2DEAD0` | Current zero-based selection and number of entries (`0x1E6`, or 486). |
| `0x2DAE40`, `0x2B3600`, `0x2B49E8` | Prepare the map request, store destination ID `index + 6` at `0x1BA148`, and request a transition. |
| `0x2DAFD0` | Character test loop. Its UI includes file, character, animation, pattern, speed and zoom fields. |

The original ELF and field overlay contain no aligned direct `J`/`JAL`, ordinary relative branch or literal pointer to the menu entry. Indirect dispatch remains possible. The often-cited [PlayStation debug FAQ](https://gamefaqs.gamespot.com/ps/526350-tales-of-destiny-ii/faqs/15453) concerns the PS1 release of Tales of Eternia.

The [developer edits](tools/field.h) redirect the end of the field frame at `0x2AF338` through space freed by simplifying the viewer's file selector. The hook reads the held mask at `0x2E06D4` and new presses at `0x2E06D8`. It calls the retail menu only for an exact `0x0600` chord that passes the state checks, then replays the original request comparison. Every modified word and the overlay identity are checked before writing. The entry jump is installed last.

## What the offline test establishes

Run `build.cmd field-debug` to regenerate and test the developer patch, or `build.cmd field-test` to check the existing file. Both use the [FTLC setup](README.md#rebuild-with-ftlc) and accept an optional ISO or folder followed by an optional output directory. [The test](tools/field_test.c) uses the actual PNACH commands and synthetic inputs. It skips rendering, live pad polling and file I/O inside the emulated game.

- The cursor switches between the two rows. Left/right wrap through 486 indices only on the map row. Cancel restores the original index.
- Confirming each index produces a transition request for an ID from 6 through 491 at fixed coordinates `(200, 300)`. These are requests, not 486 verified playable destinations. Fixed coordinates and missing event state could strand the player. `debug.spk` is the first name in the field name table; that string alone does not establish a working debug room.
- The original viewer uses `0x2D90E0` with flag `0x101` to open `kyle.slz` on a development host. The patch calls the retail loader at `0x1519B8` with a checked cache entry and separate stack space. The six disc members `0x1A88`–`0x1A8D` decompress to MCD data. Tests cover file selection, the cache pointer, a missing entry and the return path.
- The shortcut tests cover all 65,536 held masks, either stick pressed first, blocked field states and the return to the normal field loop. The patch also rejects the battle and world-map overlays, conflicts at any guarded halfword and duplicate application.

## In-game results

The project owner confirmed that map wrapping and the character viewer work in PCSX2. This covers the features tried in that session; individual warp destinations still need validation. `Char Test` selects a field model for display. It does not change the party roster, battle formation, equipment or learned artes.

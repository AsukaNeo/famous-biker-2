# Roadmap

## Later: cross-import between the three Z-Axis games (planned 2026-11-30)

The user wants all three of our Z-Axis recomps to offer the same thing Aggro Royale already does: the levels and soundtracks of the other two games, added alongside this game's own as an optional import.

| Game | Recomp | Imports from |
|---|---|---|
| Aggressive Inline | Aggro Royale (done: 18 levels, two soundtracks) | Dave Mirra 2, BMX XXX |
| Dave Mirra Freestyle BMX 2 | Famous Biker 2 | Aggressive Inline, BMX XXX |
| BMX XXX | BMX After Dark | Aggressive Inline, Dave Mirra 2 |

For Famous Biker 2 the converter runs the other way: down into Dave Mirra 2's older format (narrower MATI, inline collision leaves, short grind records). That is new work; AR's converter only goes up from it.

How Aggro Royale does it, to reuse (F:\recomp\Aggressive Inline\aggro-royale):

- **A setup exe converts the player's own copies.** `aggro_setup.exe` (src/setup/) requires the base game and takes the others as optional. It never ships game data, per the release policy: anything we publish needs the player's own discs.
- **Levels:** `tools/zaxis_port.py` converts a level's chunks to the host game's format, and `tools/build_level_menu.py` adds the levels to the level menu as a mod. `docs/porting-levels.md` covers chunk sizes, collision trees, grind records, surfaces and texture stages. Levels are added, never replacing the game's own.
- **Format notes from that work:** Dave Mirra 2 is the oldest format (MATI 156 bytes against AI's 160, inline collision leaf lists, 8/12-byte grind records). BMX XXX is AI's format inside ZLZO (LZO1X) wrappers, with a decoder written in-house so no GPL code goes in.
- **Music:** each game's own Xbox custom-soundtrack support, a real `ST.DB` under `E:\TDATA\FFFE0000\MUSIC`, one soundtrack per imported game. The title table holds 32 songs a soundtrack.
- **Level slots:** AI's added levels go through slot 9 with the scene and folder tables rewritten (`recomp_manual.c` `sub_00050050`). Each game needs its own version of that, found in its level-select code.

Not started. Do the base port first: saves, every level, a human playtest.

# HeartGold and SoulSilver Companion

A Nintendo 3DS homebrew app (devkitPro, libctru, citro2d) that works alongside Pokemon HeartGold and SoulSilver.

- Pokewalker course and item tracker with step and watt planning
- Reads your cartridge save: party, boxes, Pokedex, bag, story progress, records, mailbox
- Explorable map of Johto and Kanto with trainers, items, NPCs and signs
- Companion tools: today's daily and weekly events (with checkboxes), Bug-Catching Contest, Safari Zone, EV/IV checker,
  breeding helper, item and TM locations, berries, Apricorns, phone rematch calendar, move and ability reference
- Music, sound effect and cry explorer

## Build

Install devkitPro with the 3DS toolchain (and tex3ds, bannertool, makerom for a CIA), then:

    make          # HGSSCompanion.3dsx
    make cia      # installable CIA

## Game assets are not in this repository

The picture, sound and text data are extracted from the game and the public pret/pokeheartgold decomp, so they are not
published here. Before building you need to generate them:

- `gfx/*.png` (Pokemon sprites, town map, items, wallpapers, dungeon pictures) and `romfs/world/*.pww`: extracted from your own ROM.
- `romfs/music.bin`, `romfs/cries.bin`: built by the scripts in `musicpack/` from the ROM's sound archive.
- `romfs/guide.bin`: built by `tools/gg.py` (needs a clone of pret/pokeheartgold and `tools/mapnames` data from `maps.py`).
- `romfs/npc.bin` and the world tables in `source/`: built by `tools/gen_world_npc.py`.

You need to supply your own legally obtained ROM. Pokemon is a trademark of Nintendo, Creature Inc. and GAME FREAK inc.
This project is unofficial and not affiliated with them.

Author: HGSScompanion. See `CHANGELOG.txt` for the version history.

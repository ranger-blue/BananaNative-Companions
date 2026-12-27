# Banana Native Companions

Second-screen packages for Switch 2 games in Banana Native. Open **Options → Game → More → Companions → Import ZIP**, choose the game's `.dsmod.zip` and start the game. Use only native modules you trust. They run with the app's permissions.

## Native readers

These read the running game and its own files. Each one checks the main build ID, so it works with the listed version only.

| Package | Game version | Features |
| --- | --- | --- |
| [Super Mario Bros. Wonder](packages/040015100B514001/) | 1.2.1 | Course cards, saved clears, a map to every 10-flower coin, Wonder Seed targets and the badges you have. For the Switch 2 Edition and the original game |
| [Splatoon Raiders](packages/0400380020056000/) | v65536 | Raid guide with enemy tactics, a suggested next raid, workshop plans ranked by what you own and a material shelf |
| [Donkey Kong Bananza](packages/040074A01BF12000/) | v458752 | Terrain and tunnel map, directions to missing bananas and fossils, banana list and layer progress |
| [Pokémon Pokopia](packages/0400A3A01EE4C000/) | 3.0.0 | Resident map, bag and box search, recipes, habitats you can build now, plans and the daily list |
| [Mario Kart World](packages/0400C3F00006E000/) | 1.9.0 | Course map with live rivals, lap times, gaps, items and Knockout Tour cut lines |
| [Mario Kart 8 Deluxe](packages/0400152000022000/) | 4.0.1 | Course map with live rivals, lap times, gaps, items and cup points, plus your trophies, Time Trials and kart parts. For the original game |
| [Super Mario Odyssey](packages/0400000000010000/) | 1.4.1 | Every Moon on the kingdom maps, Moons and regional coins you have, and what Crazy Cap still sells. For the Switch 2 Edition and the original game |

## Portable panels

These work with any version of the game. Each has its own pages and look. They cannot read the game, so you tick things off yourself and the marks last until you close it. They never press buttons for you.

A **map** page enlarges the game's own minimap from the main screen. Drag or pinch it if it is off, for example because the game shows its map somewhere else. The app remembers the new view for that game, and **Reset** brings back the original one.

| Package | Pages |
| --- | --- |
| Super Mario Bros. Wonder | Every badge and where to find it |
| Mario Kart 8 Deluxe | 24 cups with their courses, track map, driving notes. For the Switch 2 title ID. The original game has the native reader |
| Mario Kart World | 14 Knockout Tour rallies with the place needed at each checkpoint, track map |
| Forgotten Land | 24 ability evolutions with blueprints, costs and the total still needed |
| New Horizons | Daily finds, opening hours and turnips, island map |
| Tears of the Kingdom | Ingredients by effect with their strength, cooking rules, minimap |
| Xenoblade Chronicles X | Probe links and payouts, Overdrive |
| Xenoblade Chronicles 3 | Combo routes, Chain Attacks |
| Hades II | Guardians of both routes, gods met this run and their curses |

## Editions

There is one ZIP for each game. It serves the Switch 2 version and, where there is one, the original Switch game. The app picks the matching part by title ID.

A Switch 2 Edition file can run either of them, and each keeps its own settings. Import the same ZIP once with the **Switch 2 Edition** switch on and once with it off if you play both.

This needs a Banana Native build that reads archives with several editions. Older builds, 0.4.1-preview included, have two limits:

- They accept these ZIPs for Switch 2 title IDs only. For the original game, whose ID starts with `01`, make a ZIP of its own with `--only` as shown under [Build](#build).
- With the **Switch 2 Edition** switch on, they check an imported ZIP against the original game. The Switch 2 package is refused.

Wonder, Mario Kart World and Odyssey also have a portable panel for game versions their native reader does not know. The build leaves it out. Make it with `make_companion.py` without `--ndk`. The same goes for other versions of the original Mario Kart 8 Deluxe.

The packages contain no game assets or saves.

## Screens

Every companion comes with ten layouts, from tall phone screens to 21:9, and the app opens the one nearest to your second screen. It switches without a restart when that screen turns or changes size, and keeps your page, marks and the current race or course.

The map pages follow the picture on the main screen, including **Stretch**, a smaller **Picture size** and screens that are not 16:9.

Both need a Banana Native build with layout support. Older builds show the layout for 31:27 screens such as the AYN Thor's, scaled to fit, and their minimap can't be adjusted.

## Screenshots

Captured on an AYN Thor. Select an image to open it in full size.

### Native readers

| Wonder · Course card | Wonder · Coin map | Wonder · Badges |
| --- | --- | --- |
| [![Course card with three outlined coins still to collect](docs/screenshots/wonder-detail.png)](docs/screenshots/wonder-detail.png) | [![Course map around the first missing coin](docs/screenshots/wonder-map.png)](docs/screenshots/wonder-map.png) | [![Badge collection with Parachute Cap in colour and the missing badges pale](docs/screenshots/wonder-badge-shelf.png)](docs/screenshots/wonder-badge-shelf.png) |

| Mario Kart World · Race | Mario Kart World · Standings | Mario Kart World · Knockout Tour |
| --- | --- | --- |
| [![Course map with live rivals and lap times](docs/screenshots/mario-kart-world.png)](docs/screenshots/mario-kart-world.png) | [![Standings with the gap to each rival](docs/screenshots/mario-kart-world-standings.png)](docs/screenshots/mario-kart-world-standings.png) | [![Rally progress with the place needed at the next checkpoint](docs/screenshots/mario-kart-world-rally.png)](docs/screenshots/mario-kart-world-rally.png) |

| Mario Kart 8 Deluxe · Race | Mario Kart 8 Deluxe · Standings | Mario Kart 8 Deluxe · Cups |
| --- | --- | --- |
| [![Course map with live rivals, items and lap times](docs/screenshots/mario-kart-8.png)](docs/screenshots/mario-kart-8.png) | [![Standings with gaps, coins, items and points](docs/screenshots/mario-kart-8-standings.png)](docs/screenshots/mario-kart-8-standings.png) | [![Trophies, stars and the staff ghosts to beat](docs/screenshots/mario-kart-8-cups.png)](docs/screenshots/mario-kart-8-cups.png) |

| Odyssey · Kingdoms | Odyssey · Map | Odyssey · Crazy Cap |
| --- | --- | --- |
| [![Moons and regional coins in every kingdom](docs/screenshots/odyssey-kingdoms.png)](docs/screenshots/odyssey-kingdoms.png) | [![Collected and missing Moons on the map of the Sand Kingdom](docs/screenshots/odyssey.png)](docs/screenshots/odyssey.png) | [![Regional items with their prices](docs/screenshots/odyssey-crazy-cap.png)](docs/screenshots/odyssey-crazy-cap.png) |

| Bananza · Map | Bananza · Layers |
| --- | --- |
| [![Layer map with directions to a missing banana](docs/screenshots/bananza.png)](docs/screenshots/bananza.png) | [![Bananas and fossils left in each layer](docs/screenshots/bananza-layers.png)](docs/screenshots/bananza-layers.png) |

| Pokopia · Map | Pokopia · Today |
| --- | --- |
| [![Residents around the player with distances](docs/screenshots/pokopia.png)](docs/screenshots/pokopia.png) | [![Daily list with timers](docs/screenshots/pokopia-today.png)](docs/screenshots/pokopia-today.png) |

| Splatoon Raiders · Raids | Splatoon Raiders · Workshop |
| --- | --- |
| [![Raid guide with enemy tactics and the last visited raid](docs/screenshots/splatoon-raiders.png)](docs/screenshots/splatoon-raiders.png) | [![Upgrades ranked by the materials you own](docs/screenshots/splatoon-raiders-workshop.png)](docs/screenshots/splatoon-raiders-workshop.png) |

### Portable panels

| Mario Kart 8 Deluxe map | Forgotten Land | Wonder badges |
| --- | --- | --- |
| [![The race minimap enlarged](docs/screenshots/mario-kart-8-map.png)](docs/screenshots/mario-kart-8-map.png) | [![Ability evolutions with blueprint and cost](docs/screenshots/forgotten-land.png)](docs/screenshots/forgotten-land.png) | [![Action badges and where to find them](docs/screenshots/wonder-badges.png)](docs/screenshots/wonder-badges.png) |

| Mario Kart World map | New Horizons | Hades II |
| --- | --- | --- |
| [![The race minimap enlarged](docs/screenshots/mario-kart-world-portable.png)](docs/screenshots/mario-kart-world-portable.png) | [![Daily finds with boxes to tick](docs/screenshots/new-horizons.png)](docs/screenshots/new-horizons.png) | [![Guardians of both routes](docs/screenshots/hades-ii.png)](docs/screenshots/hades-ii.png) |

| Tears of the Kingdom | Xenoblade Chronicles X | Xenoblade Chronicles 3 |
| --- | --- | --- |
| [![Ingredients that resist heat with their strength](docs/screenshots/tears-of-the-kingdom.png)](docs/screenshots/tears-of-the-kingdom.png) | [![Probe types, chain bonuses and payout times](docs/screenshots/xenoblade-x.png)](docs/screenshots/xenoblade-x.png) | [![Combo routes for drops and damage](docs/screenshots/xenoblade-3.png)](docs/screenshots/xenoblade-3.png) |

### Other screens

| 16:9 | 9:16 | 9:16 |
| --- | --- | --- |
| [![Race map beside the gaps on a wide screen](docs/screenshots/wide-mario-kart-world.png)](docs/screenshots/wide-mario-kart-world.png) | [![Layer map above the directions on a tall screen](docs/screenshots/tall-bananza.png)](docs/screenshots/tall-bananza.png) | [![Residents on a tall screen](docs/screenshots/tall-pokopia.png)](docs/screenshots/tall-pokopia.png) |

## Build

Keep this checkout next to a `BananaNative` checkout containing the Duo loader. The native builds use its ABI headers, texture addressing and Zstandard sources. Use Python 3 and the Android NDK, tested with r28c. Run from this directory.

```sh
python3 scripts/build_all.py --ndk "$ANDROID_NDK_HOME"
python3 -m unittest discover -s tests
```

The build produces 13 ZIPs, one for each game, and a SHA-256 catalog in a new `dist/` directory. Choose a fresh directory with `--out` for another build. Tests use the host C compiler and zlib. Generated archives are local release artifacts.

For a single native package or a portable panel, respectively, use

```sh
python3 scripts/make_companion.py 0400A3A01EE4C000 --ndk "$ANDROID_NDK_HOME" --out Pokopia.dsmod.zip
python3 scripts/make_companion.py 040015100B514001 --out Wonder.dsmod.zip
```

Either title ID of a game gives the same archive. Add `--only` to pack the given ID alone:

```sh
python3 scripts/make_companion.py 010015100B514000 --only --ndk "$ANDROID_NDK_HOME" --out "Wonder (Switch).dsmod.zip"
```

The Switch 2 package is at the root of an archive. The original version is a complete package in `editions/<title ID>/`.

## Tables from the games

Lists that turn a game's numbers into names and pictures are written by a script, not by hand:

```sh
python3 scripts/game_tables.py mario-kart-8 "Mario Kart 8 Deluxe.nx"
python3 scripts/game_tables.py wonder "adb:/storage/<card>/<folder>/Wonder.nx" --check
```

It takes the game as `.nx`, from a file or from a device connected with adb. Mario Kart 8 Deluxe needs `pip install unicorn`, because the script runs the game's own table builders. The result is `packages/0400152000022000/names.h` (drivers, courses, cups, kart parts, items) or `packages/040015100B514001/badge_ids.h`. `--check` only compares. The addresses in the script belong to the build each reader supports.

## Layout

Each `packages/<title ID>/panel.json` describes a package. For a portable panel it holds the theme and pages, plus the original version’s ID as `switch_title` and the names of rows that version lacks as `switch_2_only`, which `scripts/portable.py` lays out. The page kinds are `checklist`, `picker`, `cards` and `lens`. `scripts/layouts.py` arranges the parts of each page for every screen shape, and the tests check that nothing overlaps, leaves the screen or loses a button. A native reader adds `companion.py`, its C source and a synthetic test. Build scripts and tests live here. The Android importer, renderer, host and loader tests live in Banana Native. See the [Eden Duo module guide](https://github.com/igawa6/eden-duo-companions/blob/main/docs/MODULE_GUIDE.md) for the original interface.

Regional coin counts, course names and cooking strengths come from the games’ files, as do the Mario Kart 8 Deluxe and New Horizons map positions. Other facts on the portable pages come from [Super Mario Wiki](https://www.mariowiki.com/), [WiKirby](https://wikirby.com/), [Nookipedia](https://nookipedia.com/) and [Xeno Series Wiki](https://www.xenoserieswiki.org/).

The root `catalog.json` indexes source packages and native build IDs. Each generated `dist/catalog.json` identifies the individual archives for that build.

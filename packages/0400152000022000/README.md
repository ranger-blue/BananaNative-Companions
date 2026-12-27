# Mario Kart 8 Deluxe race board

The native reader is for the original game, version 4.0.1, main build `158c0c7399aabd7bf83795c2ef3484c7`. For the Switch 2 title ID and for other versions there is the portable panel with cups, track map and driving notes. The board only reads from the game.

| Race | Standings |
| --- | --- |
| [![Mario Kart Stadium with the drivers ahead and behind](../../docs/screenshots/mario-kart-8.png)](../../docs/screenshots/mario-kart-8.png) | [![All twelve drivers with gaps, coins, items and points](../../docs/screenshots/mario-kart-8-standings.png)](../../docs/screenshots/mario-kart-8-standings.png) |

| Cups | Garage |
| --- | --- |
| [![Trophies and stars of the 24 cups at 150cc](../../docs/screenshots/mario-kart-8-cups.png)](../../docs/screenshots/mario-kart-8-cups.png) | [![Kart bodies, with the missing ones as outlines](../../docs/screenshots/mario-kart-8-garage.png)](../../docs/screenshots/mario-kart-8-garage.png) |

## The board

- **Race** shows the game’s own minimap in large with all drivers on it, your place, lap, coins, both items and lap times. **Ahead** and **Behind** show the two drivers next to you, the time between you, their items and whether the gap grows or shrinks. A red bar warns you when a rival holds Lightning, or a Spiny Shell while you lead.
- **Standings** list every driver with the gap to you, lap, coins, items and points. In a Grand Prix the points add up over the cup once the board has seen it from the first race.
- **Cups** show your trophies and stars for each engine class. Tap a cup for its four courses with your best Time Trial and the staff ghost to beat.
- **Garage** shows the parts you own, the missing ones as outlines, and the coins until the next one.
- In races with other people the board leaves out the items of everyone but you.

## Accuracy

Lap times, places, coins and items are the game’s own values. Gaps are the time since the other driver passed the same point, measured on the device clock, so they drift when the game runs slowly.

The coin bar tells you when a part is due. The game hands it out after a race.

A result counts for the smaller engine classes as well, as in the game: gold at 150cc also shows at 100cc and 50cc.

## Reader notes

The game object is at main +0x1358c70. The race settings hold the class at +0x10, the mirror flag at +0x26, the course at +0x1a0 and the drivers from +0x3c in steps of 0x1c. Each racer’s row has the place at +0x40, the lap at +0x44, the finish time at +0x4c, coins at +0x50 and lap times from +0x58. The profile record has stars at +0x588, trophies at +0x688, coins at +0x1914 and parts at +0x1f88. A scene is only read while its class tables are the expected ones, and a frame in which two drivers share a place is dropped.

`names.h` is written by [`scripts/game_tables.py`](../../scripts/game_tables.py). It runs the game's builders for drivers (main +0x412b5c), parts (+0x40c5f4), courses (+0x417908) and cups (+0x3f96b0), takes the names from the US English messages, and the picture of each item number from the table at +0xf26ccc and the item box animation.

Pictures are read from the game files while it runs. The minimap is placed with the camera the game stores for each course.

Checked on an AYN Thor: Grand Prix races at 50cc, 200cc and Mirror, three races in a row with cup points, and the Cups and Garage pages against the game’s own screens. Time Trials were checked with synthetic data only. Races with other people were not tried.

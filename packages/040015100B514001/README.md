# Super Mario Bros. Wonder course notebook

The native companion supports version 1.2.1 of both games. One ZIP serves them:

| Game | Title ID | Main build |
| --- | --- | --- |
| Switch 2 Edition | `040015100B514001` | `ec47e6f8846d2a7b6892e2682845c725` |
| Original game | `010015100B514000` | `ff773e90972d544eb79406eaa65396d5` |

A Switch 2 Edition file holds both games, and the edition choice in the game's settings decides which one starts. Import the ZIP once for each edition you play. The Switch 2 Edition needs a Banana Native loader with `program0:/` support. A separate **portable** badge checklist works with any version, and you tick it yourself. The [main README](../../README.md#editions) tells how to build it.

| Course card | Coin map | Badges |
| --- | --- | --- |
| [![Bulrush Coming Through! with three 10-flower coins still to collect](../../docs/screenshots/wonder-detail.png)](../../docs/screenshots/wonder-detail.png) | [![Map of Bulrush Coming Through! around the first coin](../../docs/screenshots/wonder-map.png)](../../docs/screenshots/wonder-map.png) | [![Badge collection with Parachute Cap in colour and the missing badges pale](../../docs/screenshots/wonder-badge-shelf.png)](../../docs/screenshots/wonder-badge-shelf.png) |

## Touch controls

- The top arrows change worlds. **Prev** and **Next** browse the selected world. The notebook starts in Pipe-Rock Plateau at the first uncleared course, or the final course if all are clear.
- **Course list** shows five entries at a time. Tap a row to open its card. The numbers at right show how many 10-flower coins you have collected.
- An outlined 10-flower coin is still to collect. A filled one is in your save.
- Tap a coin or **Coin map** to see where it is. The map opens on the first missing coin and shows the ground, blocks, pipes and goal pole around it. Tap a number below the map to move to another coin. **Side area** means the coin is in a separate room or pipe area.
- Solid ground is dark and background platforms are pale. The map shows the course before a Wonder Effect changes it. Short teal bars mark moving or modelled platforms, whose real width is not in the placement data.
- **Missing coins** cycles through courses with uncollected 10-flower coins in the selected world. When none remain, the button switches to **Next uncleared** or **First course**.
- **Badges** shows your collection and opens on the next one you are missing. Badges you have are in colour, the others pale. Tap one to see what it does and where to get it. **Next missing** steps through the rest.

## Progress and coverage

The notebook reads the last committed `game_data.sav` about every two seconds, so a new clear, coin or badge appears once the game has saved. A badge you just got is selected for you. It never writes to the save or sends controller input. The selected card stays open while you play. It does not automatically follow course changes. Without a readable save, the notebook works as a guide. The Wonder Seed figure is the number available in the course.

The nine main adventure maps use the base program’s course tables, US English messages, thumbnails and map objects. World-local course keys index the saved exit and coin arrays. The order of the worlds' save fields was compared with the table in the game program (main +0x2b57c28). The directory identifiers are specific to this build. The first two completed courses and the next uncleared course were checked on a Pipe-Rock Plateau save. The start of Scram, Skedaddlers! was compared with its map on a device. All 306 coins in the 102 courses that have them were found and drawn from the game files. Later-world completion and individual partial coin masks still need verification on a more advanced save. Bellabel Park activities are outside this guide.

The badge page lists 24 badges in the original game and 25 in the Switch 2 Edition, which adds All Flower Power. That badge has a drawn icon because modules cannot read the add-on data that holds the real one. Dual badges and the badges of Bellabel Park are left out. `badge_ids.h` is written by [`scripts/game_tables.py`](../../scripts/game_tables.py) from the game's badge table. The switch from missing to collected was checked on a device in both games with saves from before and after Parachute Cap.

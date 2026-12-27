# Super Mario Odyssey Moon board

Use the native archive for 1.4.1. One reader serves the Switch 2 Edition, main build `dfc5bb2d13bddab19e37f703dc40dff8`, and the original game, main build `b424be150a8e7d78701cbe7a439d9ebf`. It reads the save file and the game’s own lists, and never writes.

| Kingdoms | Map |
| --- | --- |
| [![All kingdoms with their Moons and regional coins](../../docs/screenshots/odyssey-kingdoms.png)](../../docs/screenshots/odyssey-kingdoms.png) | [![The Sand Kingdom with its Moons on the map](../../docs/screenshots/odyssey.png)](../../docs/screenshots/odyssey.png) |

## The board

- **Kingdoms** list the Moons and regional coins you have in each kingdom. The header says how many Power Moons the Odyssey still needs. Tap a kingdom to open its map.
- **Map** shows every Moon of a kingdom where it is on the game’s own map. Collected ones wear the kingdom’s colour, white ones are to be found, grey ones belong to another chapter of the story. Tap one on the map or in the list for its number, state and map square.
- **Missing** hides what you have. **Names** reveals the names of Moons you have not found. Without it they stay hidden, except for those a hint has told you.
- **Crazy Cap** shows what each store sells for regional coins, what you own and how many coins you still have to find for the rest.
- **Moves** lists the jumps with their buttons.

## Accuracy

The board follows the save file, so it changes when the game saves. That is after a Moon, a purchase, a checkpoint and a change of kingdom. Regional coins you just picked up appear with the next save.

Moons from a Moon Rock join the total of a kingdom once you break the rock, as in the game’s list. The Mushroom Kingdom counts the 61 Moons of Archivist Toadette from the start. The game’s list shows 43 there. A Multi Moon is one Moon in the lists and three for the Odyssey.

## Reader notes

`Common.bin` names the file in play at +0x14 and the language at +0x18. `FileN.bin` starts with a CRC-32, version and size, followed by BYML. The board uses it only when the checksum fits, and reads it again when the file changes. The Moon lists, places and names come from `ShineInfo.szs`, `WorldList.szs` and the message files. The maps come from `Texture2dMap.szs`, the icons from the menu fonts.

A Moon Rock is open while the chapter of a kingdom equals its `MoonRockScenario`. Chapters do not count up: the Cascade Kingdom goes to 7 before it goes to 3. Moons with `IsMoonRock` wait for the rock even if an earlier chapter lists them.

Checked on an AYN Thor with the Switch 2 Edition and test saves: Moon and coin totals of all 17 kingdoms against the game’s list, in the Sand and Cap Kingdom also before and after the rock, and a Power Moon, an outfit and a Life-Up Heart bought while the board was open. The original game was not run. Its save format is assumed to be the same.

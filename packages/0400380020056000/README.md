# Splatoon Raiders raid report

For v65536, main build `663c2e087a083f05307f229dfc4042d5`. Open the native companion on a second display. It reads game progress and the mounted game files. All controls affect only the report.

[![Raid report with the raid's enemies, tactics and material drop](../../docs/screenshots/splatoon-raiders.png)](../../docs/screenshots/splatoon-raiders.png)

- **Raids** shows the raid's banner, level and clear status, the enemies you will meet and how to fight them. Tap an enemy for its tactics, the material it drops and how many you own. Tap it again when the text continues. The level turns orange when it is above yours. The report switches to a new destination when the game records one. The game can keep the last destination when back at camp.
- **Try next** suggests the hardest open raid at or below your level that you have not cleared, or the easiest one when all are above it. Tap it to go there, and again to return to your last raid.
- **Open raids** hides destinations the game has not opened yet. Tap it for **All raids**, which includes later chapters.
- **Workshop** ranks every ship upgrade, facility and gadget. The ones you can build come first, then those closest to complete, then those that need a higher ship level. Tap one for its costs. Tap a missing material to open a raid with an enemy that drops it. Availability and quantities can depend on difficulty. A source is a lead, not a guaranteed drop.
- **Collection** counts raids, scrolls, relics, compasses and gadgets, and shows every enemy material with the number you own. Tap a material to see how many the remaining blueprints need and where to find it.
- **No progress yet** means a complete progress snapshot is unavailable. The guide still works. Text uses the US English message files and simplifies inline formatting. The game tables include challenge and late-game entries. Some entries lack banners or enemy details.

## Reader notes

The panel uses the Duo read and image callbacks. It requests no write capability. The build ID and a table sentinel guard the record offsets. The reader bounds the size of each tree and rejects a changing root or node count. Plan costs, material names, enemy tips and pictures come from the mounted game. No game files are bundled.

[Alpine build 797](https://github.com/AlpineBuilds/alpine-releases/releases/tag/v2.0.797) was the design and data reference. Its published source documents the progress structures in `spl_companion.c`, the tables in `RaidersWords.java` and the menu file locations in `RaidersArt.java`. This package implements the reader and touch layout for the Duo ABI.

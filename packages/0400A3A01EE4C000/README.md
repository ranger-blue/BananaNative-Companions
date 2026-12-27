# Pokopia field journal

The ARM64 reader supports Pokémon Pokopia 3.0.0, main build `24b7f2793553d9d274609fdd0db4b90f`. It reads English labels from the mounted game. The second screen never sends game controls or edits the save.

[![Pokopia field journal showing Combee’s saved location and nearby residents](../../docs/screenshots/pokopia.png)](../../docs/screenshots/pokopia.png)

- **Map** draws a top-down terrain view from saved blocks. The pin follows the outdoor position while the corresponding stage is available. Inside a house the outdoor position stays fixed. Drag or pinch to explore, tap to drop a pin or select a nearby home, then use **Back to you** or **Recenter**. **Nearest friend** selects the closest resident on the map. A selected resident or pin shows its distance in blocks. Area selection appears for multiple saved stages.
- **Inventory** shows occupied slots in bag order, up to 120. **Live bag** indicates a runtime match. The journal requires two matching occupied slots before following live changes. **Last save** indicates a snapshot.
- **Habitats** lists discoveries and clues from the saved Habitat Dex. The filter button steps through **My Dex**, **All habitats**, **Undiscovered** and **Ready to build**. The last one shows habitats you have not found yet whose pieces are all in your bag or the area's boxes. Plants, water and trees that belong to the area are left for you to check. Tap a habitat to pin its plan. Each piece shows how many you own and whether you can craft it, and a tap counts it as placed. The planner covers all 277 distinct English names in 3.0.0. These lists can miss special layout conditions. Use the clue in those cases.
- **Residents** lists recorded friendships. Tap a row with an arrow to follow the resident or switch to **Find homes** to see saved addresses. The map distinguishes live residents, saved positions and saved homes. Points are friendship values. A home is a saved address, so its resident may be elsewhere.

- **Storage** shows the last saved contents of the selected area’s 54 box records. Numbers follow save order. Use the letters for a substring search, ‹ to erase and × to clear.
- **Recipes** cycles through learned recipes, **Can make now** (one batch of a learned recipe), and the full catalog. Tap a recipe, then change the batch count. Materials include bag stacks and the selected area’s saved boxes. Transfers since the last save can temporarily skew totals.
- **Today** on the map has three building timers and a daily checklist. The presets follow the game's building times of 15 minutes, 1 hour and the next morning. The checklist clears at 5:00, when the game day starts. All pins, timers and manual counts last for this session only.

## Reader notes

The resident pool uses a stride of 0x3fe0, with two species IDs at heap + 0x8181b72c and +0x10 within the record. Transform copies at +0x224 and +0x264 must agree. Tracking requires a match with the selected stage and handles up to 64 active actors. Unavailable actors use the stage snapshot. Table 551 contains crafting formulas. RDB and RDX locate G1T artwork by name. The package uses [bcdec](https://github.com/iOrange/bcdec) 0.985 under the Unlicense (included in the header) and English species names from [PokéAPI](https://github.com/PokeAPI/pokeapi/blob/master/data/v2/csv/pokemon_species_names.csv). It contains no game textures.

Resident pictures are named `icon_poke_<number>_<form>_<region>_00`. The number is the national one up to 649. Later species have the game's own numbers, and no readable table links them to the names, so `species.h` was filled in by looking at every picture. A few characters such as Peakychu are listed by the hash of their file name. All 402 named residents were checked against their picture. For the forms of Shellos, Gastrodon, Frillish, Jellicent, Toxtricity and Tatsugiri the table order is assumed to be the picture order. Pikachu, Snorlax and Tangrowth use the pictures of Peakychu, Mosslax and Professor Tangrowth, because the game has no others.

The reader uses the committed G00 slot under the test or game session's save root. It polls modification times roughly every five seconds. The common record version is `02000258` and the stage version is `0300025d`. A save from before 3.0.0 has a lower version. The journal then asks you to save in the game, because 3.0.0 writes the new version. Stage chunk data is streamed through zlib and reduced to a height and surface classification per column. Terrain colours are approximate. LINKDATA records 1097, 2440, 4798, 4807 and 4915 supply the item lookup and English strings. The [format notes](https://github.com/eduardosmulero-tech/pokopia-data-formats) and [PokoHex](https://github.com/berichan/PokoHex) describe earlier formats.

The tested 3.0.0 layout has 16-byte runtime inventory slots at heap + `7d8b86c8`. The current position at heap + `81a3a820` moved on leaving a house and roaming past a known home. The spawn at heap + `72b8fca4` stayed fixed. The reader checks the saved spawn and nearby position samples before displaying a live marker. A different allocation layout can leave the journal in snapshot mode.

Device checks cover one single-player area on an AYN Thor. Additional areas, multiplayer and new worlds without committed data need further testing. The planner does not detect placed pieces.

## Checklist references

Material counts are compiled from the [community tracker](https://github.com/Snickdx/pokopia-pal/blob/main/data/habitats.json), [Serebii](https://www.serebii.net/pokemonpokopia/habitats.shtml), [Basin guide](https://thegameswiki.com/pokopia/wiki/basin-pokedex-and-habitat-checklist), [Dazzling Decorations guide](https://www.nintendolife.com/guides/pokemon-pokopia-dazzling-decorations-pokedex-habitats-new-pokemon) and event previews for [Swirlix](https://www.pokemasters.net/games/pokemon-pokopia/pokedex/events/swirlix) and [Slurpuff](https://www.pokemasters.net/games/pokemon-pokopia/habitats/well-stocked-patisserie). Event previews remain unverified.

The journal uses a painted paper background, lilac card outlines and a yellow selection. The header portrait comes from the same runtime icon reader as the residents. The paper and controls are drawn by the companion.

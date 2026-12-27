# Donkey Kong Bananza terrain map

For v458752, main build `e25c90c1c136638885659fd55bf8a03b`. The module only reads the running game, mounted stage files and the committed slot-zero progress save. It sends no controls.

[![Terrain map with DK, nearby bananas and directions to the chosen one](../../docs/screenshots/bananza.png)](../../docs/screenshots/bananza.png)

- **Map** draws the layer's terrain from the game's own voxel data, with DK, his trail and the bananas around him. Pinch or drag to explore. **Center on DK** resumes following. Below ground the map cuts through the terrain at DK's height and shows the tunnels around him. Tap the status line to switch between the tunnel and surface view. **Up** and **Down** change floors on layers that have them.
- **Tracking** points to the nearest target with its distance, direction and height, and moves on to a closer one as you travel. Bananas that open after the story come last. **Next nearest** steps outward. Tap a marker to choose it, or open ground to pin that spot. Your choice stays until you collect it. Directions use the map axes, independent of the camera. Markers show whether a target lies above, below or at DK's height.
- **Show** cycles bananas, fossils, chips and chests, and everything. Bananas and fossils you have collected disappear after the game saves. **Got it** hides a chip or chest for this session.
- **Bananas** lists the layer's Banandium Gems, missing ones first. **Hints only** hides the names of undiscovered ones. Tap a row to track it on the map.
- **Layers** shows bananas and fossils found on every layer. Tap a layer to browse its map.

The map shows terrain as the game ships it. It cannot show what you have dug out. Collected state comes from the save and can lag behind play. Some challenges and alternate rooms may be missing.

[Alpine](https://github.com/AlpineBuilds/alpine-releases/releases/tag/v2.0.797) inspired the visibility options and progress display. The typed save directory and counter identifiers were checked against a local save. This package uses the Duo ABI and draws its own symbols, with the Kong emblem from the mounted map menu.

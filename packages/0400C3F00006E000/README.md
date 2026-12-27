# Mario Kart World race board

Use the native archive for 1.9.0, main build `f5d2aabbe31e639e38132f8d23aa5e3d`. The board opens on the second display when a Grand Prix race or a Knockout Tour rally begins. It only reads from the game.

| Grand Prix | Knockout Tour |
| --- | --- |
| [![Mario Bros. Circuit with the drivers ahead and behind](../../docs/screenshots/mario-kart-world.png)](../../docs/screenshots/mario-kart-world.png) | [![A rally from Desert Hills to Acorn Heights with the cut line](../../docs/screenshots/mario-kart-world-rally.png)](../../docs/screenshots/mario-kart-world-rally.png) |

## The board

- **Map.** Circuits, the roads between them and rallies each use the game’s own minimap. A rally switches to the next leg as you drive onto it. **Zoom** keeps the road around you in view, **Whole** returns to the full course.
- **Ahead and Behind** show the two drivers you are racing and the time between you. Mint means the gap is moving your way, coral means it is not.
- **Leader** changes to the cut line in a rally: the driver you have to pass to stay in, or the first one behind the line once you are safe. Tap any face on the map or any row in **Standings** to follow that driver instead. Tap the card to stop.
- **Standings** list all 24 drivers with their distance from you in seconds.
- Coins, held items and a warning for incoming items appear when the loader offers its `__ui2d_next` feed. Lap times cover circuits.

## Accuracy

Gaps are the time since the other driver passed the same point, measured on the device clock while the field is moving. They add up from driver to driver. Lap times are estimated the same way and leave out a partial opening lap. Both drift from game time when the game runs slowly.

The board needs a full field of 24. Time Trials, Battle and Free Roam show the title card. Three routes in the game files have no minimap. The board then shows the field around you without a road.

## Reader notes

The race settings hold the MurmurHash3 ID of the course name at +0x3c. The board follows it from race to race, so it finds the map at any point of a race and on the roads between circuits. Karts that finish together share a rank, and the board then gives each its own place. Road maps are placed in world coordinates, circuit maps relative to their scene. Each race component has cumulative progress at +0xc8 and a wrapped fraction at +0xd0. Progress is negative on the grid. The player list at settings +0xc8 points to entries with a costume ID at +0x58, which is matched to the driver names in the general parameter archive.

Checked on an AYN Thor in the first race of a Grand Prix, on the first part of the road to the second and in the first leg of a rally. The other roads, later legs and the finish were checked against the game files with simulated positions.

[Alpine’s Kart companion](https://github.com/AlpineBuilds/alpine-releases/releases/tag/v2.0.797) informed the HUD pane layout and texture lookup. The portable package lists the 14 rallies with the place you need at each checkpoint, and enlarges the course map from the main screen.

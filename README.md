# LoveKeys

A Love Studios keystroke visualizer for Geometry Dash, with rainy trails. By Hearts.

Mod ID `hearts.lovekeys` · Windows only

## Install

1. Install [Geode](https://geode-sdk.org).
2. Pick the file that matches your game version:

   | Geometry Dash | Geode |
   |---|---|
   | 2.2081 | 5.x |
   | 2.2091 | 6.x |

3. Put `hearts.lovekeys.geode` in `<Geometry Dash folder>/geode/mods/`.
4. Restart the game.

Open the menu with the pink **L** button on the main menu (bottom row) or the pause menu (right side).

By default the keys show **in levels and the editor**, not on the main menu. Change that under General.

## Features

- **General:** turn the visualizer on or off, choose where it shows, full-screen preview, reset.
- **Keys:** pick any key from the on-screen keyboard, add others by pressing them, left and right mouse buttons, presets (Z X Space, One Button, Arrows, WASD, Platformer, 2 Player, Mouse), custom labels, show/hide and remove.
- **Colours:** key, pressed, border, text, rain and backplate colours; swatches, HSV sliders and four themes.
- **Font:** letters in Poppins (default), ADOFAI (GodoMaum), Fredoka, Pixel, Bungee, Orbitron, Mono or GD Pusab; import your own `.ttf` / `.otf`; letter size, outline, outline colour and shadow.
- **Shape:** key size, spacing, rounded corners, border, opacity, backplate, gloss and glow.
- **Rainy:** trails that grow while a key is held and drift away on release; rise or fall; Solid, Fade or Neon; speed, length, width, opacity, animation speed, intensity and ripple.
- **Particles:** hearts, sparkles or dots; amount and size.
- **Counters:** CPS or click count on each key, plus Total CPS, Max CPS and Total clicks boxes. Counters start over on each attempt, each level, or only when you reset them.
- **Position:** row, two rows, keyboard or column, and the layout editor.

## Layout editor

Open it from General or Position. The canvas is your game screen with a stand-in level behind it, and it uses the same placement maths as the in-game overlay.

| To do this | Use this |
|---|---|
| Move a group, or one key | Drag. The **Groups / Single** button switches; Alt flips it for one click |
| Select several | Ctrl-click, or drag a box from empty space; Ctrl+A for all |
| Line things up | Snap (edges, screen centre, neighbours, equal spacing), Grid (snap to it), the Align and Space buttons |
| See the grid without snapping | **Show** in the Inspect panel |
| Drag without snapping | Hold Shift |
| Exact values | Type X, Y or a gap in the Inspect panel; arrows nudge by 1, Shift+arrows by 10 |
| Group and ungroup | Ctrl+G, Ctrl+Shift+G |
| Undo and redo | Ctrl+Z, Ctrl+Y |
| Zoom and pan | Scroll wheel or - / +; drag with the middle button, Space held, or the Pan tool; **Fit** and **1:1** |
| Save, or throw changes away | Save or Done; Cancel; Revert goes back to the last save |
| Layout presets | Layouts tab: built-ins, plus your own (save, load, rename, duplicate, delete) |

**Demo** taps your keys for you so you can judge trails, colours and counters. Positions are stored relative to the screen, so a layout follows a change of resolution or aspect ratio and is kept on screen.

Settings save automatically and survive restarts. A maximum of 24 keys can be shown.

## Known limitations

- Compiled for both versions, but **not yet tested inside the game**. The editor has been driven with simulated input against a stand-in for the game engine.
- Holding Space pans the editor, even if Space is one of your tracked keys.
- CPS counts presses in the last second.
- Windows only.
- Mouse buttons are not caught by "Add any other key"; use the LMB and RMB buttons.
- On non-US keyboard layouts, automatic labels follow the US key position. Set a custom label to change it.
- The visualizer is hidden while its own menu is open; use the live preview there.
- Only import fonts from sources you trust. The font reader rejects damaged files, but is not hardened against deliberately malicious ones.
- Fonts change the letters on the keys, not the menu. Arrow keys are drawn as shapes.
- Outline does not apply to GD Pusab, which has its own.
- It shows what you physically press. It does not read bot or replay inputs.

## Building

GitHub Actions builds both versions on every push (`.github/workflows/build.yml`). To build locally, install the Geode CLI and SDK, then run `geode build`. For 2.2081, set `geode` to `5.11.2` and `gd.win` to `2.2081` in `mod.json` first.

`tests/core_tests.cpp` covers settings repair and trail timing, `tests/layout_tests.cpp` covers placement, editing and counters, `tests/store_tests.cpp` covers saving (it needs the matjson sources, see the workflow), and `tests/font_tests.cpp` covers font loading and letter rendering:

```
g++ -std=c++23 tests/core_tests.cpp -o core_tests && ./core_tests
g++ -std=c++23 tests/layout_tests.cpp -o layout_tests && ./layout_tests
g++ -std=c++23 tests/font_tests.cpp src/core/FontRaster.cpp -o font_tests && ./font_tests
```

## Credits

- Poppins, Fredoka, Press Start 2P, Bungee, Orbitron and Share Tech Mono: SIL Open Font License (`resources/fonts/OFL-*.txt`). Fredoka is a fixed bold instance of the variable font.
- GodoMaum: © NHN Commerce (`resources/fonts/GodoMaum-LICENSE.txt`).
- stb_truetype by Sean Barrett, public domain / MIT (`src/third_party/stb_truetype.h`).

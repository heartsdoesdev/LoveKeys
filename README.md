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
- **Shape:** key size, spacing, rounded corners, border, opacity, backplate, gloss and glow.
- **Rainy:** trails that grow while a key is held and drift away on release; rise or fall; Solid, Fade or Neon; speed, length, width, opacity, animation speed, intensity and ripple.
- **Particles:** hearts, sparkles or dots; amount and size.
- **Position:** row, two rows, keyboard or column; drag the whole block or single keys, with centre snapping.

Settings save automatically and survive restarts. A maximum of 24 keys can be shown.

## Known limitations

- Compiled for both versions, but **not yet tested inside the game**.
- Windows only.
- Mouse buttons are not caught by "Add any other key"; use the LMB and RMB buttons.
- On non-US keyboard layouts, automatic labels follow the US key position. Set a custom label to change it.
- The visualizer is hidden while its own menu is open; use the live preview there.
- It shows what you physically press. It does not read bot or replay inputs.

## Building

GitHub Actions builds both versions on every push (`.github/workflows/build.yml`). To build locally, install the Geode CLI and SDK, then run `geode build`. For 2.2081, set `geode` to `5.11.2` and `gd.win` to `2.2081` in `mod.json` first.

`tests/core_tests.cpp` covers layout, settings repair and trail timing:

```
g++ -std=c++23 tests/core_tests.cpp -o core_tests && ./core_tests
```

Font: Poppins, under the SIL Open Font License (`resources/fonts/OFL.txt`).

# Hedgehog

A forest runner for the M5Stack **Cardputer-Adv** (240x135). Trot through autumn, winter,
spring and summer, gather food on your spines, and roll into a ball when trouble swoops in.

## Controls

| Action | Keys |
| --- | --- |
| Jump (hold for higher) | `Space`, up arrow (`;`), `W`, `Enter`, or the G0 button |
| Roll (hold) / dive in mid-air | down arrow (`.`), `S`, `Z` |
| Pause | `P` or `Esc` (`` ` ``) |

## Rules

- **Jump** over stumps, rocks, thistles and puddles. **Roll** under ivy and owls.
- Food sticks to your spines, up to five pieces. The more you carry, the more points you score.
- A bump knocks off everything you carry. A bump with bare spines ends the run.
- Bounce on toadstools, roll through leaf piles, and look for golden apples, which fill your spines.
- The best score is kept in flash.

## Build and flash

`sketch.yaml` pins the ESP32 core and library versions, so nothing else has to be installed:

```
arduino-cli compile --profile cardputer
arduino-cli upload  --profile cardputer -p COM8
```

Use your own port. If the upload does not start, hold G0 while plugging in USB, then retry.
If the screen stays dark after flashing, the chip is still in download mode: press the reset
button or power-cycle it. The serial port (115200) prints frame rate and state every 3 seconds.
`arduino-cli` also ships inside Arduino IDE 2, under `resources/app/lib/backend/resources`.

## Layout

- `Hedgehog.ino` - display, keyboard, saved score
- `src/game.*` - rules, scenery, screens
- `src/art.*` - characters, props, season palettes
- `src/gfx.*` - anti-aliased software renderer and font
- `tools/preview.cpp` - runs the same game on a PC: screenshots and automated play

```
c++ -std=c++17 -O2 src/*.cpp tools/preview.cpp -o build/preview
build/preview soak 0 10
build/preview shots build && python tools/sheet.py build build/sheet.png
```

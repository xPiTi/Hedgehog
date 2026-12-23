# Hedgehog

A forest runner with a story, for the M5Stack **Cardputer-Adv** (240x135). Name your hedgehog,
then bring four lost embers home through autumn, winter, spring and summer: 12 missions on a
progress map, plus an endless free run from the burrow.

## Controls

| Action | Keys |
| --- | --- |
| Jump (hold for higher) | `Space`, up arrow (`;`), `W`, `Enter`, or the G0 button |
| Roll (hold) / dive in mid-air | down arrow (`.`), `S`, `Z` |
| Pause | `P` or `Esc` (`` ` ``), then `M` for the map |
| Map | left / right arrows (`,` `/`), `Space` to go, `Esc` for the title |
| Volume | `-` and `=` (plus), `0` to mute or unmute; not while typing a name |
| Rename | `N` on the title screen |
| Erase everything | `R` on the title screen, then `Y`; any other key cancels |

## Rules

- **Jump** over stumps, rocks, thistles and puddles. **Roll** under ivy and owls.
- Food sticks to your spines, up to five pieces. The more you carry, the more points you score.
- A bump knocks off everything you carry. A bump with bare spines ends the run.
- Bounce on toadstools, roll through leaf piles, and look for golden apples, which fill your spines.
- Missions earn up to three stars: none, up to two, or more bumps.
- The Lantern Oak at the end of the map opens once every mission is done, and plays the ending.
- In a chase, bumps let the Gloom catch up instead; a clean stretch shakes it off. Getting caught is not pretty.
- The title shows the battery level. Warnings appear at 15% and 5%.
- Sound starts muted, and the speaker stays switched off until you turn it up.
- Name, stars, volume and best free-run score are kept in flash.

## Testing

Type `gloom` on the title screen or the map to open every mission and the ending. Type it again, or
restart, to go back. Your own progress stays as it was, though stars you win meanwhile are kept.

## Changing the story

Everything written or tuned lives in `src/story.cpp`: speakers, texts, chapter names, goals, speeds,
hazards and special rules. Text wraps by itself and `{name}` becomes the hedgehog's name. Run
`preview missions 12` (below) afterwards to check that every mission can still be finished.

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
- `src/story.*` - the story and mission list, as data
- `src/campaign.cpp` - story pages, naming, map, mission goals
- `src/game.*` - rules, scenery, screens
- `src/ending.cpp` - the closing scene at the Lantern Oak
- `src/art.*` - characters, props, season palettes
- `src/sound.*` - software synth: effects and a tune per season
- `src/gfx.*` - anti-aliased software renderer and font
- `tools/preview.cpp` - runs the same game on a PC: screenshots and automated play

```
c++ -std=c++17 -O2 src/*.cpp tools/preview.cpp -o build/preview
build/preview missions 12
build/preview fuzz 1
build/preview sound build
build/preview soak 0 10
build/preview shots build && python tools/sheet.py build build/sheet.png
```

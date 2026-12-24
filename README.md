# 🦔 Hedgehog

**A little forest runner with a story, for the M5Stack Cardputer-Adv.**

<p align="center">
  <img src="docs/images/gameplay.webp" width="480" alt="A hedgehog running and jumping through autumn, winter, spring and a dark summer night">
</p>

The Lantern Oak has gone dark, and its four embers have blown away on the wind. Name your hedgehog,
fill your spines with food and bring the embers home through autumn, winter, spring and summer.
And do not look back: something came out of the dark.

- 12 missions across four seasons, with a map, stars to earn and an ending
- An endless free run from the burrow, for chasing your best score
- A tune for each season and sound effects, all synthesized on the device
- Your progress is saved when you switch off

### [▶ Install it from your browser](https://xpiti.github.io/Hedgehog/)

## Screenshots

| | |
| --- | --- |
| ![Title screen](docs/images/title.png) | ![Granny Thistle tells the story](docs/images/story.png) |
| ![Running through the autumn wood](docs/images/autumn.png) | ![A winter night by lantern light](docs/images/winter.png) |
| ![Jumping for strawberries in spring](docs/images/spring.png) | ![Racing through summer](docs/images/summer.png) |
| ![The mission map](docs/images/map.png) | ![The Gloom gives chase](docs/images/gloom.png) |

## Install

You need a Cardputer-Adv, a USB-C **data** cable, and Chrome or Edge on a computer.

1. Switch the Cardputer on and plug it in.
2. Open the **[web installer](https://xpiti.github.io/Hedgehog/)** and press **Install**.
3. Pick the port called **USB JTAG/serial debug unit** and follow the steps.

This replaces the firmware that is on the device now. When updating Hedgehog, leave "Erase device"
unticked to keep your name, stars and best score.

<details>
<summary><b>It does not work</b></summary>

- **No port in the list:** try another cable, as many only charge.
- **It will not connect:** unplug it, hold `G0` while plugging it back in, let go and try again.
- **The screen stays dark afterwards:** the chip is still in download mode. Press the reset button,
  or switch the device off and on.
- **The browser is not supported:** use Chrome or Edge on a computer. In Brave, first turn on the
  Web Serial API in `brave://flags`.
- **There is no sound:** the game starts muted. Press `=` to turn it up.

</details>

<details>
<summary><b>Install from the command line</b></summary>

Download [hedgehog.bin](docs/firmware/hedgehog.bin) and write it with
[esptool](https://github.com/espressif/esptool), using your own port. This also erases saved progress.

```
esptool --chip esp32s3 --port COM8 write-flash 0x0 hedgehog.bin
```

</details>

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

## How to play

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

# For tinkerers

## Changing the story

Everything written or tuned lives in `src/story.cpp`: speakers, texts, chapter names, goals, speeds,
hazards and special rules. Text wraps by itself and `{name}` becomes the hedgehog's name. Run
`preview missions 12` (below) afterwards to check that every mission can still be finished.

## Build it yourself

`sketch.yaml` pins the ESP32 core and library versions, so all you need is `arduino-cli`. It also ships
inside Arduino IDE 2, under `resources/app/lib/backend/resources`.

```
arduino-cli compile --profile cardputer
arduino-cli upload  --profile cardputer -p COM8
```

Use your own port. The serial port (115200) prints frame rate and state every 3 seconds.

## Testing

Type `gloom` on the title screen or the map to open every mission and the ending. Type it again, or
restart, to go back. Your own progress stays as it was, though stars you win meanwhile are kept.

## Releasing

```
python tools/release.py 1.0.1
```

builds the firmware and puts it in `docs/`, which GitHub Pages serves as the web installer. Commit and
push `docs/` to publish it. If `arduino-cli` is not on your PATH, set `ARDUINO_CLI` to its location.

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
- `tools/release.py` - refreshes the firmware for the web installer
- `docs/` - the web installer and the pictures on this page

To build and run the PC preview:

```
mkdir -p build
c++ -std=c++17 -O2 src/*.cpp tools/preview.cpp -o build/preview
build/preview missions 12
build/preview fuzz 1
build/preview sound build
build/preview soak 0 10
build/preview shots build && python tools/sheet.py build build/sheet.png
```

## Credits

Made by [xPiTi](https://github.com/xPiTi) and [Claude](https://claude.com/claude-code). This is a
vibe-coded project: the code was written with AI help, then played and tested on a real Cardputer-Adv.

## License

[MIT](LICENSE)

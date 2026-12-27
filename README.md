# PokéRogue for the Miyoo Mini Plus

[PokéRogue](https://github.com/pagefaultgames/pokerogue), the browser-based Pokémon roguelite, running natively and offline on the Miyoo Mini Plus with Onion OS.

This is the real game (version 1.12.3.3), not a remake: its own code runs in a small JavaScript engine, and a new graphics and sound layer written in C replaces the browser.

![Title screen, starter select, a battle and Thunderbolt](docs/screenshots.png)

> [!NOTE]
> This is an unofficial fan port. No game assets are in this repository; the setup script downloads them. Please don't report problems with this port to the PokéRogue team.

## What works

- The full game loop: starter select, battles, trainers, shops, mystery events, the Pokédex and achievements
- Move animations, day and night, music and sound effects
- Saves, settings and Continue, all stored on the SD card
- Button prompts that show the Miyoo's own buttons
- Onion's Game Switcher, with a picture of where you left off. Opening the game from there goes straight back into your last run (tested under emulation, not yet on the device)

## Known gaps

- No on-screen keyboard, so Pokémon can't be renamed. If a text box opens, press B.
- Videos, such as the evolution background, are skipped.
- Terastallized Pokémon are drawn with an approximation of the original effect.
- Three move sounds are missing: Powder, Fusion Flare and Never-Ending Nightmare.
- English only.
- Tested on a Miyoo Mini Plus with Onion. Other models and systems are untested.

## Controls

| Button | Action |
|---|---|
| D-pad | Move |
| A / B | Confirm / cancel |
| X / Y | Terastallize / change nature |
| Start | Menu |
| Select | Stats, or filters in starter select |
| L1 / R1 | Change form / shiny |
| L2 / R2 | Change gender / ability |
| Menu + Start | Begin the run from starter select |
| Menu + R1 / L1 | Game speed up / down |
| Tap Menu | Open Onion's Game Switcher |
| Hold Menu for 1 second | Quit |

The game saves at the start of each wave. Leaving in the middle of a wave, with either Menu action, returns you to the start of that wave when you choose Continue.

## Build it

You need a Mac (the asset packer uses macOS's `afconvert` and `sips`), Docker, Node.js, and about 5 GB of free space. With Colima, keep this folder inside your home folder, or Docker won't see it.

```sh
./setup.sh   # downloads PokéRogue, its assets and the toolchain, at fixed versions
./build.sh   # builds port/out/App/PokeRogue
```

## Install

Copy `port/out/App/PokeRogue` to the `App` folder on your SD card, eject the card, then open **Apps > PokéRogue** on the Miyoo. The first screen takes a little while to load.

The first start also adds PokéRogue to Onion's Ports list and recent games, which is how it appears in the Game Switcher. If it is missing from Ports, refresh the list there.

To update, replace the files but keep the `save` folder. To back up your progress, copy that folder.

If something goes wrong, `App/PokeRogue/data/console.log` holds the log of the last run.

## How it works

- **Game code:** PokéRogue and the parts of Phaser it needs are bundled into one file and run by [QuickJS-ng](https://github.com/quickjs-ng/quickjs) as precompiled bytecode.
- **Graphics:** the Miyoo has no GPU. The game's display list is turned into draw commands, which a C renderer draws on the second CPU core. Shader effects such as shiny colours and day/night tint become palette changes.
- **Assets:** images, sounds and text are converted ahead of time into one file and read when needed.
- **Loading:** a few of the game's hot spots are replaced while bundling (`gamePatches` in `port/build/bundle.mjs`): text lookups, starter and Pokédex filters, text layout and saving. Under ARM emulation this cut the main loading pauses from 24 to 7 seconds.
- **Memory:** about 56 MB in use when measured under 32-bit ARM emulation. It stayed flat over a 63-wave automated run.

| Path | What's there |
|---|---|
| `port/host` | C code: renderer, audio, asset file, Miyoo screen and buttons |
| `port/js` | The browser and Phaser replacements |
| `port/build` | Bundler, asset packer, build and test scripts |
| `port/app` | Launcher files for Onion |

To try it without a device, run `sh port/build/t.sh "wait 2500;auto 5;quit"` after building. It plays to wave 5 by itself in Docker. Set `PKR_PROF=<file>` on the host program to profile it, and read the result with `port/build/prof.py`.

## Credits and licence

- [PokéRogue](https://github.com/pagefaultgames/pokerogue) by Pagefault Games and contributors
- [pokerogue-vita](https://github.com/krappaU/pokerogue-vita) by krappaU, whose QuickJS patches this port uses
- [PokeRogue-Offline](https://github.com/Admiral-Billy/pokerogue) by Admiral-Billy, the source of the offline assets
- [Phaser](https://github.com/phaserjs/phaser), QuickJS-ng, [minimp3](https://github.com/lieff/minimp3) and [stb_truetype](https://github.com/nothings/stb)
- [Miyoo Mini toolchain](https://github.com/shauninman/miyoomini-toolchain-buildroot) by shauninman

The port's code is licensed under [AGPL-3.0-only](LICENSE), like PokéRogue itself. Third-party code keeps its own licence. The game's art and audio, including what appears in the screenshots, belong to their respective owners.

Pokémon is a trademark of Nintendo, Creatures Inc. and GAME FREAK. This project is not affiliated with or endorsed by them.

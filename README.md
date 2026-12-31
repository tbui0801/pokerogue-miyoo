# PokéRogue on the Miyoo Mini Plus

The browser roguelite [PokéRogue](https://github.com/pagefaultgames/pokerogue), running natively and offline on a Miyoo Mini Plus with [Onion](https://github.com/OnionUI/Onion).

![Title screen, starter select, a battle and Thunderbolt](docs/screenshots.png)

It is the real game, version 1.12.3.3, with saves on your SD card. Unofficial. No game art or sound is in this repository; the setup script downloads it.

## Get it going

You need a Mac, [Docker](https://www.docker.com/products/docker-desktop/) running, [Node.js](https://nodejs.org) and about 5 GB of space.

1. Run `./setup.sh`, then `./build.sh`
2. Copy `port/out/App/PokeRogue` to the `App` folder on your SD card
3. Open **Apps > PokéRogue**

To update, copy the new files over and keep the `save` folder.

## Buttons

| Button | Does |
|---|---|
| D-pad, A, B | Move, confirm, cancel |
| Start | Menu |
| Select | Stats, or filters |
| Menu + Start | Begin the run |
| Tap Menu | Game Switcher |
| Hold Menu | Quit |

All the buttons, what's missing and how it works: [the details](docs/DETAILS.md).

## Credits and licence

- [PokéRogue](https://github.com/pagefaultgames/pokerogue) by Pagefault Games and contributors
- [pokerogue-vita](https://github.com/krappaU/pokerogue-vita) by krappaU, whose QuickJS patches this port uses
- [PokeRogue-Offline](https://github.com/Admiral-Billy/pokerogue) by Admiral-Billy, the source of the offline assets
- [Phaser](https://github.com/phaserjs/phaser), QuickJS-ng, [minimp3](https://github.com/lieff/minimp3) and [stb_truetype](https://github.com/nothings/stb)
- [Miyoo Mini toolchain](https://github.com/shauninman/miyoomini-toolchain-buildroot) by shauninman

The port's code is licensed under [AGPL-3.0-only](LICENSE), like PokéRogue itself. Third-party code keeps its own licence. The game's art and audio, including what appears in the screenshots, belong to their respective owners.

Pokémon is a trademark of Nintendo, Creatures Inc. and GAME FREAK. This project is not affiliated with or endorsed by them.

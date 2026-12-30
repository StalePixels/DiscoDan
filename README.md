# Disco Dan

Disco Dan, written by Daren White and John Line for Gem Software and published by Sinclair in 1986, on the ZX Spectrum Next. It is the same game with a new engine: the tunnel, the reactor and the menus have up to 256 colours, everybody is a hardware sprite, and the picture is new on every frame. It is made with [SPO/OGE](https://github.com/StalePixels/SPOOGE).

It plays your own copy of the original. Dan, Ron, the atoms, the pacmen, the letters, the texts, the tune and the tables of the rules come from that file, and the game does nothing without it.

<img src="docs/screenshots/title.png" width="320" height="256" alt="Dan points up at a mirror ball, on a dance floor of coloured tiles"> <img src="docs/screenshots/tunnel.png" width="320" height="256" alt="Dan runs down a tunnel of blue and magenta rings, toward a red laser"> <img src="docs/screenshots/reactor.png" width="320" height="256" alt="Dan shoots from a disc of the reactor, among atoms and the robot">

## Get the game

The game is on SPUN, the Next's package manager: [Disco Dan Enhancer](https://spun.nextbestnetwork.com/catalogue/tq4ikv). On a Next with SPUN:

```
.spun get tq4ikv
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/tq4ikv/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/disco_dan](https://www.stalepixels.com/dev/spooge/disco_dan/).

## What you need

- A ZX Spectrum Next, with 1 MB or 2 MB.
- The original, `Disco Dan (Sinclair).tzx`, 19556 bytes with CRC32 `46DCA22C`, in the folder of `DiscoDan.nex`. When it is not there and the Next has WiFi, the game downloads it at the first start.

## How to play

Nuclear reactors in space are about to blow up, and Dan can cool them.

First he runs down a tunnel. Jump over the lasers. Jump over the pacmen, or get out of their way. A hole takes energy.

Then he is on the reactor, with its 23 discs. A disc gets one colder each time he lands on it, and at 0 it is green. By itself it gets hotter. After 6 its number flashes, and then it blows up and heats the discs beside it. The level ends when each disc is green or gone.

- A landing gives as many points as the number on the disc.
- Jumps, shots and time take energy. So do the atoms, and a disc that is gone. A disc that turns green gives some back. With no energy left, Dan dies.
- The robot, Ron, comes from the third level on. He kills Dan, and a disc that he leaves gets hotter. A shot sends him away for some time.
- A shot at an atom moves it to another disc.
- The energy that is left at the end goes to the score. When all 23 discs are green, there is a life more.

| Keyboard | Cursor | Kempston | |
|---|---|---|---|
| Q | 5 | left | turn left, or run left |
| W | 8 | right | turn right, or run right |
| P | 7 | up | jump |
| CAPS SHIFT to V, B to SPACE | 0 | fire | shoot |

H holds the game, and any other key goes on. CAPS SHIFT and 0 together, or DELETE, end it. As on a Spectrum, two letters at the same time count as none.

In the menu, 1, 2 and 3 choose the control, 4 has the briefing, 5 the best scores, 6 a demo, 7 the sound, and 0 starts. After some time the demo starts by itself.

## Build it

You need git, GNU make, Python 3.9 or later, and Docker with the image `z88dk/z88dk:latest`.

```
git submodule update --init
make release
```

The result is `build/release/DiscoDan.nex`. The build does not need the original.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).

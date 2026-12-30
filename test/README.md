# Tests

`test/rules` plays the rules beside the original. It compiles `src/rules` on this computer, and runs the player's own copy of the original in a small 48K Spectrum, `test/spectrum`. `test/next` runs the NEX in an emulator. The original must be in `original/`.

| Variable | What it is |
|---|---|
| `DAN_ROM` | the ROM of a 48K Spectrum, 16384 bytes |
| `PINESY_HARNESS` | the folder of pinesy-harness, for `test/next` |
| `DAN_IMAGES` | a folder for SD card images, for `test/next` |

A C compiler with the name `cc`, and Python with Pillow, are needed too.

## The rules

```
python3 test/rules/rules.py demo:1 keys:103 kempston:106 cursor:107
```

A game has a control and a seed. The keys come at random from the seed, or from the demo's player, and both programs get them. At each pass of the original's loops the whole state is compared: discs, atoms, Ron, Dan, shots, holes, energy, score and the seed of the random numbers. The seed also gives the level. From 100 on, the game starts in the reactor. With `-t` it writes how long a pass takes in both.

## The program

```
python3 test/next/run.py test/next/steps/over.steps 90
```

A file of steps has the keys, and what to wait for, change, write or show. `test/next/drive.lua` has the list. The second number is how many seconds the machine runs at most. The output and the pictures go to `build/test/next`. `--debug` takes the debug build.

- `title`: all lines of the credits, and the menu.
- `tunnel`, `pacman`: the tunnel, a jump, a fall.
- `late`: the demo on a late level.
- `over`: discs that blow up, a turn, the pause, death, the end of a game, and a new name.
- `level`: the end of a level, and the next one.
- `demo`, `briefing`: the demo, the pages of the briefing and the best scores.
- `menu`: the sound, the cursor keys, the end of a game by a key, and the demo that starts by itself.
- `shots`: the pictures of the README.

The rules in the NEX come from another compiler than those of `test/rules`. `same.py` plays a demo from a seed in both, and compares score, lives, energy and the seed of the random numbers in each frame. With `DAN_60=1` the machine runs at 60 Hz.

```
python3 test/next/same.py 33 170
```

`run.py missing` starts the program with no original on the card. With WiFi it gets the file from the server.

## The original in other files

`python3 test/leaks.py` looks for data, texts and code of the original in the NEX and in every file that git would take.

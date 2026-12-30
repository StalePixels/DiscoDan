# DiscoDan

A NEX program for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/DiscoDan.nex`. `make release` builds `build/release/DiscoDan.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours. The tape has no loading screen: its BASIC
  program prints one, and we have a title of our own. `tools/config.py` checks it and writes `src/config.h`.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h` or `src/disk/regions.h`: `make`
writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `src/game.h` has the table of pages.

## How the game works

| Path | What it is | Where |
|---|---|---|
| `src/main.c` | start, then menu and games | main memory |
| `src/sys.c` | the interrupt, the frames, the time of the rules, texts | main memory |
| `src/sound.c` | the tune, tones and effects on three AY chips | main memory |
| `src/keys.c` | keys as the Spectrum's ROM gives them | main memory |
| `src/rules/state.c` | the state of a game | main memory |
| `src/rules/` | the rules: `tunnel.c`, `reactor.c`, `common.c` | bank 18 |
| `src/view/` | `draw.c`: scenes, texts, discs. `view.c`: sprites, panel, the tunnel | bank 16 |
| `src/front/front.c` | title, menu, briefing, best scores, game over | bank 17 |

`docs/map.md` describes the original.

- **Rules never draw.** They have no hardware in them, and `test/rules` plays them beside the original. Run it after each change there, with the scenes that reach the change.
- **The time is the original's.** Its speed came from how long its code took. The rules say that with `spend(n)`, n in units of 16 T-states, and `spend` shows a frame each time a frame of it has gone by. So the rules are one long program that never waits by itself. The `T_` values at the top of `reactor.c` and `tunnel.c` are the times of the original's drawing.
- **The order matters.** The random numbers come one after the other from a seed of a byte. A call of `rules_random` more, or in another place, changes the whole game.
- **A comment with "fault"** marks a mistake of the original that is here on purpose.
- **The original's code block is in MMU0 and MMU1** after the start, so `ORIG(address)` is a pointer to a byte of it. No ROM is mapped, and no file can be read: everything from the card is in RAM before `sys_start`. The game writes the best scores and the marks of the menu there.
- **MMU2 and MMU3 are windows.** Each function that uses one maps it first. The interrupt uses neither.
- **Texts are not in the source.** `print(address, length)` prints the original's bytes, with their codes for place and colour. With `print_basic` they come from the BASIC program and have the ROM's letters.
- **Banks call each other through main memory** with `CALL` and `CALL_U8`. `sp.py audit` finds a call that does not.

### The picture

Layer 2 is 320x256, and the original's screen starts at 32, 32 of it. `data/scenes.bin` has the five scenes with their palettes, the discs, and the sprites that the original does not have. It goes after the program in the NEX, and `scenes_load` reads it to RAM at the start. `draw_scene` unpacks a scene to `PAGE_CLEAN` and copies it to Layer 2, and a text takes its background from there.

Indexes 0 to 191 of the palette are the scene's. 192 to 255 are the same in each: letters in eight hues, six hues that take turns (`TURN_INK`: lamps, dance floor, top line), and metal. In the reactor, 128 to 191 are the discs, eight for each state.

An index of the tunnel is a place in depth on the floor, a wall or the ceiling. `rings_show` writes 192 colours in each frame, and that is all that moves there. `tools/art/scenes.py` and `view.c` both have the shape of the tunnel: change them together.

All patterns stay in the pattern RAM, in the order of `PATTERN_*` in `view.c`. The last two, `PATTERN_CUT`, change: they are for Ron and Dan when only a part of them is there.

What the rules move in jumps goes from place to place pixel by pixel in `view.c`: `near_` for the reactor, and `run` and `part` for the tunnel.

`tools/art/sprites.py` paints the cast over the original's shapes, and `tools/art/scenes.py` paints the rest from nothing, with the places of the discs from the original. After a change:

```
python3 tools/art/sprites.py && tools/masks.py palette cast art/cast/dan1.png && tools/masks.py make cast
python3 tools/art/scenes.py
```

With the name of a scene, `scenes.py` only writes it to `build/art/`, larger.

### The sound

`sound_frame` writes all of it, from the interrupt. The tune's notes are the original's, played at 50 or 60 Hz by its own time. Bass, echo and drums are ours, in `beat_step`. In the game, `on_tone` gets each tone of the original's beeper with its pitch, and `on_fx` the events with an effect of our own.

### What is not as in the original

- The tunnel has perspective, so things far away are nearer to its middle. When they reach Dan is the same.
- The lasers reach from wall to wall.
- Dan has a shadow in the tunnel.

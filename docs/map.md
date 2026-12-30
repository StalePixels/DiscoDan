# Map of the original

`Disco Dan (Sinclair).tzx`, 19556 bytes. `tools/map/map.json` has every item with its place, and `tools/map/check.py` decodes them. Addresses are those of the running game.

## The tape

Two standard files, with no protection.

| What | In the file | In memory |
|---|---|---|
| BASIC program `DISCO DAN` | `70:3354` | |
| code block `CODE` | `3455:16100` | 0xBB80, start at 0xBB80 |

Offset in the file = 3455 + (address - 0xBB80).

The BASIC program prints a title of coloured, flashing blocks, the names of the makers, and then loads the code to 48000. Its header says 32771, but the program gives the address. It pokes the address of the key routine (0xCE22) into the first CALL, so the game waits for a key. There is no loading screen in the usual form.

Its texts are offsets in the program: 246 (30 letters) the copyright line, 2882 (16), 2480 (20), 2521 (23) and 2565 (30) the credits, 3133 (14) the question for a key, 3011 a row of spaces.

## How it is built

The game is one loop of calls, with interrupts off after the first sound. Nothing waits for a clock: the speed is the time that the code takes, for the most part drawing with XOR, tones and delays. A delay of n (0xCA90) is n × 31 T-states. A tone (0xC4F9) is a copy of the ROM's beeper: `cycles + 1` cycles of 8 × pitch + 236 T-states.

A pass of the reactor's loop takes about 450000 T-states, and one of the tunnel's about 95000.

**Random numbers** (0xCB01): the seed is a byte s. A call for 0 to n - 1 gives (n × s) / 256, then s = 75 × (s + 1) mod 257 - 1. The first seed is the low byte of FRAMES.

**Keys**: the ROM's KEY_SCAN, K_TEST and K_DECODE (0xCE22). Two keys that are not a SHIFT give none. Fire on the keyboard is each key of the bottom row, read from the port.

## Things on the screen

| What | Where | Form |
|---|---|---|
| Dan on the reactor | 0xEC00, 62 bytes for each of 6 ways | 16 x 31 |
| Dan in pieces | 0xC413, 0xC451, 0xC48D | 16 x 31. The third starts in the last row of the second |
| Ron | 0xD059, 48 bytes each, 3 | 16 x 24 |
| atoms | 0xEA81, 20 bytes each, 3 | 16 x 10 |
| Dan in the tunnel | 0xD515 left, 0xD42D middle, 0xD4A1 right, 58 bytes for each of 2 steps | 16 x 25, with empty rows below |
| holes | 0xD8D0, 16 bytes each, 7 | 16 x 8, black |
| pacmen | 0xDC29 the nearest, to 0xDCE9 | 16 x 16 |
| disc | 0xEBA0 | 32 x 24 |
| numbers 0 to 6 | 0xED74, 14 bytes each | 16 x 7, leaning |
| letters | 0xF061 from the space on | 8 x 8 |
| small Dan | 0xF059 | 8 x 8, code 0x90 |

All are plain, from the top row down. Colours are attributes: a disc and what stands on it have the colour of its state.

## The top line and the energy

Row 0 has score and lives. The colours of its letters are at 0xC786, and each call of 0xC76C moves each colour one down, from 7 to 2 and then 7 again.

The energy is a bar of columns. On the reactor it is x 16 to 239 in row 2: 0xF0 is full, below 0x10 is none. In the tunnel it is in row 20 and starts at 225.

## The tunnel (0xD0E9)

At each start, holes + 1 up to 4, and the odds of a pacman - 10 down to 10 (from 50). The tunnel is 2600 passes long.

Each pass: DELETE ends the game, H holds it. Each 3rd pass: a hole is checked, a jump moves on, and with no jump the control is read once. Each 12th pass everything comes a step nearer.

- Dan is in column 2 to 28, and starts in 15. A key moves him one column.
- A jump is 8 times 3 pixels up and 8 times down, and costs 2 of energy. He cannot move in it.
- A hole starts in column 15, takes a way of -2 to 2 columns for each step, and has 7 steps. In step 7, when it is at most one column from Dan and he does not jump, it takes 8 of energy at each check. A new one can start in every second step.
- A laser starts with a chance of 1 in 15 for each step, and has 6. In the 6th Dan dies when he is less than 12 pixels up.
- A pacman starts with a chance of 1 in the odds. It has 7 steps, and goes up to 2 columns toward Dan in each, inside the limits at 0xDBE7. In the 7th Dan dies when it is at most one column away and he is less than 15 pixels up. Its colour is random: 0, 1, 2, 4, 6 or 7.
- After the 2600 passes, the rings flash from the middle on, one more in each step, and nothing new comes. At 10 the tunnel ends. The energy that is left goes to the score, a point each.
- Energy at its end, a laser or a pacman take a life. Then he starts again from the middle, with full energy, at the same place in the tunnel.

The rings have paper 5, 5, 3 in turn.

## The reactor (0xBC10)

23 discs in rows of 5, 4, 5, 4, 5. Their places and states are at 0xEDD6: state, clock, count, column, row. The neighbours are at 0xEB16, 6 for each disc, 0 for none, in the order up left, up right, right, down right, down left, left. Dan's ways are 1 to 6 in the same order.

At the start: atoms + 1, up to 5, on disc 1 and up. Each disc gets a state of 2 to 4 and a clock of 1 to 15. Dan starts on disc 23.

**A pass** (0xBC65): Ron's arrival, keys, each 10th pass 1 of energy, a turn, then shots, atoms, lights and jumps in a fixed order, with 4 steps of a jump, 10 of a shot and 5 of the atoms. Then discs that blow up, and the clocks of all discs.

**Clocks**: a disc with a clock counts it down, then its count, one for each pass. When both are 0, a disc that is not green gets hotter by 1, and gets a count of 1 to `disc_time` and a clock of 0 to 254. `disc_time` is 60 and goes down by 10 for each level while it is 15 or more.

**States**: 0 green, 1 cyan, 2 blue, 3 magenta, 4 yellow, 5 white, 6 red. At 7 it starts to blow up: its number goes on and off 15 times, each 2 passes. Then it is gone, and each neighbour gets hotter by 1.

**A jump** has 12 steps, at 0xEFC9, 24 bytes for each way. x and y are added as one number of 16 bits. A landing costs 1 of energy. The score goes up by the state, and the state goes down by 1. When it gets to 0, there are 5 of energy. On a disc that is gone, he loses 32 of energy.

**A shot** goes to the disc in front, 5 to 8 steps, and costs 1 of energy. The table is at 0xEAEC: start, steps, step, and the second dot. It sends Ron away. An atom on that disc goes on in the same direction, or in the next that is free. An atom that comes toward Dan on that line turns round.

**Atoms** wait 10 to 29 of their turns and then go to a random neighbour in 8 steps. They take turns, and the turns of those that are not there are a delay. One on Dan's disc takes 2 of energy each turn.

**Ron** comes when there are 3 atoms or more, with a chance of 2 in `robot_odds` for each pass, to a disc with no atom and no Dan. `robot_odds` is 250 and goes down by 10 for each level. He stays for 15 to 44 beats, sinks, and the disc gets hotter by 1. Then he comes up on another. Landing on his disc kills Dan.

**A life is lost** with no energy or on Ron's disc. The next one starts on the last disc in the list that is hot but not blowing up.

**The end**: when 23 discs are green or gone. The energy goes to the score. With no green disc the game is over, and with 23 there is a life more.

## Faults that a player can see

- When a disc blows up under Dan, those beside it do not get hotter.
- A landing while the number is dark gives 6 points, but the disc stays red with a 6.
- When the only hot disc is Ron's, Dan starts again on Ron's place, but the game takes him for somewhere else.
- A shot from the end of a level goes on in the next one.
- Below 16 columns the bar shows nothing, and one bit of energy is still there.

## The demo

0xC350 on the reactor: it goes to the hottest neighbour, waits when Ron is beside him, and shoots at what is in front. 0xD825 in the tunnel: away from holes, a jump at step 5 of a laser or a pacman, and a random step at times. Any key ends it.

## Sound

The only tune is in the menu, at 0xF8F7: two counts, L and H, and a length. Each count is a voice that changes the speaker after so many turns of a loop of 119 T-states, so its pitch is 3500000 / (238 × count) Hz. Two equal counts are one voice, two zeros are a rest, and a length of 0 is the end. After 500 notes the menu starts the demo.

All else are tones and delays, with their numbers in the code: 20 cycles at twice the energy for a bit of it, 3 at 120 and up for a jump, 2 at 100 and up for a shot, 10 at 100 and up for the beam, 4 for Ron.

## The other screens

The menu is at 0xC533, the briefing at 0xF63F, the best scores at 0xF2A1. A text has the codes of PRINT: 0x10 ink, 0x12 flash, 0x14 inverse, 0x16 row and column. The menu marks the control with the flash codes at 0xC6AC, 0xC6C5 and 0xC6E0. The best scores are 5 records of 18 bytes at 0xF508, and are not saved.

# Solder Bugs

> Made with AI: the code was written with Claude.

A small shooter for ten retro computers from one C source. Bugs fall onto your workbench; the
soldering iron shoots hot solder at them. A bug that gets through costs a life, you have three.
Every 8 bugs it gets faster, up to level 8.

**Joystick**, or **Left / Right** (or **A / D**) and **Space**. Fire or Space starts, Esc ends
(C64: RUN/STOP, ZX Spectrum: CAPS SHIFT + 1).

![The game on nine of the machines](docs/machines.png)

(The TI-99/4A came later and is not in the picture.)

## Build and run

Needs the newest development kit of the machine next to this folder (or in `devkits/`). The
[Retro Workbench](https://github.com/joergr72idb/retro-workbench) (VS Code) fetches the kits for you;
[retro-getting-started](https://github.com/joergr72idb/retro-getting-started) shows the way from an empty computer.

    cd platforms/c64 && make run        # also: make, make shot, make disk

Machines: `atari-xl`, `c64`, `apple2`, `cpc`, `zx-spectrum`, `atari-st`, `ql`, `pc`, `amiga`, `ti99-4a`.
With the Retro Workbench: open this folder. Its project file `retroworkbench.json` has all ten machines, with the
keys that start a game for the screenshots; then **Verify all target machines**.

A good start for your own game: change the pictures, the tunes and the bugs' behaviour in `core/main.c`, the
same change shows up on every machine. For an empty project use a kit's `make new`.

The game is `core/main.c`; `platforms/<machine>/platform.c` is the machine's layer, the same as in its kit
(`make new`; only the Atari XL's `platform.h` differs: `RP_FAST_KEYS`). The calls that make it a game:

- `rp_colour`: the colour of the text that follows, on black.
- `rp_shape`: a character looks like this 8 x 8 picture from now on. The pictures are in `core/main.c`.
- `rp_tone`: a note (or noise) sounds until the next call. The sounds are short lists of notes and lengths in
  `core/main.c`; the game goes on while they play.

Each machine shows what it can:

- C64, ZX Spectrum, Atari ST, Amiga: pictures in all six colours (ST with a monochrome monitor: black on white).
- CPC (mode 1) and QL (mode 4): pictures in white, a warm and a green colour.
- Atari XL: pictures in four colours with double-width pixels (ANTIC mode 4); text is white.
- PC with CGA: six colours; signs of the PC's own character set instead of the pictures.
- Apple II: plain characters, red and magenta are inverse.

And each one sounds as it can:

- C64, Atari XL, CPC, Atari ST, Amiga: one voice of the sound chip, tones and noise. On the ST the
  system's key click is off during the game, it uses the same voice.
- QL: its second processor makes the tones; up to about 4 % too high in the emulator.
- PC: the loudspeaker; the noise is a quick row of wild tones.
- ZX Spectrum, Apple II: the program itself moves the loudspeaker, in a short burst in every frame. That
  sounds rougher, and some notes are a little off.

`make run` has the sound on (Atari ST and QL: their kits have it off otherwise).

## Online high scores

![The list on a C64](docs/scores.png)

All ten machines can share one high score list, kept by a small server on a PC in your network (Python 3, nothing
to install):

    server/scores.py                                    # port 6560, the list is kept in server/scores.json
    cd platforms/c64 && make run SCORES=192.168.1.20    # the PC's address (another port: address:port)

Or write the address into a file `scores.local` in this folder: then every `make` and the Retro Workbench use it.
Without an address the game is built without any network. After a game with points it asks for three letters (typed,
or with the stick: up and down turn a letter, fire takes it), sends the score and shows the ten best. If the server
does not answer, the game goes on without it. The server also shows the list as a web page: `http://192.168.1.20:6560/`.
A firewall on the PC has to let port 6560 in.

It is made for your own network: there is no password, and anybody who reaches the port can send any score.

`core/scores.c` is one plain HTTP request with fujinet-lib's network calls. What carries it:

- Atari XL, C64, Apple II, PC, Amiga: a FujiNet, with the library from the machine's kit.
- CPC: the M4 board, with [fujinet-network-cpc](https://github.com/joergr72idb/fujinet-network-cpc) from the kit.
- ZX Spectrum: a Spectranet, with
  [fujinet-network-zx-spectrum](https://github.com/joergr72idb/fujinet-network-zx-spectrum) next to this folder.
- Atari ST: STinG (`make run` starts the kit's); in Hatari the PC's own server is `SCORES=10.0.2.2`.
- QL: [fujinet-ql](https://github.com/joergr72idb/fujinet-ql) next to this folder; so far for the emulator only. `make disk`
  puts its driver on the disk too, and the disk's `BOOT` starts driver and game.

- TI-99/4A: a TIPI, with [fujinet-network-ti99-4a](https://github.com/joergr72idb/fujinet-network-ti99-4a) from the kit;
  so far in the emulator only (`tools/setup-tipi.sh` in the kit first).

## No tap is lost

A step of the game takes 1/10 s, a quick tap on the fire button less. So the game looks at the stick, the button
and the keys in every frame while it waits for the next step, and remembers a new press. On the Atari XL a
deferred vertical blank interrupt also does that while the program is drawing, and a held key repeats
after 5 frames instead of 40, so the iron moves smoothly.

40 ms taps in the emulators, before and after: Atari XL 3 and now 12 of 12 shots, 3 and now 10 of 10 moves;
C64 5 and now 12 shots, 4 and now 10 moves.

## Tested

On a real C64 (2026-12-28): works well. On a real SECAM Atari (2026-12-28, loaded with a FujiNet): steady picture, good sound, joystick and keys
work well; its colours were not judged, as it was on a PAL screen. All else in emulators only, there the joystick
only on the Atari XL and the C64.
A robot player ran 250 steps at the top level with sound, wanted: 10 steps a second. No step
came late on any machine (Apple II: measured less precisely). The tones were recorded from all nine emulators
and their pitch measured.

Online scores (2026-12-29), in the emulators: all nine sent a score and showed the list, and a second game after it
ran without a late step. With the server off all nine said so and went on, with a silent server too (not tried on
the PC). The three letters with the stick: Atari XL and C64. On real machines
(2026-12-29): an Atari XL and a C64, each with a FujiNet, sent their scores to the same list.

TI-99/4A (added 2027-01-02, in the emulator only): a whole game, a score sent and the list shown, and the game
without an answering server. Its speed and its tones were not measured, its sound not listened to yet.

## Licence

MIT, see [LICENSE](LICENSE), except the network code in `platforms/atari-st/net` and `platforms/ql/net`: it comes
from [Quest of the Four](https://github.com/joergr72idb/quest-of-the-four) and is GPL-3.0. A program built with
`SCORES=` contains one of these or another GPL-3.0 network library, so pass such a program on under the GPL-3.0.

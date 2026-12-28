# Solder Bugs

> Made with AI: the code was written with Claude.

A small shooter for nine retro computers from one C source. Bugs fall onto your workbench; the
soldering iron shoots hot solder at them. A bug that gets through costs a life, you have three.
Every 8 bugs it gets faster, up to level 8.

**Joystick**, or **Left / Right** (or **A / D**) and **Space**. Fire or Space starts, Esc ends
(C64: RUN/STOP, ZX Spectrum: CAPS SHIFT + 1).

![The game on all nine machines](docs/machines.png)

This is step 4: text, colours, own characters, sound.

## Build and run

Needs the development kit of the machine next to this folder (or in `devkits/`):

    cd platforms/c64 && make run        # also: make, make shot, make disk

Machines: `atari-xl`, `c64`, `apple2`, `cpc`, `zx-spectrum`, `atari-st`, `ql`, `pc`, `amiga`.
With the Retro Workbench: open this folder, then **Verify all target machines**.

The game is `core/main.c`; `platforms/<machine>/platform.c` is the machine's layer from its kit.
They differ from the kits in three calls:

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

Two more changes were for speed: the Amiga's layer opens a screen of its own instead of the shell window,
and the CPC's writes fixed text straight into the screen memory.

## No tap is lost

A step of the game takes 1/10 s, a quick tap on the fire button less. So the game looks at the stick, the button
and the keys in every frame while it waits for the next step, and remembers a new press. On the Atari XL a
deferred vertical blank interrupt also does that while the program is drawing, and a held key repeats
after 5 frames instead of 40, so the iron moves smoothly.

40 ms taps in the emulators, before and after: Atari XL 3 and now 12 of 12 shots, 3 and now 10 of 10 moves;
C64 5 and now 12 shots, 4 and now 10 moves.

## Tested

In emulators only (2026-12-28), not yet on real machines, and the joystick only on the Atari XL and the C64.
A robot player ran 250 steps at the top level with sound, wanted: 10 steps a second. No step
came late on any machine (Apple II: measured less precisely). The tones were recorded from all nine emulators
and their pitch measured; nobody has listened to them yet.

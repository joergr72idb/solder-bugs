# Solder Bugs

> Made with AI: the code was written with Claude.

A small shooter for nine retro computers from one C source. Bugs fall onto your workbench; the
soldering iron shoots hot solder at them. A bug that gets through costs a life, you have three.
Every 8 bugs it gets faster, up to level 8.

**Joystick**, or **Left / Right** (or **A / D**) and **Space**. Fire or Space starts, Esc ends
(C64: RUN/STOP, ZX Spectrum: CAPS SHIFT + 1).

![The game on all nine machines](docs/machines.png)

This is step 3: text, colours, own characters. Sound is to follow.

## Build and run

Needs the development kit of the machine next to this folder (or in `devkits/`):

    cd platforms/c64 && make run        # also: make, make shot, make disk

Machines: `atari-xl`, `c64`, `apple2`, `cpc`, `zx-spectrum`, `atari-st`, `ql`, `pc`, `amiga`.
With the Retro Workbench: open this folder, then **Verify all target machines**.

The game is `core/main.c`; `platforms/<machine>/platform.c` is the machine's layer from its kit.
They differ from the kits in two calls:

- `rp_colour`: the colour of the text that follows, on black.
- `rp_shape`: a character looks like this 8 x 8 picture from now on. The pictures are in `core/main.c`.

Each machine shows what it can:

- C64, ZX Spectrum, Atari ST, Amiga: pictures in all six colours (ST with a monochrome monitor: black on white).
- CPC (mode 1) and QL (mode 4): pictures in white, a warm and a green colour.
- Atari XL: pictures in four colours with double-width pixels (ANTIC mode 4); text is white.
- PC with CGA: six colours; signs of the PC's own character set instead of the pictures.
- Apple II: plain characters, red and magenta are inverse.

Two more changes were for speed: the Amiga's layer opens a screen of its own instead of the shell window,
and the CPC's writes fixed text straight into the screen memory.

## Tested

In emulators only (2026-12-28), not yet on real machines, and the joystick not at all (keys only).
A robot player ran 250 steps at the top level, wanted: 10 steps a second. At most 1 step in 250
came late on any machine (Apple II: measured less precisely).

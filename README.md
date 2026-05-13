# GBA Super Mario Bros

A simple Game Boy Advance Super Mario Game written in C. The game runs in GBA Mode 3 and uses DMA drawing for the background, sprites, and text.

## Overview

The player controls Mario and tries to reach the flag while avoiding Bowser. The game includes:

- A start screen with Mario artwork
- A playable screen with Mario, Bowser, a flag, and a timer HUD
- Collision detection for winning or losing
- A game-over screen
- A course-clear screen
- Image assets generated for GBA use with `nin10kit`

## Controls

| Button | Action |
| --- | --- |
| START | Begin the game or return from end screens |
| SELECT | Reset to the start screen |
| D-Pad | Move Mario up, down, left, and right |

## Game States

The game is organized around four states:

- `START`: Shows the start screen and waits for START.
- `PLAY`: Handles movement, timer display, sprite drawing, and collision checks.
- `OVER`: Shows the game-over screen after Mario touches Bowser.
- `CLEAR`: Shows the course-clear screen after Mario reaches the flag.

## Build and Run

This project uses the CS 2110 GBA toolchain. From the `GBA_game` directory:

```sh
make
```

This builds `App.gba`.

To build and launch with mGBA through the provided client:

```sh
make mgba
```

To clean compiled files:

```sh
make clean
```

## Implementation Notes

- The display is configured with `MODE3 | BG2_ENABLE`.
- Sprites are represented by a small `Sprite` struct containing position, dimensions, and image data.
- Sprite transparency is handled with chroma-key drawing. The top-left pixel of each image is treated as the transparent key color.
- Drawing uses DMA where possible for faster screen fills, image copies, and sprite runs.
- `vBlankCounter` is used to drive the timer shown during gameplay.


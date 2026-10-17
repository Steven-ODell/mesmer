# mesmer

Those satisfying physics shorts, in the terminal, with sound. Balls in spinning
shapes, rings that shatter, polyrhythm arcs, a black hole eating its disk,
battle royales. Every impact plays a note, always in key.

![Bounce, escape rings, black hole, territory, arena, polyrhythm, gravity and plinko](docs/scenes.png)

## Run

```
mesmer              # last scene you had open
mesmer blackhole    # or a scene id / number
mesmer --list       # all scenes
mesmer --params arena
```

Settings, including every slider in every scene, are saved to
`~/.config/mesmer/settings.conf` when you quit.

## Scenes

| # | Scene | What happens |
|---|---|---|
| 1 | Bounce | Balls in a spinning polygon or circle (Sides slider: circle to 16). Each wall is a note. Grow-on-hit and split-on-hit modes. |
| 2 | Escape rings | Spinning rings with gaps. Slip through and the ring shatters. Pitch climbs as you escape. |
| 3 | Polyrhythm | Dots on nested arcs, each slightly slower than the last. Chimes on the line, realigns once per cycle. Arcs, circles or bars. |
| 4 | Pendulum wave | Pendulums with stepped periods drift through snakes and braids, then line back up. Top or side view. |
| 5 | Black hole | Accretion disk spiralling into one to three holes. Swallows chime and fire jets; the hole grows. |
| 6 | Gravity | N-body planets around a star. Contact merges them; heavier mergers ring lower. |
| 7 | Territory | Pong wars for 2 to 4 teams. Balls only move through their own color and steal cells. |
| 8 | Arena | Battle royale: health, devour or infect. Last color wins. |
| 9 | Plinko | Galton board. Pegs play up the scale left to right; bins grow a bell curve. |
| 10 | Chaos pendulums | Double pendulums started a hair apart, fanning out into a rainbow. |
| 11 | Mirror | Light rays in a mirrored polygon drawing star patterns. |
| 12 | Harmonograph | Damped pendulums drawing a fading figure, then a new one. |
| 13 | Resonance | Two planets in orbital resonance joined by lines: the Venus flower. Their a:b ratio is also the rhythm. |
| 14 | Rain | Raindrops on a pond, rings crossing, a slow melodic walk. |

## Keys

| Key | Does |
|---|---|
| `↑↓` `j k` | select a setting |
| `←→` `h l` | adjust it; `shift` or `H L` for big steps |
| mouse | click or drag a slider, click an option's arrows, scroll to adjust; click the canvas to poke the scene |
| `n p` `[ ]` `1-9 0` | change scene |
| `space` `.` | pause, step |
| `r` `R` `d` | restart, randomize, defaults |
| `m` `c` `i` `s` | render mode, palette, instrument, sound |
| `+ -` `< >` | zoom, sim speed |
| `a` | autoplay: a random scene with random settings every N seconds |
| `tab` | hide the panel |
| `?` | help |
| `q` | quit |

Every scene has its own Controls, plus shared Look (trails, render mode,
dither, palette, zoom, speed, frame rate) and Sound (instrument, scale, key,
octave, volume, reverb).

## Rendering

Braille mode packs 2×4 dots into each cell with truecolor; current-frame
drawing stays crisp and fading trails dissolve through an ordered dither.
Blocks mode uses half blocks for 1×2 full-color pixels, which suits the
filled scenes (Territory picks it by default). `Render: auto` lets each scene
choose.

## Sound

SDL3 audio, a 48-voice synth: bell (FM), marimba, kalimba, pluck
(Karplus-Strong), drop, glass and chip, through a Freeverb-style reverb and a
limiter. Scenes emit scale degrees, never frequencies, so everything stays in
the chosen key. Voices are balanced so the quietest still clears laptop
speakers.

## Build

Needs CMake, a C++20 compiler and SDL3.

```
cmake -S . -B build -G Ninja && cmake --build build
cmake --install build --prefix ~/.local
```

## Headless checks

```
mesmer --shot <scene> <seconds> out.ppm [cols rows] [key=value ...]
mesmer --wav  <scene> <seconds> out.wav [key=value ...]
```

`--shot` simulates and writes a picture of the final cell grid; `--wav`
renders the audio offline. `key=value` sets a scene param, `g.key=value` a
global (`g.render=blocks`, `g.palette=rainbow`).

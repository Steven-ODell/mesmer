# mesmer

Terminal physics toys with sound. C++20, SDL3 for audio only. Built
2026-10-16 as a Side project: Claude writes it, Sao uses it.

## Layout

- `src/app.cpp` main loop, layout, sidebar sliders, input, autoplay,
  settings file, and the headless `--shot` / `--wav` modes.
- `src/canvas.*` float pixel canvas in world units (y down, origin center,
  shorter side spans [-1,1]). Layers: `LIVE` (cleared per frame, crisp),
  `GLOW` (additive), `TRAIL` (persistent, max-blended, fades by the scene's
  Trails param).
- `src/screen.*` cell grid with diffing, plus braille and half-block
  converters. Braille: pixels LIVE covers solidly are always on; everything
  else goes through a 4×4 Bayer dither, which is how trails fade.
- `src/physics.*` `Shape` (spinning polygon or circle with optional gap),
  `collideInside`, `escaped`, `collideBalls`, `Particles`.
- `src/synth.*` voices, reverb, limiter. `kGain` evens instrument loudness.
  `src/audio.*` feeds it from an SPSC ring on SDL's audio thread.
- `src/scenes/*.cpp` one file per scene, registered in `registry.cpp`.

## Adding a scene

Subclass `Scene`, add params in the constructor with `addF/addI/addB/addE`
(mark `resets` when a change needs a restart, set `rlo/rhi` to keep
randomize sane), end with `finish(trail, instrument, scale, octave)`.
Simulate in `step` (fixed 1/240 s), draw in `draw`, emit `c.note(degree,
vel, x)`. Notes are scale degrees; the app maps them to the scene's scale,
key and octave, merges duplicates and caps a frame at 10.

## Verify before handing over

- Visuals: `./build/mesmer --shot <scene> <secs> out.ppm 120 40` then
  `magick out.ppm out.png` and look at it. Overrides: `key=value`,
  `g.render=blocks`.
- Audio levels: `--wav <scene> 20 out.wav`, then measure RMS of active
  100 ms blocks and RMS after a 250 Hz highpass (his laptop speakers are
  silent below that). As of 2026-10-16 every scene sits between 0.037 and
  0.093 active RMS at default volume.
- UI: run in tmux with `XDG_CONFIG_HOME` pointed at a scratch dir holding
  `mesmer/settings.conf` with `g.sound=0`, so tests are silent and do not
  touch his settings. `tmux send-keys -l $'\e[<0;X;YM'` clicks.
- Fuzz: random params for every scene through `--params` + `--shot`; 168
  runs passed.

## Traps

- Gravity in 2D collides far more than intuition says. The disk is light
  (0.05 of the star), contact uses a core of 0.25× the drawn radius, and
  jitter is small; otherwise 120 bodies merged in five seconds.
- An ESC immediately followed by another sequence must parse as a lone ESC,
  or a mouse report after it is read as typed keys.
- `Canvas` member functions shadow the free `dot()`; use `::dot` inside.

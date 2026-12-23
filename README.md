# Artery

A 3D game engine in [Blood](https://github.com/anomalyco/blood) for the desktop and the browser. Both run the same engine code and draw the same picture.

So far it has the base: a renderer, a desktop host, a browser host, First Light, glTF models and the loading and drawing of them, animation of figures, physics, terrain and plants, crowds and their decisions, saving, text shaping and layout, flat 2D drawing, immediate interfaces, developer tools, an interface demo, sound, effects, levels on a stage and a studio editor.

## Building

You need Linux on x86-64, Blood 0.0.20 and Clang. Put [wgpu-native 29.0.1.1](https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-linux-x86_64-release.zip) in `desktop/vendor/wgpu`, so that it holds `include/webgpu.h`, `include/wgpu.h` and `lib/libwgpu_native.a`. The zip's SHA-256 is `95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a`, and its headers sit in a folder deeper, `include/webgpu`.

On the desktop:

```sh
mkdir -p build
blood build first_light.main --release -o build/first_light
build/first_light
```

Drag to look round and scroll to come closer. `build/first_light --shot picture.png 3 1280 720` plays 3 seconds without a window and saves the last picture.

In the browser:

```sh
blood build first_light_web --release --emit cdylib --target wasm32-unknown-unknown -o web/program.wasm
```

Then serve `web/` with any static file server that sends `.wasm` as `application/wasm`, and open it in a browser with WebGPU. `?shot=3&width=1280&height=720` stops at the same picture as the desktop's `--shot`.

The programs in `demos` are built the same way, and find their files with `--assets`:

```sh
blood build gallery.main --release -o build/gallery
build/gallery --assets demos/gallery/assets
blood build gallery_web --release --emit cdylib --target wasm32-unknown-unknown -o web/program.wasm
```

In the browser the files are in `assets`, beside the page.

## How it fits together

| Folder | What it does |
| --- | --- |
| `engine` | The standard parts joined into a stage, so that a small game is a short program |
| `level` | Levels as plain files: items with places, parents and parts, what each kind of part holds, checks, and edits that can be undone |
| `play` | Turns a level file into a living world on a stage: follows edits, loads what parts need, draws the rest, and picks by real shape |
| `terrain` | Ground as tiles of heights and layers: files, a country generator, brushes, paths, queries and drawing |
| `scatter` | Rules for planting, grass blades, instanced trees, bushes and rocks with levels of detail and impostors |
| `water` | Waves, seas, lakes, ponds and rivers: how they look, move, and their surface for buoyancy |
| `world` | Entities and their data, places and what hangs from them, fixed steps, seeded chance |
| `navigate` | Where bodies can walk, as meshes built tile by tile, and the shortest ways over them for one or for a crowd |
| `crowd` | People walking on a mesh: steering clear of each other, queues at narrow doors, and groups in ranks |
| `mind` | Decisions as data: behaviour trees, state machines, utility scoring, planning, senses and scripted sequences |
| `store` | Saving worlds, prefabs, diffs and scenes in compact bytes or readable text, built on `std.Json` derive |
| `physics` | Rigid bodies, joints, terrain, queries, checkpoints, capsule movement and ray wheels |
| `model` | 3D models as plain data, PNG, JPEG and WebP images, and coarser levels of a mesh |
| `gltf` | Reads glTF 2.0 files into models, a little at a time |
| `assets` | Loads models, pictures and texts over many frames, each once, and watches changed files to swap whole new ones under the same ids |
| `figure` | Puts models on the GPU and draws many instances of them: skinned, morphing, tinted, coarser far off, and reloaded in place |
| `gpu` | The streams of numbers that all GPU work is written as, and a checker that reads them without a GPU |
| `texture` | Mip chains, and packing into the `Bc` formats |
| `render` | Scenes in any number of pictures: materials and surfaces with shaders of one's own (replaced in place when changed), sun, sky, lamps and their shadows, light that bounces, fog, decals, smoothing, lens and film |
| `fx` | Particles, trails, ribbons, beams and arcs as seeded fixed-step data, with a procedural atlas and ready effects |
| `animate` | Figures that move: clips, blending, layers, state machines, events, reaching limbs, feet on uneven ground, looking, springs, talking mouths and retargeting |
| `character` | What a model's node extras ask of its pose: driven helper bones, correctives, shape joints, swinging parts, and bodies dressed in garments |
| `text` | Reads OpenType fonts, shapes Latin, Greek and Cyrillic text, breaks lines and lays out paragraphs |
| `paint` | Flat drawing in one batch: boxes, shadows, gradients, paths, pictures, tiles, tile maps, text and panels in the world |
| `ui` | Immediate interfaces: layout, themes, widgets, focus for several players, text fields, localisation and accessibility |
| `tools` | Developer overlay of frame times, a console of commands, an inspector for structures and the last reasons things failed |
| `net` | Playing together over WebSockets: quantised snapshots with distance interest and a byte budget, inputs, prediction, clocks and a sans-I/O server |
| `app` | What a program is to its host: keys, input events, requests, saves, sound and recordings |
| `signal` | Spectra, filters, resampling and noise |
| `sound_files` | Reads WAV, FLAC, Ogg Vorbis, MP3 and QOA, whole or streamed, and writes WAV and QOA |
| `sound` | Mixes voices, space with HRTF and panning, rooms, buses, layered music and events |
| `synth` | Procedural sound: oscillators, FM, impacts, footsteps, weather, engines and hums |
| `controls` | Named actions and axes players bind to keys, buttons and sticks, with contexts, buffering and rebinding |
| `desktop` | Plays streams with wgpu, and owns its Wayland or X11 window, input, gamepads, sound and files |
| `web` | Plays streams with the browser's WebGPU in `play.js`, and does the rest of a page in `host.js`, `input.js`, `sound.js` and `helper.js` |
| `editor` | The studio editor: view, selection, handles, tree, parts from kinds, history, files, play and project files; a program for one game's `Game` |
| `first_light` | The scene, and its two thin programs |
| `demos/fox` | A small game on `artery.engine`: a fox gathers lights at dusk and knocks down crates (`fox.main`, `fox_web`) |
| `demos/gallery` | Models on show, as `gallery.txt` in its assets lists them |
| `demos/reload` | A fox and floor that follow shaders, models, pictures, fonts, texts and sounds changed on disk while running |
| `demos/light` | A house and its yard through a day and a night, with every kind of lamp and material |
| `demos/motion` | Six figures that walk, run, talk, wave, hop and look about on dunes |
| `demos/character` | Bodies in their base layer, posed and animated, with shapes, expressions, bones and wires (`character_demo`, `character_demo_web`) |
| `demos/physics` | Impulse Yard (`physics_demo.main`, `physics_demo_web`). Click to throw a ball, press B to throw a bean at the pointer, Space to hit the wall or R to swing the ropes |
| `demos/minds` | A town square of walkers, queued at doors, fleeing and chased by guards, seen from above with what they see and why |
| `demos/devices` | Every key, stick, finger, typed text, clipboard, file, save and tone the hosts report, with actions bound to them |
| `demos/interface` | Embergate: a game's title, settings, HUD, dialog and inventory over a 3D scene, in two art directions |
| `demos/together` | Walkers pushing crates in one yard, online over WebSockets or inside one process for a shot; `--server`, `--report` |
| `demos/sound` | Three rooms and moving sources seen from above, with meters and music; `sound_demo --wav FOLDER` writes WAV files to listen to |
| `demos/water` | A coast, lake, pond and river with foam, reflections, refraction and an underwater view |
| `demos/fx` | A stone court at dusk with fire, smoke, sparks, lightning, rain and a timed blast |
| `demos/levels` | One level file with every kind of part on a stage, on both hosts (`levels.main`, `levels_web`) |
| `demos/studio` | The editor demo over a small valley game: view, tree, parts, history, files and Play; `--shot` runs a scripted tour, `--edit` lets it change project files |
| `demos/toon` | A toon look with ink: shapes, a walking fox, a lamp, day and dusk (`toon.main`, `toon_web`) |

[docs/design.md](docs/design.md) has the rules the packages follow, [docs/characters.md](docs/characters.md) how to make and look at bodies and garments, and [docs/blood-notes.md](docs/blood-notes.md) what to know of Blood.

The engine never calls a graphics API. Each frame it fills an `artery.gpu.Stream`, and the host plays it: `desktop/play.c` or `web/play.js`. Those two are the only code that differs between desktop and browser. `gpu/stream.blood` defines every command; change it, both players and `VERSION` together.

The desktop host speaks Wayland natively and X11 when that is the display, reads keyboard, mouse, touch and gamepads without a library, writes sound through PipeWire, PulseAudio or ALSA, and makes its own files, saves, clipboard and crash reports. The browser host does the same in a page with WebGPU, fetch, IndexedDB, pointer lock, the Gamepad API, AudioWorklet, clipboard and WebSocket. Neither uses SDL.

## Checking

```sh
blood check
blood lint
blood test
blood test --seeds 100
```

After a change to drawing, compare a `--shot` from the desktop with one from the browser. They should be the same, pixel for pixel, on one graphics card.

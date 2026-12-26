# Artery

A 3D game engine in [Blood](https://github.com/anomalyco/blood) for the desktop and the browser. Both run the same engine code and draw the same picture.

It has a renderer with bounced light, glTF models, animated and customisable people, physics, terrain, plants, water, effects, sound, crowds, networking, interfaces, levels as plain files, and a studio editor.

| Read | For |
| --- | --- |
| [docs/design.md](docs/design.md) | the rules packages follow, and how they fit together |
| [docs/levels.md](docs/levels.md) | the level format, with every part and field |
| [docs/characters.md](docs/characters.md) | bodies, garments, hair, faces and character files |
| [docs/editor.md](docs/editor.md) | the editor, panel by panel |
| [docs/known-issues.md](docs/known-issues.md) | what is known to be wrong or missing |
| [docs/blood-notes.md](docs/blood-notes.md) | what to know of Blood |

## Prerequisites

- Linux on x86-64, Blood 0.0.23 and Clang.
- [wgpu-native 29.0.1.1](https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-linux-x86_64-release.zip) in `desktop/vendor/wgpu`, so that it holds `include/webgpu.h`, `include/wgpu.h` and `lib/libwgpu_native.a`. In the zip the headers are a folder deeper, in `include/webgpu`. Its SHA-256 is `95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a`.
- For the browser: one with WebGPU, and any static file server that sends `.wasm` as `application/wasm`.

## Build and run

Open the studio editor from the repository root with no arguments:

```sh
blood run --release
```

Run any [demo](#demos) the same way, or pass a project folder to the editor:

```sh
blood run --release fox.main
blood run --release -- path/to/project
```

Built programs also start from any folder without arguments:

```sh
mkdir -p build
blood build studio_demo.main --release -o build/studio
build/studio
build/studio path/to/project
```

In the browser, build a web package and serve a folder beside its `assets`:

```sh
blood build first_light_web --release --emit cdylib --target wasm32-unknown-unknown -o web/program.wasm
```

### Options

| Desktop | Browser | Does |
| --- | --- | --- |
| `FOLDER` or `--assets FOLDER` | | the program's files; if left out, each demo finds its own folder |
| `--shot FILE [SECONDS [WIDTH HEIGHT]]` | `shot=SECONDS&width=&height=` | plays without a window at 60 steps a second and saves the last picture; 1 second, 1280 by 720 |
| `--level PATH`, `--camera …`, `--frame ITEM`, `--level-light` | `level=`, `camera=`, `frame=`, `level_light=1` | [what an editor shot shows](docs/editor.md#pictures-without-a-window) |
| `--character PATH`, `--view`, `--group NAME`, `--feature NAME`, `--details` | `character=`, `view=`, `group=`, `feature=`, `details=1` | a character file, and what of it to show; views are `face`, `body`, `hands`, `feet` |
| `--tab parts\|history\|creator` | `tab=` | the editor's open tab |
| `--record FILE`, `--replay FILE` | `record`, `replay=ADDRESS` | keeps input, and plays it again |
| `--sound FILE` | | writes the sound to a file |
| `--edit`, `--read-only` | | allow or forbid changing project files (studio enables editing by default) |
| `--cores N` | | how many cores to use; changes only speed |

Saves are kept in `$XDG_DATA_HOME`, and the reasons of crashes in `$XDG_STATE_HOME`.

## The editor

```sh
blood run --release
```

Or build once and run from anywhere:

```sh
blood build studio_demo.main --release -o build/studio
build/studio
```

For the browser, serve `build/studio_web`:

```sh
mkdir -p build/studio_web
blood build studio_web --release --emit cdylib --target wasm32-unknown-unknown -o build/studio_web/program.wasm
cp web/index.html web/host.js web/play.js web/input.js web/sound.js web/helper.js build/studio_web/
cp -r demos/studio/assets build/studio_web/assets
```

Hold the right mouse button to look round and fly, drag with the middle one to orbit, and scroll to zoom. Drag files into the view to place them. [docs/editor.md](docs/editor.md) has the rest, and how to run the editor over [your own game](docs/editor.md#your-own-game).

### Keys

Every command is in the menus, in the `F1` help and in the `Ctrl+Shift+P` search.

| Key | Does |
| --- | --- |
| `Ctrl+Z`, `Ctrl+Shift+Z` | Undo, Redo |
| `Ctrl+C`, `Ctrl+X`, `Ctrl+V`, `Ctrl+D` | Copy, Cut, Paste, Duplicate the selection |
| `Delete` | Delete selected items and those below them |
| `Ctrl+G` | Group selected items under a new parent |
| `End` | Drop selected items to the ground |
| `Ctrl+A` | Select all visible items |
| `Esc` | Clear selection, cancel a drag, or close a dialog or field |
| `F2` | Rename the selected item |
| `Q`, `W`, `E`, `R` | Select, Move, Rotate, Scale tool |
| `F`, `Home` | Frame the selection, reset view |
| `0`, `Ctrl+Shift+F` | Look through camera, align camera to view |
| `1`, `3`, `5`, `7` | Front, Side, Perspective, Top view |
| `H`, `Shift+L` | Hide/show, lock/unlock the selection |
| `G`, `Shift+G`, `L` | Toggle grid, snapping, local axes |
| `Ctrl+S`, `Ctrl+Shift+S` | Save, Save As |
| `Ctrl+N`, `Ctrl+O`, `Ctrl+Shift+O` | New level, Levels of the project, Open another project |
| `Ctrl+Q` | Quit |
| `Ctrl+Shift+P` | Search commands, items and files |
| `F1` | Shortcuts and commands |
| `F5`, `F6`, `F7`, `Shift+F5` | Play, Pause, Step, Stop |

In text fields the usual editing keys work. In a dialog `Enter` confirms and `Esc` cancels.

## How it fits together

Each frame the engine fills an `artery.gpu.Stream`, and the host plays it: `desktop/play.c` or `web/play.js`. `gpu/stream.blood` defines every command; change it, both players and `VERSION` together. The desktop host speaks Wayland and X11, reads gamepads, and plays sound through PipeWire, PulseAudio or ALSA, without SDL. The browser host does the same with what a page has.

| Folders | What they do |
| --- | --- |
| `app`, `desktop`, `web` | What a program is to its host, and the two hosts |
| `engine`, `world`, `controls` | The standard parts joined into a stage; entities, places, fixed steps and seeded chance; actions bound to keys and sticks |
| `level`, `play`, `editor` | Levels as plain files with edits that can be undone; levels as living worlds; the studio editor |
| `gpu`, `texture`, `render` | Streams of GPU work and their checker; mip chains and `Bc` packing; scenes, materials, light, shadows, fog, lens and film |
| `model`, `gltf`, `assets`, `figure` | Models and images as data; glTF 2.0; loading over many frames, and again on change; drawing many skinned, morphing instances |
| `animate` | Clips, blending, state machines, reaching limbs, feet on uneven ground, looking, springs, talking and retargeting |
| `character`, `appearance`, `creator` | Dressed bodies and their shapes; character files resolved from pins and a seed; the creator panel |
| `terrain`, `scatter`, `water`, `fx` | Ground in tiles; plants, grass and stones by rules; seas, lakes and rivers with buoyancy; particles, trails and beams |
| `physics`, `navigate`, `crowd`, `mind` | Rigid bodies, joints and walkers; ways over meshes; people steering clear and queueing; behaviour trees, state machines and planning |
| `store`, `net` | Saves, prefabs and diffs; playing together with snapshots and prediction |
| `text`, `paint`, `ui`, `tools` | Fonts, shaping and layout; flat drawing in one batch; immediate interfaces; overlay, console and inspector |
| `sound`, `sound_files`, `synth`, `signal` | Mixing in space, with rooms and music; WAV, FLAC, Ogg Vorbis, MP3 and QOA; made sounds; spectra and filters |

## Demos

Build `NAME.main` for the desktop and the web package for the browser. All but `first_light` lie in `demos`, by the first word of their name.

| Desktop | Web | Shows |
| --- | --- | --- |
| `first_light` | `first_light_web` | One scene. Drag to look round, scroll to come closer |
| `fox` | `fox_web` | A small game on `artery.engine`, in one file |
| `levels` | `levels_web` | One level with every kind of part |
| `studio_demo` | `studio_web` | The editor over a small valley game |
| `gallery` | `gallery_web` | Models, as `gallery.txt` in its assets lists them |
| `character_demo` | `character_demo_web` | Bodies with shapes, expressions, bones and wires: [controls](docs/characters.md#looking-at-a-body) |
| `creator_demo` | `creator_web` | A character creator for players, with dice, undo and saved looks |
| `motion_demo` | `motion_demo_web` | Figures that walk, run, talk, wave and look about on dunes |
| `light` | `light_web` | A house through a day and a night, with every kind of lamp |
| `toon` | `toon_web` | A toon look with ink |
| `land` | `land_web` | A flight over mountains, forest and coast. `W` `A` `S` `D` `Q` `E` take over, `Shift` is faster, `R` gives back |
| `water` | `water_web` | Coast, lake, pond and river, under water and by moonlight |
| `fx` | `fx_web` | Fire, smoke, lightning, rain and a timed blast |
| `physics_demo` | `physics_demo_web` | Click throws a ball, `B` a bean, `Space` hits the wall, `R` swings the ropes |
| `minds_demo` | `minds_demo_web` | A town square of walkers and guards, with what they see and why |
| `together` | `together_web` | Crates pushed online. `--server [--port N] [--address 127.0.0.1]` hosts, `--report` measures |
| `sound_demo` | `sound_demo_web` | Three rooms, moving sources and music; `--wav FOLDER` writes WAV files |
| `interface_demo` | `interface_web` | A game's title, settings, HUD, dialog and inventory in two styles |
| `devices` | `devices_web` | Every key, stick, finger, file and tone that hosts report |
| `reload` | `reload_web` | Shaders, models, pictures, fonts and sounds that follow their files |

## Checking

```sh
blood check
blood lint
blood test
blood test --seeds 100
```

After a change to drawing, compare a `--shot` from the desktop with one from the browser. They should be the same, pixel for pixel, on one graphics card.

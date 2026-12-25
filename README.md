# Artery

A 3D game engine in [Blood](https://github.com/anomalyco/blood) for the desktop and the browser. Both run the same engine code and draw the same picture.

So far it has the base: a renderer, a desktop host, a browser host, First Light, glTF models and the loading and drawing of them, animation of figures, physics, terrain and plants, crowds and their decisions, saving, text shaping and layout, flat 2D drawing, immediate interfaces, developer tools, an interface demo, sound, effects, levels on a stage and a studio editor.

## Building

You need Linux on x86-64, Blood 0.0.23 and Clang. Put [wgpu-native 29.0.1.1](https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-linux-x86_64-release.zip) in `desktop/vendor/wgpu`, so that it holds `include/webgpu.h`, `include/wgpu.h` and `lib/libwgpu_native.a`. The zip's SHA-256 is `95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a`, and its headers sit in a folder deeper, `include/webgpu`.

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

## The editor

`artery.editor` is a studio editor for a game whose state is an `artery.engine.Game` and is `std.Storable`. The demo program is `demos/studio`, a small valley game. Build and start it on the desktop from the repository root:

```sh
blood build studio_demo.main --release -o build/studio
build/studio --assets demos/studio/assets --edit
```

`--assets FOLDER` names the project folder. It holds `project.json`, the project's levels, models, pictures and sounds, and its interface fonts under `fonts/`: `AlegreyaSans-Regular.ttf`, `AlegreyaSans-Bold.ttf` and `BarlowCondensed-SemiBold.ttf`. A project opened later from the editor may leave the fonts out; then those of the folder the program started with are used. `--edit` lets the editor list, write, move, remove and watch the project's files; without it the editor can only read them.

For the browser, build the web library and serve a folder beside its `assets`:

```sh
blood build studio_web --release --emit cdylib --target wasm32-unknown-unknown -o build/studio_web/program.wasm
cp web/index.html web/host.js web/play.js web/input.js web/sound.js web/helper.js build/studio_web/
cp -r demos/studio/assets build/studio_web/assets
```

Serve `build/studio_web` with any static file server that sends `.wasm` as `application/wasm`, and open `index.html` in a browser with WebGPU. A project in the browser lives in the page's private store, first filled from `assets/project.zip`; the Files panel shows that mode, can export the project as a zip, and its `Import` button opens the browser's chooser to bring chosen files into the project (a zip is unpacked, whole files are written at the project root). Browsers that offer the File System Access API also let `File › Open Project…` and the Files panel's `Folder` button open a real folder; the editor then starts anew on it. On the desktop, dropping files from the file manager onto the editor imports them the same way, asking before replacing one already there. The desktop and browser draw the same picture; `?shot=...` and `--shot` can be compared pixel for pixel.

### Projects and levels

A project is a folder with a `project.json`, which names it, lists its levels and says which one opens first:

```json
{"version": 1, "name": "Valley", "start": "level.json", "levels": ["level.json", "portrait.level.json"]}
```

A level is a file called `level.json`, in any folder, or one ending in `.level.json`. `File › Levels…` (`Ctrl+O`, or a click on the level's name in the top bar) lists the project's levels: click one to open it, `Open first` chooses the one the project starts with, and `Unlist` takes one off the list but keeps its file. Levels that lie in the folder without being listed show below, with `Add`. `File › New Level…` (`Ctrl+N`) asks for a path, writes an empty level there and lists it. A double click on a level in the Files panel opens it as well. Each level keeps its own view while the editor runs, and unsaved changes are asked about before another one opens.

`File › Open Project…` (`Ctrl+Shift+O`) opens another project. On the desktop it needs `--edit` and shows the folders of the computer; folders that are projects have an `Open` button. A folder without a `project.json` can be made into a project: the editor asks for its name and lists the levels it finds there. A `project.json` that cannot be read is reported and never replaced unasked.

### Your own game

Write an `artery.engine.Game`: `want` asks for the files it needs, `begin` makes its state, `step` advances one fixed step, `draw` sets the camera and adds to the scene, and `over` draws anything over the finished picture. Then make the program `artery.editor.Editor<YourGame>`:

```blood
namespace my_studio

pub fn main() -> u8 needs {
    std.sys.Clock, std.sys.Dns, std.sys.Env, std.sys.Fs, std.sys.Net, std.sys.Poll, std.sys.Random, std.sys.Stdio, std.sys.TlsRoots
} {
    provide { artery.desktop.Player } { artery.desktop.run<artery.editor.Editor<my_game.Game>>("My Studio") }
}
```

Its web exports are the four calls in `demos/studio/web/exports.blood`. The editor opens the level that `start` names in the folder's `project.json`; set the game's level there. The game adds its own part kinds by returning a `artery.level.Kinds` with them added; the inspector builds its fields from those kinds, including lists, groups, numbers, text, choices, colours, files, item references, flags and maybes. Put your game's folder in place of `demos/studio/assets` in the commands above. The editor itself never draws the game's interface in edit mode: it shows the level through `artery.play`, and `Play` starts your `Game` on its own stage, with its own camera and sound, and `Stop` gives back the edited level untouched.

### Moving around the editor

The top bar has the menus (`File`, `Edit`, `View`, `Tools`, `Play`, `Help`), the open file name with an `Unsaved` mark when it differs from the disk, on/off buttons for snapping, local axes and the grid, `Level light` (shown as `Light` on a narrow window), the four tools, and Play, Pause, Step and Stop. Below 1060 px the tool, toggle and play buttons tighten so the right-hand controls never cover the menus, even at 900 px wide. `Level light` is off by default, giving a calm neutral light for authoring; turn it on to see the edited level under its own `surroundings` sky, exposure and film, its `sun` and its `camera` or `follow` view, as Play draws it, and turn it off to return to the same working camera. The left side holds the item tree over the project files. The right side holds `Parts`, `History` and `Creator`; drag the dividers between the panels to resize them, or fold a panel with its arrow. Folders and positions are remembered between runs. The status bar at the bottom shows the selection count, camera, the last message, and the reason for any fault. A fault of the level or of a part shows a count in the bar; click it to open the list and jump to the item. While files or a game are still being made the bar says how many are still loading, and `Ready` means the view is complete.

The view is the large middle panel. The mouse selects and edits the world through the editor's camera:

- **Select**: with the Select tool (`Q`), click an item, drag a box round several, or click empty space to clear. `Shift` adds to the selection and `Ctrl` toggles an item. Selected items get a thin blue box in the view; their rows stay selected in the tree.
- **Look around**: hold the right mouse button and move the mouse to look round. While it is held, `W` `A` `S` `D` fly, `Q`/`E` go down and up, `Shift` goes faster and the wheel changes the speed; the pointer is hidden, so a turn never ends at the edge of the screen. Hold the middle mouse button (or `Alt` and the left button) and drag to orbit; hold `Shift` with that to pan. The wheel zooms toward what is under the pointer. `F` frames the selection so all of it fits in the view.
- **Axis views**: `1` front, `3` right side, `5` angled perspective, `7` top.
- **Move, turn, scale**: choose `W` (Move), `E` (Rotate) or `R` (Scale); handles are drawn over everything at full strength from the middle of the selection. Drag an axis handle, a rotation ring, or the centre handle. `Ctrl` while dragging ignores snapping for that drag; `Esc` cancels the drag and puts every item back. Every drag is one undo step. `G` toggles the grid, `Shift+G` snapping, and `L` local axes.
- **Tree**: click a row to select. Click its arrow to fold children. Drag a row onto another item to make it a child without moving it in the world. `F2` renames in the tree. The eye and lock icons appear on hover or when set: an eye hides an item from the view and picking without deleting it; a lock keeps it from being moved or edited in the editor. The search field finds items by name, kind or id; `+` adds a default item.
- **Parts**: the inspector shows the pose first: `Place`, `Turn` in degrees, and `Scale`, each with typed `X`, `Y`, `Z` fields. Drag a number to scrub it, or type an exact number and press Enter. Then come the item's parts. Each part has a header with `Copy` and `×` to remove it; `Add part…` adds one from the game's kinds. Dropdown fields start with `None` where empty is allowed, and a value that is not in the list is shown as it is with `(missing)`. Numeric fields near their range also have a slider. Colour fields open a picker with typed channels and sliders that go above 1 for HDR light. Edits reach every selected item. `Undo` and `Redo` are in `Edit`, and the `History` tab lists every step and marks the saved one.
- **Creator**: select one item with an `appearance` part and open `Creator`. Search finds choices across every group; the group list narrows to one group, and each group shows its presets as buttons first, then slot choices as preview cards, controls as sliders, colours as swatches and marks as switches. The hair group lists the base first, then front, top, sides, back and tied pieces; presets may set slots and sliders together, so one hairstyle click changes the whole head and undoes in one step, and only sliders that act for the worn pieces are shown. Pinned choices carry a dot and a `×` to release the pin. `Dice` rolls one group while freezing everything outside it with pins; `Dice all` rolls every unpinned choice, and `Reset` clears the pins, body, height and seed. When the group is `All`, only the top `Dice all` is shown. `Save look` writes the resolved look as `Look.text` JSON to a project file; `Load look` reads one back onto the selected character; `Copy look` and `Paste look` carry a look to another character through the same exact pins. `Face`, `Body`, `Hands` and `Feet` frame those parts of the selected figure. Every change, including a slider drag, is one undo step. The panel is `artery.creator`, a plain panel over a character file and pins that any game can draw.
- **Models and figures**: drag a model file (`.glb` or `.gltf`) from the project files into the view, or place it through the files panel. A rigged model offers `Model` or `Figure` when placed. A selected model part has a `Real size` action: it asks for a height in metres and sets a uniform scale from the model's own size, without touching anything until you confirm. A figure has a clip list read from its file, morph weight sliders by name with a search field even for hundreds of morphs, and preview controls in a bar at the bottom of the view: choose a clip, `Play` or `Pause`, drag the time slider, and toggle `Bones` to see the skeleton. The bar is only as tall as its content and leaves the framed subject clear above it. Previewing never changes the level. When the model or rig file changes on disk, the view reloads it at once and keeps the preview clip and time, the morph sliders, the bones setting and the camera.
- **Lights**: a selected lamp shows its shape and reach as thin lines: rings for a ball's reach, the cone and rings for a spot. A selected sun shows its direction. Editing a lamp changes its light and its lines live. A sun part follows its hour, day and latitude while `by_time` is on; editing those fields turns it on and editing the sun's own direction or light turns it off. `demos/studio/assets/portrait.level.json` is a portrait set-up ready to drop into a level: a backdrop, studio floor, key, fill and rim lamps and a portrait camera. `Tools › Add Light Grid` fits a grid of bouncing-light probes round the selected items or solid things near the view, for rooms and shaded places.
- **Files**: the Files panel at the bottom left shows the project's name, folders and files. `project.json`, the open level and the level that opens first cannot be removed there. Folders fold with their arrow; the search field filters all files by name or path. Image and model files show small thumbnails of what they hold. Drag a file into the view to place it: a model as above, a picture, a sound, or a `.level.json` as a nested level. Click a file to choose it, then use the row of actions above the list: `Rename` and `Move` open a dialog with the path to fill in, and an existing destination asks before replacing it; `Remove` asks before deleting the file. If levels or character files of the project use the chosen file, the panel reads them first and says which files they are: renaming or moving offers to update those references, and removing warns that they will point at a missing file. In the browser, a chosen folder or the private store is shown with its mode, and `Import` opens the browser's chooser for files (a zip is unpacked; whole files go to the project root). On the desktop, drop files onto the window to import them, again with a question before replacing a file already there.
- **Play**: `F5` starts the game from the level as it is being edited; `F6` pauses and resumes, `F7` takes one step while paused, and `Shift+F5` stops and returns to editing with camera and selection as they were. What is wrong with the level or its files is listed in a `Problems` panel in the view.

### Keys

Every command is in the menus, the `F1` help panel and the `Ctrl+Shift+P` command search. The keys are:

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
| `F` | Frame the selection |
| `1`, `3`, `5`, `7` | Front, Side, Perspective, Top view |
| `G`, `Shift+G`, `L` | Toggle grid, snapping, local axes |
| `Ctrl+S`, `Ctrl+Shift+S` | Save, Save As |
| `Ctrl+N`, `Ctrl+O`, `Ctrl+Shift+O` | New level, Levels of the project, Open another project |
| `Ctrl+Q` | Quit |
| `Ctrl+Shift+P` | Search commands, items and files |
| `F1` | Shortcuts and commands |
| `F5`, `F6`, `F7`, `Shift+F5` | Play, Pause, Step, Stop |

In text fields the usual editing keys work: arrows, `Home`, `End`, `Backspace`, `Delete`, `Shift` selections, `Ctrl+A`, `Ctrl+C`, `Ctrl+X`, `Ctrl+V`, `Enter` and `Esc`. In a dialog `Enter` confirms the default action and `Esc` cancels. In the item tree `Shift` and `Ctrl` when clicking extend or toggle the selection.

### Saving and working with another program

`Ctrl+S` asks the host to write the open level atomically: a whole new file is written beside it and renamed into place, so another program never sees half a level. On the desktop this needs `--edit`. A save from the editor is exact, and undoing every step gives back the first level text bit for bit.

While you edit, the editor keeps a recovery copy of unsaved changes in the host's store every ten seconds. If it starts and finds one, it offers `Recover unsaved edits` with `Restore` or `Discard`. The layout of panels is kept in the same store. Closing a dirty level asks whether to save, discard or cancel.

The editor watches the open level and the model files it uses. To change a level from an agent, script or another editor while the editor is open, simply write the level file atomically; the editor reloads it as soon as the host says it changed if you have no unsaved edits. If you do have unsaved edits, it asks whether to `Keep mine` or `Take theirs` in `The level changed on disk`. If a write from the editor finds that the file changed since it was read, it refuses and offers to overwrite. Editing a level file directly needs no editor call at all: it is plain JSON text with one item per entry and its parts; keep item ids 16 hex digits and never use `0` as an id. Model and rig files are watched the same way; a changed model reloads in place while the figure preview keeps its clip, time, morphs, bones and camera.

To inspect a level without opening a window, give the editor a level, a camera and an item to frame with `--shot`. Without those options the demo `--shot` still runs its scripted tour. With `--level PATH` (below the assets folder), `--camera EYE_X EYE_Y EYE_Z TARGET_X TARGET_Y TARGET_Z [FOV]` (the field of view is in radians between 0 and pi), and `--frame ITEM` (the item's name or 16-digit id), it opens that level, selects and frames the item, and saves the editor picture at the requested seconds and size:

```sh
build/studio --assets demos/studio/assets --edit \
  --shot build/studio_shots/level.png 3 1280 720 \
  --level level.json --camera 6 4.4 8 0 0.5 0 0.75 --frame Pillar
```

`--frame` without `--camera` keeps the current viewing direction and moves the camera to fit the item, so it also works for a character or model whose feet must be in the picture. `--level-light` draws an editor shot with the level's own sky, sun, lamps and film instead of the editor's calm working light; a level's own camera or follower also applies unless `--camera` overrides it. `--shot FILE [SECONDS [WIDTH HEIGHT]]` runs that many seconds at 60 steps a second (one second if omitted) and writes a PNG; the defaults are 1280 by 720. Files are read from `--assets`; `--edit` allows the Files panel to list and watch the project during the shot. The same picture is available in a browser from the query string on the page, for example:

```text
index.html?shot=3&width=1280&height=720&level=level.json&frame=Pillar&camera=6,4.4,8,0,0.5,0,0.75
```

The browser uses the same `level`, `frame` and comma-separated `camera` (six numbers, or seven with the field of view in radians after them, 0.75 by default), stops after `shot` seconds, and uses the level's own light when `level_light=1` is given. A missing level, an item that is not in it, or camera values that are missing, not finite or out of range end the shot with a reason and a nonzero code on the desktop, and with that reason shown in the page in the browser. Both hosts draw the same picture for the same options and assets.

## How it fits together

| Folder | What it does |
| --- | --- |
| `engine` | The standard parts joined into a stage, so that a small game is a short program |
| `level` | Levels as plain files: items with places, parents and parts, what each kind of part holds, checks, and edits that can be undone |
| `play` | Turns a level file into a living world on a stage: follows edits, loads what parts need, draws the rest, and picks by real shape |
| `terrain` | Ground as tiles of heights and layers: files, a country generator, brushes, paths, queries and drawing |
| `scatter` | Rules for planting, grass blades, instanced trees, bushes, ferns, varied boulders, broken crags and crystals with levels of detail and impostors |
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
| `appearance` | Character files: bodies, slots, controls, presets, colours, marks and soft stacks, resolved from pins and a seed |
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
| `demos/water` | A coast, lake, pond and river with foam, reflections, refraction, an underwater view and a moonlit night among ice floes |
| `demos/fx` | A stone court at dusk with fire, smoke, sparks, lightning, rain and a timed blast |
| `demos/levels` | One level file with every kind of part on a stage, on both hosts (`levels.main`, `levels_web`) |
| `demos/creator` | A player-facing character creator screen: one character on a lit stage, the reusable creator panel, hairstyles and clips the figure has, base-layer clothes, drag to turn, zoom, dice, undo, name and saved looks (`creator_demo`, `creator_web`); `--assets DIR --character FILE --group NAME` or the browser’s `?character=FILE&group=NAME` opens any character file and group, with `?view=face\|body\|hands\|feet` |
| `demos/studio` | The editor demo over a small valley game: view, tree, parts, history, files and Play; `--shot` runs a scripted tour or a level with a camera and an item to frame, `--edit` lets it change project files |
| `demos/toon` | A toon look with ink: shapes, a walking fox, a lamp, day and dusk (`toon.main`, `toon_web`) |

[docs/design.md](docs/design.md) has the rules the packages follow, [docs/known-issues.md](docs/known-issues.md) what is known to be wrong or missing, [docs/characters.md](docs/characters.md) how to make and look at bodies and garments, and [docs/blood-notes.md](docs/blood-notes.md) what to know of Blood.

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

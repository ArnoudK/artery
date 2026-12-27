# How Artery is put together

What the packages owe each other. Read it before adding one. The [README](../README.md) lists the packages; the formats are in [levels.md](levels.md) and [characters.md](characters.md), and the editor's manual is [editor.md](editor.md).

## Rules for every package

- A package does one thing and takes and returns plain data. It depends on another only for what it calls.
- What only draws may read the world and never changes it. The world moves in fixed steps, from input and its own state alone, with randomness from `artery.world.Dice`. The same steps give the same world, so games can be saved, replayed and played together.
- Nothing slow happens inside a step or a picture: load, compile and allocate ahead, and reuse memory. A frame that repeats the last should allocate nothing.
- Right-handed, Y up, metres, seconds, radians, kilograms. A camera looks along -Z and a figure along +Z. Colours are linear unless named otherwise. Triangles run anticlockwise seen from outside.
- Everything works with several players. Nothing knows of "the" player or "the" camera.
- A demo lives in `demos/<name>`, with `desktop` and `web` packages of a few lines beside it and its files in `demos/<name>/assets`.

## A frame

`artery.app.Program` is the whole contract with the host. A game's `frame` reads the `Input`, then

1. asks `Clock.advance` how many steps to take, and for each: `Places.begin_step`, then the game, animation events, physics, and `Clock.count`;
2. calls `Places.settle(clock.between())`, poses the figures for the picture, and gathers what to draw;
3. draws through `artery.render.Renderer`, then any interface over it, in a pass that keeps `SCREEN`.

- **Sound**: `sound` is called apart from frames and fills interleaved stereo with `artery.sound.Mixer.fill`, which allocates nothing. Games read `Mixer.events` in their steps and clear them after. `Mixer.loudness` and `Mixer.level` are meters. Sounds come from `artery.sound_files` or `artery.synth`.
- **Cores**: large work is cut with `pieces`, `piece` and `join`, of `Program` or `artery.engine.Game`. The desktop runs pieces on all cores, the browser one after another. A piece reads the program and writes to its `Lane` alone, so any number of cores gives the same; `--cores 1` proves it. Cut by a count of work, never by time. Engine code starts no threads. Examples: `artery.terrain.Maker` and opening-time asset decoding (`Stage.asset_*`, which runs before `Game.pieces`).
- **Files, saves and messages** are asked for through `Output.ask` and arrive in a later `Input`. Code that loads is a state machine that is given arrivals.

## A game on a stage

`artery.engine.Engine<G>` is a `Program` made of a `Game`, and does the above in the right order. `demos/fox` is a whole game in one file. A `Stage` holds the standard parts, all open, and joins them by entity: `body`, `walk`, `act`, `sound` and the tables `props` and `lamps` give an entity what it has, and `end` takes everything away.

- `want` asks for files. `begin` runs once all are there. What fails gives its reason to `Stage.fail`, and the host shows it.
- `step` moves the world and says what walkers, bodies and motions shall do. They do it right after: motions, walkers, bodies.
- `draw` sets the cameras and adds to `scene` what the stage does not know of. `pose` has the last word on a figure, for looks and talk. `over` draws the interface. `ended` is where a game sweeps its own tables.
- A program that cannot go on calls `Requests.fail` with the reason, with or without a stage.
- `Stage.reset` makes a stage as new for another game. `Stage.new`, `gather`, `paint`, `move_all`, `sweep` and `pose_all` drive one without `Engine`.
- `Stage.cached_shapes` keeps parsed `.shapes` files by file number and version, up to 64 MB and always the last.

A game without a stage writes its own world: `Entities`, `Places` and a `Table` for each kind of data, with systems as functions over the tables they need. After despawning, give every table `sweep(entities.gone())`, then call `forget`.

## Levels

[levels.md](levels.md) has the file format and every kind of part.

- `artery.level` reads, writes and checks. The same level always gives the same text. A `Kind` says what a part holds: fields with a `Form`, a line of help and a first value. `kinds()` of `artery.play` has the engine's, and a game adds its own to the same `Kinds`.
- `Level.faults` checks a level against its kinds, and `Level.files` lists what it needs. A game reads a part with `Part.read<T>` into a structure that derives `std.Json` with the same field names; lists of numbers are `Vec<f32>`.
- All changes to an open level go through `Editing.change`, which refuses to leave an item without its parent, keeps the way back, and joins a drag into one step. `take_touched` tells which items to look at again.

`artery.play` puts a level on a stage with a `Set`:

| Call | Does |
| --- | --- |
| `want`, `ready`, `loading` | ask for files; whether no ask waits; how far all has loaded, 0 to 1 |
| `follow` | makes the stage match the level for the given ids (none for all) |
| `problems` | faults by item. An item whose file is missing or broken keeps its place with a marker |
| `draw` | adds what is not entities: terrain, plants, water, effects |
| `step` | moves path walkers, `motion` parts and navigation agents, which cross `nav_link`s and avoid each other and other walkers |
| `navigate(stage, item, goal)`, `navigation(item)` | sends an agent; whether it is idle, moving, arrived or unreachable |
| `entity`, `item`, `bounds`, `pick` | join items and entities; an item's box in its own space; what a ray meets first, by real shape |

- `OnLevel<G>` makes a `LevelGame` an engine `Game`. Loading is counted in work units (~10 ns each on desktop; `play/budget.blood`): live play aims for ~5 ms/frame (~10 ms while opening) and backs off when frames slow down; shots use a fixed 4,000,000 units/frame so they stay repeatable. `Set.loading` reaches `1.0` only when all items are on the GPU and ground can be stood on.
- Hot-reload preserves warm state: colour, transform, clip, light and camera edits do not rebake or re-upload figures; terrain weather edits keep the ground; plant rule edits keep plant meshes and pictures.
- `draw` runs while the level loads. `Set.step` and `LevelGame.step` begin once `Set.loading` reaches 1.
- The host hands over run options through `Input.option`, and `Stage.option` keeps them. `LevelGame.configure` may change the level before any of its files are asked for.

## The editor

`artery.editor.Editor<G>` is a program for one game, `G: artery.engine.Game + std.Storable`.

- It holds the level in `artery.level.Editing` and draws through its own `Stage`. Play copies the level onto a second `Stage` and runs `G` there; Stop gives back level, camera and selection untouched.
- A project is a folder with a `project.json`, read and written by `artery.level.Project`. `Requests.folders` lists the computer's folders. `Requests.open_project` ends the program and begins it anew on another folder, so nothing of the old one is left; in the browser it opens the folder chooser.
- Its `Files` part reads by path, and keeps saves, recovery copies (for each project), the listing and the layout through `Requests`.
- `key_table` drives every menu, shortcut, help line and search entry. `templates_for(kinds)` builds the `Add` menu from the game's own kinds; each template inserts fresh parts as one `Core.apply` step.
- When the open level changes on disk, `take_external` reads and checks it whole before touching the scene: a valid file loads through `Core.reload` (keeping camera and surviving selection), while a faulty one fills `disk_faults` without replacing the good level. `all_problems` gathers level, stage, import and `check_project` faults for the bar, list, summary and clipboard.
- `artery.creator` is the [creator panel](characters.md#the-creator), for the editor and games alike.

## Files that change while a program runs

- **Project files**: `Requests.list`, `write_file`, `move_file` and `remove_file` answer in `Input.files` under the request's number, with a status byte (0 good, 1 refused) and UTF-8 text. A listing is JSON: `mode`, then `name`, `path`, `folder`, `size` and `changed` for each entry.
- Paths stay inside the project folder; links and `..` are refused. A write is whole or not at all: a file beside it, synced, then renamed. Overwriting a file that changed since it was read is refused unless forced; its fingerprint is `artery.app.content_mark`.
- The desktop allows these only to a program that asks for it in `artery.desktop.run`, or with `--edit`, and never with `--read-only`. A browser with File System Access uses a folder the player picked, kept for the next visit; otherwise the project lives in the page's private store, with a zip taken in or given out.
- **Watching**: `Requests.watch(request, path)` takes the number `Requests.read` gave, and the host puts it in `Input.changed` when the file changes, goes or comes back. Hosts ignore it while recording, replaying or taking a `--shot`. The desktop uses inotify; `helper.js` asks with `HEAD`, which any static server answers.
- **Assets**: `Assets.watch(ask, on)` watches all files, and `Assets.changes(input.changed, ask)` loads the changed ones again. The old value stays, `Ready` and under the same id, until the new one is whole; then `model_version` or its siblings rises. A failed reload gives its reason in `Assets.problems`, a file that never loaded in `Assets.failures`.
- **Followers**, all under the same ids: `Figures.reload`, `Painter.replace_picture`, `Fonts.replace`, `Mixer.set_file`.
- `Stage.reload` is the one switch for a game on a stage: it watches its assets, reloads cast models in place with their fit and takes shader reports. `Stage.reasons` lists what is wrong for `artery.tools.Reasons` to draw.

## Drawing

The engine never calls a graphics API: everything goes through the streams of `artery.gpu`. Writes count for the whole frame, since hosts play them before any pass.

### Scenes and pictures

- A `Scene` holds things, draws, lamps, decals, mirrors, a grid of light probes, lines and the light. `Renderer.paint` draws it in any number of `Picture`s: parts of the screen, or canvases that surfaces show.
- Pictures are drawn in order, and each keeps its place in the list, where its memory of the last frame belongs. A canvas seen in its own picture shows the picture before.
- Light is in real units: lamps in lumens, falling light in kilolux, shining light in kilonits. `Light.at` gives a sky and sun that agree, and `Look.exposure` brings it to the screen. Other numbers work too, as long as sun, sky and lamps agree.
- Lamp shadows are kept until something moves in their reach. A `Draw` that looks the same as last time says `still`, or lamps round it are drawn again in every picture.
- Clouds are a layer of real depth on a round earth, marched at half the picture's size. `Air.clouds`, `cloud_depth`, `cloud_height` and `wind` shape them, and `Quality.cloud_steps` says how finely. Thin ones lie higher up.
- Cloud shadows come from the same clouds, so what covers the sun shades the ground below it. They lie on everything that takes sunlight or moonlight, never to black. The wind moves both alike.
- `Thing.id` tells things apart when the list changes. Without ids, what moves up the list seems to jump.
- `Quality` says how much work goes into a picture and `Look` what film and lens make of it. What is off costs nothing. Changing the quality may make shaders anew, so do it in a menu.

### Surfaces

What is not a plain textured mesh is a surface: WGSL with `place` and `surface`, described at `SHARED_WGSL` in `render/shaders.blood`. The renderer makes the shaders of all its passes from those two, so a surface casts shadows and is lit without knowing of it.

- Start from `new_placed` and `new_surface`. A surface that moves sets `before` to where the point was in the last picture, or smoothing smears it. `light` runs once for the sun and each lamp that reaches the pixel, so it holds no loops of its own.
- A see-through surface can read depth and colours of the solid scene behind it. `blend` is `Over` by default, or `Add` for light.
- `see: .Through` tests the depth of what stands before it, unless `tests_depth: false`. Then the surface tests `scene_depth` and `scene_place` for each pixel itself, and traces its own reflections.
- Group 0 belongs to the renderer, 1 to the surface's material, 2 to its objects, 3 to whatever else it needs. Keep to 4 groups and the limits of every WebGPU browser. In the fragment stage the renderer takes 2 storage buffers, 7 textures and 3 samplers, which leaves 6, 9 and 13. All 8 storage buffers of the vertex stage are free.

### Own shaders and checks

- `Material.shader_code` brings up to four colours, eight numbers and four textures, in group 1. Models, figures and appearance parts give own shaders by material name; [levels.md](levels.md#own-shaders) says how to write one. On figures they have five standard maps and no occlusion map, to stay within 16 textures a stage.
- `Stream.check_begin(request, line)` and `check_end(request)` go round a checked shader. The host reports errors by line instead of ending the program; lines before `line` count as line 1.
- `Renderer.add_surface_checked(gpu, spec)` draws nothing until the host accepts, and `Renderer.replace_shader(gpu, surface, code)` keeps the old shader until then. `Figures.check_own` does the same for figures.
- `Renderer.shader_report(gpu, request, why)` takes the answer from `Input.gpu_reports`: an empty reason accepts, any other refuses and is kept, with lines counted in the surface's own code. `material_ready`, `material_refused` and `material_request` tell what became of a material's check.
- Plain `add_surface` is unchecked, so a broken built-in shader ends the program with its reason.

### Toon

`Material.toon` and `Figures.set_toon` choose `Toon`: flat bands with a shade tint, a flat highlight and a rim, from the same sun, lamps, shadows and sky. Its ink is one screen pass, before smoothing over time: round silhouettes, and thinner at folds and overlaps, fading on fine forms. It follows holes, skinning, morphs and cloth. Without a toon surface no ink pass is made.

## Models and figures

`artery.assets.Assets` turns paths into models, pictures and texts, each loaded once. Ask with `model(ask, path)` and keep the id. Give `Assets.step` the arrivals and a budget in every frame. While a stage opens (before `Game.begin`, or when `Stage.work >= artery.engine.OPENING_WORK`), whole images, packed views and large glTF parts decode ahead across cores through `Program.pieces` while `Import.step` still assembles everything in file order; below `OPENING_WORK` decoding stays incremental on one core. `model_state` is waiting, ready, or failed with a reason; nothing stands in for what failed.

`artery.figure.Figures.add` gives a figure at once. Its instances can be made, moved and posed from then on, and are drawn once `load`, called in every frame with a budget, has it on the GPU. In a frame:

1. `move_to`, `pose` and `morph` for what changed. A pose is one `artery.world.Pose` for each node, relative to its parent. Morph weights lie side by side: for each node with a mesh, in the order of nodes, each morph of the mesh. What jumps is told by `jump_to`, so that it leaves no streak.
2. `settle`, once: works out where every joint and part is, and keeps where they were.
3. `draws` for each camera; what it adds goes to `Renderer.draw`.

Simpler levels of a part keep their error under `detail` pixels. GlTF material `extras` choose the finish; [characters.md](characters.md#materials) has them and `_DETAIL`.

## Animation

A `Rig` is built once from clips and a `RigSpec`, and shared. Each figure owns a `Motion`, the whole state of its animation, moved in two halves:

- **In a step**: set the parameters, then call `Motion.step`. It leaves `events`, each once, and `stride`, how far the clips carry the figure. Only these may touch the world. Physics may cut a `stride` short, and what it allows moves the figure. A step that needs a joint, as for a hit, calls `Poser.pose` with `between` 1.
- **For a picture**: `Poser.pose` with `Clock.between` reads the `Motion` and changes nothing. What works on the finished pose follows, in this order: `Look.aim`, `Look.turn_eyes`, `Talk.say`, `Feet.plant`, `Skeleton.reach` for hands, `Springs.swing`, `Skeleton.to_model`. Looks, feet, talk and springs remember the last picture and are given the seconds since. They are for the eye alone: a rule of the game never reads them.

Eyes reach their target within a tenth of a second and stay on it while the head follows. `Gaze.glance` is what the head leaves to them, and `Look.lower_lids` lets the lids go along. To aim a weapon, put a 2D space of additive clips in an adding layer, or give `Skeleton.gaze` the hand as its eye.

## Characters

[characters.md](characters.md) is the guide for model makers, and lists the [calls](characters.md#from-code).

- `artery.appearance` turns a `.character.json`, pins and a seed into a `Look`. Each named choice has a stream of its own, so adding a slot leaves other rolls alone. `Look.text` and `Look.read` keep it bit for bit.
- `artery.character` dresses a body, bakes its shapes within a work budget on the calling thread, and applies shape joints, then driven bones, then correctives to each pose. `Bounce.swing` comes after posing, for the picture alone.
- Colour changes need no new bake. Changes of geometry do, and the old figure stands and plays on until the new one is ready.

## Playing together

`artery.net` is pure bytes and time. `Sim` is a game's shared rules: join, leave, one fixed `step`, `view`, `restore`. `Server<W: Sim>` and `Client<W: Sim>` never touch a socket or clock: a host feeds bytes and monotonic time, sends `take_out` packets, and asks `Client.wants_connect` and `wants_close`.

- **Precision**: places, speeds and inputs in 1/256 (error at most 0.0034), turns as smallest-three at ten bits (at most 0.004 rad). Game data crosses as `std.json.Value` trees through `artery.store`.
- **Server**: filters by distance from the client's own thing, sends differences to the view the client last confirmed, and caps snapshots at `ServerConfig.budget` bytes, keeping the rest for later. Inputs are buffered a limited number of ticks ahead, and an unread outbox cuts off a slow client with a reason. Seats survive a lost line for `reconnect_ns` and resume by token. `Server.past(tick)` keeps recent views for hits.
- **Client**: restores the last confirmed view and replays its inputs, fades corrections over `smooth_seconds`, and shows other things `interp_snapshots` intervals in the past. Hello and Welcome measure the clock before the first prediction; later `Ping` and `Pong` keep the best recent round trip.
- **Hosts**: `Link<W>` runs a `Client` through `Input` and `Output.ask`. `Host<W>` wraps a `Server` with WebSocket handshake, frames and bounded buffers, so a server's main only moves bytes and time.

## Flat drawing and interfaces

- **`artery.paint`** draws sRGB shapes, paths, pictures, tiles and text in one draw call over `SCREEN`. `Painter.begin` opens a frame in units of `scale` pixels. `Painter.finish(gpu, scene)` keeps `SCREEN` and blurs `scene`, the finished picture as a texture, where a panel asks. Glyphs are exact curves, cached within a frame's budget. `Style.ink` is packed RGBA8 sRGB. `Painter.panel` makes a `Panel`, a quad in the world drawn through `Scene.draws`.
- **`artery.ui.Ui`** owns a painter and its fonts: `begin(input)`, widgets in order, `finish(out, scene)`, which also sends clipboard, typing and cursor requests. Units come from `Input.density`, the theme's scale and `Ui.access`; pointer places in `Input` are pixels. `Ui.theme` may change in any frame. `Ui.access` sets scale, contrast, reduced motion and colour vision. Widgets record hit boxes for the next frame. The keyboard and up to four pads keep separate focuses.
- **`artery.tools`**: `Overlay` samples frame times and counters, `Console` has commands, history and a log, and `Inspector` edits any `Inspected` structure by field number.

## Effects

`artery.fx.Sim` is the whole particle state, apart from drawing. The same seed, specs and steps give the same bits on desktop and browser; `Sim.state_hash` proves it.

- `Sim.step(dt)` spawns, moves by curves, forces and fields, meets colliders, and reports Born, Hit and Died in `events`. A steady step allocates nothing.
- An `EmitterSpec` has a `Look` (sprite, life, `Curve`s for size, turning and velocity, colour `Ramp`, stretch, `Kind`, `Tail`, bounce, stick, level, flutter), a `Shape` (point, sphere, box, cone, ring, or triangles from `Sim.add_surface`), direction, spread as the cosine of its half-angle, rate, burst, duration, `Forces` (gravity, wind, drag, turbulence), and LOD near and far.
- `max_particles` bounds an emitter's own. `world_space` particles stay in the world while others follow the emitter. A `seed` gives an emitter its own stream.
- Drive with `Sim.add`, `place`, `set_at`, `set_rate`, `burst`, `stop` and `remove`. `add_collider` takes planes, spheres and boxes; `add_vortex` and `add_attractor` act on all. `Sim.look_from` turns on LOD.
- `cap` is the hard bound, `max_alive` the budget, and `dropped` counts births refused. `Sim.snapshot` writes all state, and `Sim.restore` refuses what is not whole.
- `Kind`: `Flat` shows its colour whatever the light, `Glow` adds light, `Lit` takes light and shadow, `Flame` gives off light and partly hides what is behind. Sprites fade near solid things and the eye, and pale rather than get thinner than 1.5 pixels. A `Tail` is a streak that outlives its particle, and part of the hash and snapshot. It meets light as its particle does, so tails of `Flat` ones stay flat.
- Smoke puffs count as balls: one that the eye is in stays in view until most of it lies behind. The puffs of an emitter together dim the light on their way through the cloud, dark smoke more than white spray. Sprites of `TILE_DROP` and `TILE_SPLASH` are water: at least 2.5 pixels wide, and lit from any side.
- Ready specs: `fire`, `fire_glow`, `smoke`, `sparks`, `embers`, `explosion`, `explosion_sparks`, `explosion_smoke`, `shockwave`, `dust`, `magic`, `rain`, `rain_splash`, `ripple`, `snow`, `splash`, `spray`, `mist`, `motes`, `leaves`, `spores`, `fireflies`, `wisps`.
- `artery.fx.Trails` holds ribbons: `add` a `TrailStyle`, `step(dt)`, `emit(id, point)`, `beam`, and `arc` for lightning. Those that are not `additive` take light and shadow. `snapshot` and `restore` save them.
- `artery.fx.Display` goes on the GPU while loading. `Display.show(gpu, sim, trails, scene.draws)` adds at most six draws: flat, glowing, and lit or burning sprites, and flat, lit and glowing ribbons.

## Terrain

`artery.terrain` holds ground as tiles of a world square, each with a `Key` of level and place.

- `Ground.tend` takes any number of eyes and lists missing tiles, coarse first, letting go of far ones. A child only lives beside its three siblings. `Ground.give` takes a finished tile from a `Maker` (a generated `Country`) or from `Files` (tile files, raw and PNG `HeightMap`s). Edits stay in the ground while a tile is away, and changed tiles get a new `version`.
- Level 0 is the truth: `Ground.height`, `spot`, `masks` and `ray` answer from it, and `Ground.grid` gives columns for physics.
- Call `Terrain.new` while loading, `Terrain.update` in each frame after `Ground.tend` and feeding the maker or files, then `Terrain.draws`. Snow, wetness and sea level are fields of `Terrain`. A hole is a sample's lowest bit.
- The shader blends eight layer looks, with made pictures of a metre or two near the eye. Layers that a terrain brings pictures for keep those. Rock, moss and snow follow the shape of the ground.
- Broken rock is one made picture of hollow breaks at three sizes that cross (`Breaks`). Steep faces show it twice, at arm's length and at the size of boulders; the larger one ends before its repeats could be seen from afar, where the beds take over.

## Scatter

`artery.scatter.Rule` says which plant or stone grows on which layers and bands of slope, height, flow and curvature, how densely, how far apart, in which clusters and by what density map. `gather` over a rectangle gives the same `Plant`s wherever it is asked, so chunks agree.

Species: 0 oak, 1 pine, 2 birch, 3 leafy bush, 4 tundra shrub, 5 and 12 to 14 boulders, 6 crag, 7 snowy pine, 8 dead tree, 9 dwarf birch, 10 fern, 11 crystals, 15 fallen log (its size is its length), 16 stump, 17 reeds.

- Every species has three shapes (`SHAPES`). `shape_at` picks by where a plant stands, so levels keep their species numbers. A species in one shape is a `Form`, with its own meshes and pictures. All shapes of a species keep to the same solid core, so what walkers bump into does not depend on the shape.
- `Plants` grows its meshes while loading. Each plant picks a level by how many of its own sizes away it stands: a close mesh, a middle one, then one of eight flat pictures, four from the level and four from half way up the sky. Neighbouring levels share a pixel's samples, so none jumps. A picture bulges towards the eye like a crown, so neighbours do not cut each other in straight lines.
- `Plants.draws` goes from near to far. Add plants first, then grass, then terrain: what is hidden behind leaves is then never shaded.
- The middle mesh casts the close one's shadow, and the picture casts it farther off. Pictures keep colour, normals and openness, so the sun lights them as it lights the mesh.
- A trunk is one tube that begins under the ground. Bark, moss and broken stone faces are made in the shader; leaves are cut from one picture of sixteen sprigs.
- `bush_core` says how much of a bush is solid: a leafy bush, tundra shrub or dwarf birch has a woody core narrower than its leaves, and one wades through ferns and reeds. `artery.play` makes bodies of cores, trunks and boulders near walkers.
- `Grass` grows tufts, flowers and broad-leaf `HERB`s: eight blades near the eye, four farther off, one wide one before it fades. `Sphere`s such as players bend it. Blades darken towards the ground.
- One wind moves grass, bushes and trees. Gusts roll over the land in bent fronts, and their way veers with place and time (`wind.blood`). `Grass.wind` and `Plants.wind` say how strong it is, from 0 for a dead calm; a level's `plants` part gives both the same `wind`, so a wood and the meadow before it bend and rest together. Meshes and far pictures bend alike, bushes more than trees.

## Props

- `artery.props` makes things that stand about outdoors: a bridge, fences, dry walls, ruined pillars, crates, barrels, lantern posts, signposts, benches, wells, campfires, cottages, boulders, stone arches, standing stones, cliff outcrops, ruined gates and hollow stumps. There are no files. A `Spec` is a kind, a seed and an age in sixteenths, and the same spec gives the same bits on every machine.
- A prop is built stone by stone and board by board from a few tools in `build.blood`: worn blocks, turned rounds, bent sheets, rods. Each piece gets its own tone, strays a little from true, and more so with age. Dirt near the ground and green on old tops are vertex colours, so they follow the shape and not the picture.
- Boulders, arches, standing stones, cliff outcrops, ruined gates and hollow stumps are carved instead: `sculptures.blood`, `outcrop.blood`, `ruin.blood` and `stump.blood` give each as a distance, and `artery.sdf` makes its mesh. `sculpting.blood` then asks the same distance a little way off for hollows, moss and fading surface layers. Such a shape takes 60 to 165 milliseconds on one core for 31 to 55 thousand triangles, stepped brick by brick.
- Pictures are per surface (timber, stone, masonry, plaster, iron, char, moss), not per prop, and come in five ages. `Paints` keeps them while props are made in a row, so a village paints each once.
- `Maker` goes in steps of measured work, so that props are made between pictures and never in one long one. The largest single step is the shape of a cottage or a bridge, some 15 milliseconds.
- `solids_of` gives boxes and upright cylinders from the same numbers as the shape, or fitted to its distance. It needs no model, so what one stands on is there before what one sees.
- In a level the `prop` part keeps one figure for each spec and finish. The tint is the item's own, so a hundred crates of ten colours are one mesh.

## Shapes by distance

`artery.sdf` makes closed meshes of anything that can say how far a place is from its surface, below zero inside. It is adapted from Bloodshot (MIT, `sdf/LICENSE`).

- Give a type `Field.distance`. `sphere`, `rounded_box` and other plain shapes, `smooth_union`, `smooth_subtract`, `smooth_intersect`, `noise`, `layered` and `warped` are there to build it from.
- `mesh(field, grid)` does it at once. `plan` finds the bricks of eight cells a side that the surface may go through, `Plan.fill` meshes any range of them, and `Plan.join` welds the pieces. The bits do not depend on how the bricks were cut, so work can be spread over pictures or cores (`Program.pieces`), and are the same in the browser. The package starts no threads.
- `Grid.steepness` is the most that the distance changes in a metre. Too low a number leaves holes: test with `Mesh.open_edges` over seeds. An empty brick costs little, so leave room round the shape.
- `.Nets` gives even triangles and is what props use. `.Cubes` gives slivers, but no edge ever has more than two triangles.
- A grid without size, a cell of 0, a distance that is no number, a shape that reaches the grid's edge, or no surface at all is refused with the reason.
- `Mesh.crease` splits corners at sharp edges, and `Mesh.drop_above` drops crumbs that hang in the air.

## Water

`artery.water.Water` holds bodies made from plain data: `Body.sea(level, waves)`, `Body.basin(center, radius, level, waves)`, `Body.river(control, half, flow, waves)` or `Body.river_points`.

- `Waves.sea`, `lake` and `river` make deterministic spectra, and `Waves.of` takes plain `Wave`s: Gerstner waves with deep-water dispersion, whose slopes add to less than one, so the surface never folds.
- `Water.step(seconds)` moves only the clock. `Water.at(x, z)` gives the highest `Found` (height, normal, velocity, body), and `Water.at_time` asks another time. The shader runs the same waves and rapids, so buoyancy and picture agree, but for a mesh too coarse for a wave.
- `Water.new(renderer, gpu, bodies, look, detail)` makes one `.Through`, `.Own` surface that tests depth and traces reflections itself. Waves shorter than two cells of the mesh stay in the normal only. Those too fine for a pixel become roughness, so far water mirrors a wide, higher part of the sky instead of being a flat mirror.
- Where a river falls or races its surface heaves: ridges that stand and lumps that ride down, as `Rapids` says, sized by the river's width and flow. They only lift it, by a slope of at most 0.75, and end before the banks. `Found.normal` holds their slope and the river's fall.
- Caustics, shafts and the glow of the water ask the shadow maps and the clouds how much sun there is. Under a closed sky there are no caustics and no hard glints.
- `Detail` turns refraction, reflection, caustics, foam and fine ripples off. `Look` sets colours, `murk`, roughness, foam, distortion and `shore_depth`, the depth over which shore foam rolls.
- `Water.draws(gpu, out)` adds a draw for each body and, for a sea or basin, a sheet for an eye under the surface.

## Paths, crowds, minds and stores

- **`artery.navigate`** turns triangles and height grids into walked tiles and ways. A `Link` crosses what is not walked.
- **`artery.crowd`** holds walkers on one mesh. Written wishes drive a steering step, and `Gait.carried` lets something else own the motion. Gates are found as walkers meet narrow places, so no game declares doors. `Steer` is reciprocal avoidance; who does not avoid leaves all the room to the other. It first takes walkers round each `SteerPost` near them, which stands still: to the side that turns them least, and to the right of one dead ahead. `artery.play` gives it the solid plants, for the mesh knows nothing of them, and lets a walker arrive beside a plant that stands on its goal. In both, only those whose heights meet mind each other, so floors and bridges keep walkers apart.
- **`artery.mind`**: `Machine`, `Tree`, `Menu`, `Planner` and `Run` take callbacks as arguments and keep their state in numbers, so they save and inspect without a world. `Field` and `Search` query and never own.
- **`artery.store`** reads and writes `std.json.Value` trees, as JSON or tagged binary with checked lengths and depth. A world document carries a version, the `Entities` snapshot and named tables; a `Policy` says whether unknown sections and missing tables are refused. `Patch` states only changed leaves. `Prefabs` merge bases and bake nested `prefab` references.

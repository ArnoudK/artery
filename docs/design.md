# How Artery is put together

The README lists the packages. This says what they owe each other. Read it before adding one.

## Rules for every package

- A package does one thing and takes and returns plain data. It depends on another only for what it calls.
- What only draws may read the world and never changes it. The world moves in fixed steps, from input and its own state alone, with randomness from `artery.world.Dice`. The same steps give the same world, so games can be saved, replayed and played together.
- Nothing slow happens inside a step or a picture: load, compile and allocate ahead, and reuse memory. A frame that repeats the last should allocate nothing.
- Right-handed, Y up, metres, seconds, radians, kilograms. A camera looks along -Z and a figure along +Z. Colours are linear unless named otherwise. Triangles run anticlockwise seen from outside.
- Everything works with several players. Nothing knows of "the" player or "the" camera.

## A frame

`artery.app.Program` is the whole contract with the host. A game's `frame` reads the `Input`, then

1. asks `Clock.advance` how many steps to take, and for each: `Places.begin_step`, then the game, animation events, physics, and `Clock.count`;
2. calls `Places.settle(clock.between())`, poses the figures for the picture, and gathers what to draw;
3. draws through `artery.render.Renderer`, then any interface over it with a pass that keeps `SCREEN`.

`sound` is called apart from frames, for as many samples as the host needs, and fills interleaved
stereo by calling `artery.sound.Mixer.fill`, which allocates nothing. Games read `Mixer.events`
in their steps and clear them after; `Mixer.loudness` and `Mixer.level` read meters. A game makes
its sounds with `artery.sound_files` or `artery.synth` and plays them through `artery.sound`.

Work that is large and can be cut is shared out: `pieces`, `piece` and `join` of `Program`, and the same of `artery.engine.Game`. The host runs the pieces on all cores of a desktop, and one after another in the browser. Engine code starts no threads itself, since Blood keeps traits pure. A piece reads the program and writes to its `Lane` alone, so what comes out is the same for any number of cores; `--cores 1` is there to prove it. Cut by a count of work and never by time. `artery.terrain.Maker` is an example.

Files, saves and messages are asked for through `Output.ask` and arrive in a later `Input`. Code that loads is a state machine that is given arrivals.

## A game on a stage

`artery.engine.Engine<G>` is a `Program` made of a `Game`, and does all of the above in the right order. `demos/fox` is a whole game in one file. A `Stage` holds the standard parts, all open, and joins them by entity: `body`, `walk`, `act`, `sound`, and the tables `props` and `lamps` give an entity what it has, and `end` takes everything away again.

- `want` asks for files. `begin` runs once all of them are there, so nothing else has to wait for anything. What fails gives its reason to `Stage.fail`, and the host shows it.
- `step` moves the world and says what walkers, bodies and motions shall do. They do it right after, in this order: motions, walkers, bodies.
- `draw` sets the cameras and adds to `scene` what the stage does not know of, such as terrain. `pose` has the last word on a figure, for looks and talk. `over` draws the interface.
- `ended` is where a game sweeps its own tables.

A program that cannot go on calls `Requests.fail` with the reason, with or without a stage.

## Levels

A level is a file called `level.json` or ending in `.level.json` that `artery.level` reads and writes: `{"version": 1, "items": [...]}`. An item has an `id` of 16 digits that never changes, a `name`, a `parent` or `null`, `at`, `turn` and `scale` in its parent, and `parts`, an object with one member for each kind of part it has. Every part stands on a line of its own, and the same level always gives the same text, so changes read well in git. Files are named by their path within the project and items by their id, as text.

A `Kind` says what a part holds: its fields, each with a `Form`, a line of help and what a newly added one begins with. The engine describes its kinds and a game adds its own to the same `Kinds`. `Level.faults` checks a level against them, `Level.files` lists what it needs, and an editor draws its fields from them. Every field is always written, and a file with one missing, unknown or out of its bounds is refused. A game reads a part with `Part.read<T>` into a structure that derives `std.Json` and has the same field names; lists of numbers are `Vec<f32>` there.

All changes to an open level go through `Editing.change`, which refuses to leave an item without its parent, keeps the way back, and joins a drag into one step. `take_touched` tells whatever shows the level which items to look at again.

`artery.play` puts a level on a stage. `Set.want` asks for the files items need, `Set.ready` says when no ask waits, `Set.problems` gives faults by item, and `Set.follow` makes the stage match the level for the ids it is given (none for all), leaving other items alone. An item whose file is missing or broken keeps its place with a marker. `Set.draw` adds what is not entities, such as terrain, plants, water and effects. `Set.step` moves path walkers, motion parts and navigation agents in a fixed step, crossing `nav_link` ways found with `artery.navigate`; path walkers and moving agents avoid each other and other walkers with reciprocal avoidance; `Set.navigate(stage, item, goal)` asks an agent to find a path and `Set.navigation(item)` tells whether it is idle, moving, arrived or unreachable. `Set.loading` gives how far the models, figures, painted pictures, terrain layer pictures and plant density maps of a level have loaded, from 0 to 1. Paint pictures may carry normal, roughness and emission maps, and each terrain may carry its own eight layer looks. `OnLevel<G>` wraps a `LevelGame` as an engine `Game`, opening a big level in counted chunks of items with a larger work budget while the game does not step yet, then giving back `Stage.work` for play. The host hands a program its run options through `Input.option`; `Stage.option` keeps them, and `LevelGame.configure` lets a game change its level before any of the level's files are asked for. `Stage.cached_shapes` keeps up to sixteen parsed shape sidecars by file number and version so another outfit on the same body does not parse them again. The game's `draw` runs while it loads and can show `Set.loading`; `Set.step` and `LevelGame.step` begin once it reaches 1.  `Set.entity` and `Set.item` join items to entities, `Set.bounds` gives an item's box in its own space, and `Set.pick` finds what a ray meets first by the real shape of what an item shows. `kinds()` describes every kind the engine knows, and a game adds its own to the same `Kinds`.

## The editor

`artery.editor.Editor<G>` is a program for one game whose kind is `G: artery.engine.Game + std.Storable`.
Its kinds are `artery.play.kinds()`, and a level opens from the project's `project.json` list. It draws
through its own `Stage`, holds the level in `artery.level.Editing`, and offers the parts, tree, history,
files and commands that use it. Play copies the level file onto a second `Stage` of its own, runs `G`
with `Game.want`, `begin`, `step`, `draw` and `over`, and gives back the edited level, camera and
selection untouched on Stop. `Stage.reset` takes back everything a game put on a stage so that another
game can begin on it as on a new one; `Stage.new`, `gather`, `paint`, `move_all`, `sweep` and `pose_all`
let a program drive a stage without `Engine`.

A project is a folder with a `project.json`, read and written by `artery.level.Project`: a version, a
name, the levels and the one that opens first. A folder without one is offered to be made into a
project, and one that cannot be read is refused with its reason. `Requests.folders` lists the folders
of the computer on the desktop, and `Requests.open_project` ends the program and begins it anew on
another folder, so nothing of the old project is left. In the browser that request opens the
browser's own folder chooser.

Files sit behind `editor`'s own `Files` part, reading by path and storing saves, recovery copies, the
project listing and the layout through `Requests`. Recovery copies are kept for each project.

## The world

A game writes its own world: a structure with `Entities`, `Places` and a `Table` for each kind of data. Systems are functions over the tables they need. After despawning, give every table `sweep(entities.gone())`, then call `forget`.

## Drawing

Everything goes through the streams of `artery.gpu`. Writes count for the whole frame, since hosts play them before any pass.

What is not a plain textured mesh is a surface: WGSL with `place` and `surface`, described at `SHARED_WGSL` in `render/shaders.blood`. The renderer makes the shaders for each of its passes from those two, so a surface casts shadows, is lit and gets every later effect without knowing of it. A see-through surface can read the depth and colours of the solid scene behind it, and a surface can sink below its shape or say itself what light does to it. Draw with it by giving the renderer `Draw`s. Group 0 belongs to the renderer, 1 to a surface's material, 2 to its objects, 3 to whatever else it needs. A see-through surface chooses its blend with `blend`: `Over` by default, `Add` for light. `see: .Through` tests the depth of what stands before it unless `tests_depth: false`; then the surface tests `scene_depth` and `scene_place` itself, so its waves and ground meet per pixel on the shape it draws, and it traces its own reflections from its surface rather than reading the solid scene's screen mirror. Keep to 4 groups and the other limits that every WebGPU browser has. The renderer takes 2 storage buffers, 7 textures and 3 samplers of the fragment stage, which leaves a surface 6, 9 and 13; all 8 storage buffers of the vertex stage are free.

`Toon` is a checked look for meshes and figures: `Material.toon` and `Figures.set_toon` select it. It lights surfaces in flat bands with a shade tint, a flat highlight and a rim from the same sun, lamps, shadows and sky as the rest of the scene. `Toon` also carries ink: after the solid picture, toon objects are drawn once more into a small texture with their ink colour and width, and one screen pass adds ink round silhouettes and thinner inner lines at folds and overlaps from the scene's depth and normals; inner lines fade on fine forms and near outlines. It runs before time smoothing and after the solid depth, so holes, skinning, morphs and cloth over a body follow what was drawn. Without a toon surface no ink pass is made.

A surface starts from `new_placed` and `new_surface` and sets what it knows. One that moves sets `before` to where the point was in the last picture; without it, smoothing over time smears what moves. `light` runs once for the sun and each lamp that reaches the pixel, so it holds no loops of its own.

A `Scene` holds what there is: things, draws, lamps, decals, mirrors, a grid of light probes, lines and the light. `Renderer.paint` draws it in any number of `Picture`s: parts of the screen, or canvases that surfaces show. Pictures are drawn in their order, and each keeps its place in the list, since what one remembers from the last frame belongs to that place. A canvas seen in its own picture shows the picture before.

- Light is in real units: lamps in lumens, falling light in kilolux, shining light in kilonits. `Light.at` gives a sky and sun that agree with them, and `Look.exposure` brings all of it to the screen. Numbers of one's own work too, as long as the sun, sky and lamps agree.
- Shadows of lamps are kept until something moves in their reach. A `Draw` that looks the same as last time says `still`, or it has the lamps round it drawn again in every picture.
- `Thing.id` tells things apart when the list changes. Without ids, what moves up the list seems to jump.
- `Quality` says how much work goes into a picture and `Look` what film and lens make of it. What is off costs nothing. Changing the quality may make shaders anew, so do it in a menu.
- Text and interfaces go over the pictures, in a pass that keeps `SCREEN`.

## Models and figures

`artery.assets.Assets` turns paths into models, pictures and texts. Ask with `model(ask, path)` and keep the id; a path asked for twice is loaded once. Give `Assets.step` the frame's arrivals and a budget of work in every frame, and look at `model_state`: it is waiting, ready, or failed with a reason. Nothing stands in for what failed.

`artery.figure.Figures.add` takes a model and gives a figure at once. Its instances may be made, moved and posed from then on, and are drawn once `load`, called in every frame with a budget, has put the figure on the GPU. In a frame:

1. `move_to`, `pose` and `morph` for what changed. A pose is one `artery.world.Pose` for each node of the model, as animation makes it. Morph weights lie side by side, for each node with a mesh in the order of nodes, and in it for each morph of the mesh. What jumps rather than moves is told by `jump_to`, so that it leaves no streak.
2. `settle`, once: it works out where every joint and part is, and keeps where they were in the last picture.
3. `draws` for each camera, and what it adds goes to `Renderer.draw`.

An error in a simpler level of a part is kept under `detail` pixels.

GlTF material `extras` choose a figure's finish: hair, skin, eye parts or named cloth; wrong names and missing required maps are faults. Models may carry `_DETAIL`, four values per vertex kept through splits, dressing, baking and detail levels; hair uses its length, lock number and depth, and skin its thickness plus optional regional gloss, redness and pore/freckle masks. Skin reads regional gloss from `metallicRoughnessTexture` or `_DETAIL.y`, and `Figures.set_skin` leads per-instance `redness`, `shine`, `pores` and `freckles` amounts. Opaque and masked hair parts without `_DETAIL` are faults; blended shadow cards shade as short fibres.

## Animation

A `Rig` is built once from clips and a `RigSpec`, and shared. Each figure owns a `Motion`, the whole state of its animation, and is moved in two halves:

- **In a step**: set the parameters, then call `Motion.step`. It decides which states change, passes time, and leaves `events` and `stride`: what happened, once each, and how far the clips carry the figure. Only these may touch the world. Physics may cut a `stride` short, and what it allows is what moves the figure.
- **For a picture**: `Poser.pose` with `Clock.between` reads the `Motion` and changes nothing, so that a figure can be drawn at any rate, or not at all. What works on the finished pose follows, in this order: `Look.aim`, `Look.turn_eyes` (eyes are on the target within a tenth of a second and stay on it while the head follows; `Gaze.glance` is what the head leaves to them, and `Look.lower_lids` lets the lids go along), `Talk.say`, `Feet.plant`, `Skeleton.reach` for hands, `Springs.swing`, `Skeleton.to_model`. Looks, feet, talk and springs remember the last picture and are given the seconds since it. They are for the eye alone: a rule of the game never reads them.

A step that needs a joint, as for a hit or a footprint, calls `Poser.pose` with `between` 1.

Poses are one `artery.world.Pose` for each node of the model, relative to its parent. To aim a weapon up, down and aside, put a 2D space of additive clips in an adding layer, or give `Skeleton.gaze` the hand as its eye.

## Playing together

`artery.net` is pure bytes and time: `Sim` is a game's shared rules (join, leave, one fixed `step`, `view`, `restore`), and `Server<W: Sim>` and `Client<W: Sim>` never touch a socket or clock. A host opens, feeds bytes and the monotonic time, sends `take_out` packets, and asks `Client.wants_connect`/`wants_close`. Snapshots quantise places and speeds to 1/256 (error at most 0.0034), turns as smallest-three quaternion components at ten bits (error at most 0.004 rad), and inputs to 1/256; game data crosses as `std.json.Value` trees through `artery.store`. The server filters each client by distance from its own thing, sends differences against the view that client last confirmed, and caps every snapshot at `ServerConfig.budget` bytes, keeping unset changes for later. Inputs are buffered only a limited number of ticks ahead; an unread outbox cuts off a slow client with a reason. Seats survive a lost line for `reconnect_ns` and resume by token. Clients predict by restoring the last authoritative view and replaying unconfirmed inputs, fade corrections over `smooth_seconds`, and show other things between two snapshots `interp_snapshots` intervals in the past. Welcome answers Hello, so its round trip measures the clock offset and input lead before the first prediction; later `Ping`/`Pong` samples keep the best recent round trip. `Server.past(tick)` keeps recent views for hits. `Link<W>` connects a `Client` to a host through only `Input` and `Output.ask` (connect, send, hang up, messages and connection news), and `Host<W>` wraps a `Server` with the WebSocket handshake, masked frames, fragmentation, ping/pong and bounded buffering, so a server program's main only moves socket bytes and time.

## Flat drawing and interfaces

`artery.paint` draws sRGB colours, rounded boxes, borders, gradients, shadows, patterns, rings, lines, filled and stroked paths, pictures in an atlas, nine-slices, sprite sheets, tile maps and text glyphs as one storage buffer and one draw call over `SCREEN`. `Painter.begin` opens a frame in units where one unit is `scale` pixels; `Painter.finish(gpu, scene)` keeps `SCREEN` and blurs `scene` when a panel asks for it. The scene is the finished picture as a texture, for example from a canvas that `Renderer.paint` drew. Glyph outlines are exact quadratic curves evaluated on the GPU and cached by font and glyph within a frame's budget. `Style.ink` is packed RGBA8 sRGB. A `Panel` made by `Painter.panel` puts the same painter on a quad in the world through a `Draw` in `Scene.draws` with flat lighting, so it is sorted and occluded with the scene.

`artery.ui.Ui` owns a painter and its fonts. A frame calls `begin(input)`, draws widgets in order, then `finish(out, scene)`, where `scene` is the scene texture for blur, which sends clipboard, typing and cursor requests and draws any popped-up list over everything. Coordinates are units from `Input.density`, the theme's scale and `Ui.access`; `Input` pointer positions are pixels and get divided by that scale. `Ui.theme` is plain data and may change any frame; `Ui.access` sets interface scale, contrast, reduced motion and colour vision. Every widget records a hit box for the next frame; keyboard and up to four pads keep separate focuses and move them spatially. Text layouts and keyed state are reused, so a frame that repeats the last makes no new allocation.

`artery.tools` builds on `Ui`: `Overlay` samples frame times and named counters, `Console` keeps a command line with history, built-ins and a log, and `Inspector` edits any `Inspected` structure by field number, calling back to read and write numbers, colours, choices and vectors.

## Programs

A program that shows a package working lives in `demos/<name>`: the program itself, with `desktop` and `web` packages of a few lines beside it, as in `first_light`. Its files go in `demos/<name>/assets`.

## Effects

`artery.fx.Sim` is the whole particle state, kept apart from drawing. It is seeded once and moves only in
fixed steps: `Sim.step(dt)` spawns from emitters, moves every particle by curves, forces and fields,
resolves colliders and reports what happened in `events` as Born, Hit and Died. The same seed, specs
and steps give the same bits on desktop and the browser, and `Sim.state_hash` hashes all state that
affects the future for replay checks.

An emitter is `EmitterSpec` data: a `Look` (sprite cell and sheet, life, `Curve`s for size, turning and
velocity, colour `Ramp`, stretch, `Kind`, `Tail`, bounce, stick, level, flutter), a `Shape` (point, sphere, box, cone, ring or a
triangle surface added with `Sim.add_surface`), direction and spread as the cosine of its half-angle,
rate, initial burst, duration, `Forces` (gravity, wind, drag, turbulence) and LOD near and far. `Sim.add`
takes the spec where the emitter stands and `Sim.place`, `Sim.set_at`, `Sim.set_rate`, `Sim.burst`,
`Sim.stop` and `Sim.remove` drive it from the game. An emitter's `max_particles` bounds its own live particles; `world_space` particles stay in the world while others follow the emitter as it moves and turns; a `seed` gives an emitter its own deterministic stream instead of the shared simulation stream. `Sim.add_collider` takes planes, spheres and boxes;
`add_vortex` and `add_attractor` add fields that act on every particle. `cap` is the hard array bound and
`max_alive` the budget; `dropped` counts births refused. `Sim.look_from` turns on LOD by distance. `Sim.snapshot` writes
all state as words and `Sim.restore` refuses anything that is not a whole, valid snapshot. A steady
step allocates nothing. `fire`, `fire_glow`, `smoke`, `sparks`, `embers`, `explosion`, `explosion_sparks`,
`explosion_smoke`, `shockwave`, `dust`, `magic`, `rain`, `rain_splash`, `ripple`, `snow`, `splash`, `spray`, `mist`,
`motes`, `leaves`, `spores`, `fireflies` and `wisps` are ready specs.

A `Look`'s `Kind` says how it meets light. `Flat` shows its colour whatever the light, `Glow` adds light, `Lit` takes
the sun, the lamps, the sky and shadows, and `Flame` gives off light and partly hides what is behind it. Smoke puffs
hold relief and thickness in place of colour, so light falls on their near side and shines through their thin parts.
All sprites and ribbons fade out where they come near solid things and near the eye, and are never drawn thinner than
a pixel and a half: they pale instead. A `Tail` makes each particle leave a tapering streak that outlives it; tails are
part of the simulation, so they are in its hash and its snapshot.

`artery.fx.Trails` holds camera-facing ribbons apart from the simulation: `add` a `TrailStyle`,
`step(dt)` to age, `emit(id, point)` to record a point, `beam` for a straight one and `arc` for a
seeded jagged lightning stroke. `Trails.snapshot` and `Trails.restore` keep them in saved games.
`artery.fx.Display` puts the procedural atlas and the five instanced
surfaces on the GPU while loading, and `Display.show(gpu, sim, trails, scene.draws)` writes the buffers
and adds at most five draws: flat, glowing and lit or burning sprites, soft and additive ribbons. It builds every
particle and trail segment into those few draws, and clearing and rebuilding the same frame allocates
nothing. The display only reads `Sim`, `Trails` and `Renderer`; no particle code touches paint, UI or the
GPU stream.

## Changing files while a program runs

The host can list, write, move and remove a program's project files through `Requests.list`,
`Requests.write_file`, `Requests.move_file` and `Requests.remove_file`; each answer comes in
`Input.files` under its request number as a status byte (0 good, 1 refused) and UTF-8 text, with
listings as JSON entries (`mode`, then `name`, `path`, `folder`, `size`, `changed` per entry).
Paths stay inside the project folder, links and `..` are refused, and a write is whole or not at
all: a file beside it, synced, then renamed. Overwriting a file that changed since it was read is
refused unless forced; its fingerprint is `artery.app.content_mark`. Desktop allows these requests
only with `--edit` beside `--assets`. A browser with File System Access uses a folder the player
picked, kept for the next visit; otherwise the project lives in the page's private store, with a
zip taken in or given out, and says so in the editor.

A live program asks its host to watch files with `Requests.watch(request, path)`, using the number `Requests.read` gave for a file. When one changes, disappears or comes back, the host puts `request` in `Input.changed`. Watching is off unless asked for, and hosts ignore it while recording, replaying or taking a `--shot`. On the desktop it uses inotify; in the browser `helper.js` asks with `HEAD` about each watched path, which any static file server answers.

`Assets.watch(ask, on)` turns watching on for all its files, and `Assets.changes(input.changed, ask)` starts loading each changed wanted file again. The old value stays in place and its id does not change while the new one loads; `Assets.look_*` still gives the old one and its state stays `Ready`. When the new one is whole it takes the slot and `model_version` or its siblings rises. A failed load leaves the old one and gives its reason in `Assets.problems`; a file that never loaded fails in `Assets.failures`. Models on the GPU follow through `Figures.reload`, which keeps the figure and its instances while the old model stays drawn until the new one is whole. A picture follows through `Painter.replace_picture`, a font through `Fonts.replace` (whose version clears cached glyphs and layouts), and a sound file through `Mixer.set_file`, all under the same ids.

`Material` carries optional `shader_code` with up to four colours, eight numbers and four textures of its own, bound in group 1 for own surface shaders. Models, figures and appearance parts give own shaders per material name; an own shader may declare `fn bend(p: Placed, props: ShaderProps) -> vec3f` to move vertices in every pass, and reads `shader_time()`, `shader_wind()`, `shader_depth(p)` and `p.world`; its properties come from the file's declarations and the inspector edits exactly them. A figure own shader uses an own look layout with five standard maps (no occlusion map) and four shader textures to stay within WebGPU's 16 textures per stage. `Figures.check_own` compiles a preflight surface under `Stream`'s check so the last good shader stays until the host accepts a replacement. `Renderer.add_surface_checked(gpu, spec)` and `Renderer.replace_shader(gpu, surface, code)` build all the pipelines of a surface under a stream check; an added surface draws nothing and a replaced one keeps the old shader until the host answers. `Renderer.shader_report(gpu, request, why)` takes the answer from `Input.gpu_reports`: an empty reason accepts the new shaders and frees the old ones, and any other refuses them and records the reason with lines counted in the surface's own code. `Renderer.material_ready`, `material_refused` and `material_request` tell paint what a material's check came to. A checked shader joins `Stream.check_begin(request, line)` and `Stream.check_end(request)`; the host reports errors with their line instead of ending the program, mapping lines before `line` to line 1, using an error scope on wgpu and compilation info on WebGPU. The renderer's own `add_surface` shaders stay unchecked, so a broken built-in shader still ends the program with its reason.

`Stage.reload` is the one switch for a game on a stage: it watches its assets, reloads cast models in place with their fit, takes shader reports into its renderer, and `Stage.reasons` lists what is wrong for `artery.tools.Reasons` to draw over the picture.


## Terrain

`artery.terrain` holds ground as tiles of a world square, each with a `Key` of level and place. `Ground.tend` takes any number of eyes and lists what is missing, coarse first, letting go of far tiles; a child only lives beside its three siblings. `Ground.give` takes a finished tile from a `Maker` (a generated `Country`) or from `Files`, which reads the compact tile files and the raw and PNG `HeightMap` imports. Changed tiles keep a new `version`; edits made by brushes, paths and pits stay in the ground while a tile is away.

Level 0 is the truth: `Ground.height`, `spot`, `masks` and `ray` answer from it, and `Ground.grid` gives heights and holes as plain columns for physics. Drawing uses `Terrain`: call `Terrain.new` while loading, `Terrain.update` each frame after `Ground.tend` and feeding the maker or files, then `Terrain.draws` for leaf tiles. Snow, wetness and sea level are fields on `Terrain`. The vertex shader morphs each tile's grid towards its parent's spacing as it goes away, and holes open where a sample's lowest bit says so. `Country` grows branching mountain belts and spurs, then erosion, deeper branching gullies, bowls and crags shape summits, faces and ridges as a plain function of place on top of its height grid. The shader blends eight tiling layer looks and lays finer pictures of a metre or two on them near the eye: turf, litter, gravel, sand and broken rock, stamped and made while loading. They are filtered along the view, so that ground stays clear from low down, and their heights decide which of two layers shows where they meet. Layers that a terrain brings pictures for keep those as they are. The rest is massive rock broken by joints and inclined beds that appear only in patches, dark streaks and moss where they hold, and snow that gathers in hollows and on shelves, lies ragged on its line and slides off cliffs.

## Scatter

`artery.scatter.Rule` says which kind of plant or stone grows, on which layers and bands of slope, height, flow and curvature, how densely, how far apart, in which clusters and by what density map. `gather` over a rectangle gives the same `Plant`s wherever it is asked, in world-anchored cells, so chunks agree. `Grass` grows tufts of thin translucent blades, flowers and low broad-leaf `HERB`s. It stands high or low by the patch, and is lush or dry where the ground under it is, by one noise that both share. A tuft has eight blades near the eye, four farther off, and folds into one wide blade before it fades. Gusts roll over the field and show pale undersides as they pass, and `Sphere`s such as players bend it aside; `Plants` draws trees, bushes, ferns, reeds, logs and stones from meshes that are grown while loading. Each plant picks its own level by how many of its own sizes away it stands: a close mesh, a middle one, then a flat picture. Neighbouring levels share out the samples of a pixel between them, so that one goes over into the next without a jump. The middle mesh casts the shadow of the close one too, and the picture casts it farther off. A chunk is drawn in sixteen squares so that near meshes are not asked of far plants.

A trunk is one tube that begins under the ground, spreads at its foot and has roots that crawl into the earth; limbs leave it by height, bend to the light and stop where the crown ends, and carry branches with twigs of leaves. Bark is made in the shader from noise that closes round the trunk: furrows and cracked plates, birch skin with bars, silver dead wood, with moss at the foot. Leaves are cut from one picture of sixteen sprigs. A crown is lit as one round thing, darker at its heart, and leaves let the sun through towards the eye. Trunks bend, limbs swing and leaves flutter in gusts that cross the land. Stones are cut by broken planes; the shader adds smaller broken faces, pits, cracks and beds, moss and lichen where they face the sky, and damp at the foot.

The far picture of a plant is one of eight, four from the level and four from half way up the sky. Each keeps colour, normals and how open the plant lies, so that the sun lights it as it lights the mesh. Species are 0 oak, 1 pine, 2 birch, 3 a leafy bush, 4 a tundra shrub, 5 and 12 to 14 boulders, 6 a crag, 7 a snowy pine, 8 a dead tree, 9 a dwarf birch, 10 a fern, 11 crystals, 15 a fallen log (its size is its length), 16 a stump and 17 reeds.


## Water

`artery.water.Water` holds bodies made from plain data: `Body.sea(level, waves)`, `Body.basin(center, radius, level, waves)`, `Body.river(control, half, flow, waves)` or `Body.river_points`. `Waves.sea`, `Waves.lake` and `Waves.river` make deterministic spectra, and `Waves.of` takes plain `Wave`s. A wave is a Gerstner wave with deep-water dispersion, and a set's slopes add to less than one so the surface never folds over. `Water.step(seconds)` moves only the clock; `Water.at(x, z)` gives the highest `Found` (height, normal, velocity and body) at the water's time, and `Water.at_time` asks another time. The shader runs the same waves from the body uniform, so buoyancy and pictures agree.

`Water.new(renderer, gpu, bodies, look, detail)` creates one `.Through`, `.Own` surface. Its meshes carry the Gerstner waves their cells can resolve, with fine cells near the eye and coarse ones to the horizon; waves shorter than two cells fade out of the shape and stay in the normal. Every pixel evaluates the same waves at their rest place, bends what is behind (refracting it by real depth), tints it by depth and `murk`, reflects sky and probes through `standard_ambient`, and traces the solid scene in its own mirror against `scene_depth` from the wave's displaced surface, sampling `scene_color`. It draws foam lines that roll in by water depth, break on crests and streak along a river's flow. It tests the solid scene's depth itself per pixel on the displaced surface, so the drawn shape and `Water.at` agree and shore edges have no mesh spikes. `Detail` turns refraction, reflection, caustics, foam and fine ripples off; `Look` sets colours, murk, roughness, foam and distortion, and `shore_depth` is the water depth over which shore foam rolls. `Water.draws(gpu, out)` writes the look and adds a draw for each body and, for a sea or basin, a sheet that filters the solid scene when the eye is under its surface.

## Paths, crowds, minds and stores

`artery.navigate` turns triangles and height grids into walked tiles and ways; a `Link` crosses what is not walked. `artery.crowd` holds walkers on one mesh: its written wishes drive a steering step and `Gait.carried` lets something else own the motion. Gates are found by the crowd as walkers meet narrow places, so no game declares doors. `artery.crowd.Steer` is reciprocal collision avoidance on the ground plane: each avoiding walker takes the velocity nearest its preferred one that stays clear of neighbours within a horizon, while walkers that do not avoid leave all the room to the other; `artery.play` uses it to steer moving path walkers and navigation agents around one another and around all other walkers.

`artery.mind` is plain data stepped by the game: `Machine`, `Tree`, `Menu`, `Planner` and `Run` take their callbacks as arguments and keep their state in numbers. They save and inspect without a world. `Field` and `Search` are the same for histories: query, never own.

`artery.store` reads and writes `std.json.Value` trees; a game's types only derive `std.Json` (and `std.Json` decides unknown and missing fields for that type). A world document carries a version, the `Entities` snapshot, and named tables; a `Policy` says whether unknown sections and missing tables are refused or passed over. Binary form is tagged length-prefixed values with checked lengths and depth; text is JSON. `Patch` states only changed leaves, and `Prefabs` merge bases and bake nested `prefab` references.

## Characters

`artery.appearance` reads `.character.json` files: bodies, slots with the parts that fit each body, controls and bounds, presets, colours and the materials and slots they reach, colour links where an unpinned colour follows another, marks, and soft stacks. `CharacterFile.resolve` turns pins and a seeded stream per named choice into a `Look` (body, height, pieces, weights, soft stacks, colours, materials and marks), so adding a slot leaves other rolls alone. `Look.text` saves a resolved look as version 1 JSON text with every float as eight hex digits of its bits, and `Look.read` checks and restores it bit for bit. `artery.play`'s `appearance` kind resolves it into a figure part and faults unknown or misfitting pins on the `appearance` part. Colours replace a material's colour per instance in `artery.figure` (textures and vertex colours still vary it), reached by material name on all slots or on named slots so garments that share a material name colour apart, on nodes named `.L` or `.R` so sides such as the eyes colour apart, and as second hair layers for tips, roots and streaks, measured in metres from the scalp and combined in one material; `Figures.set_materials_for_slots_where` carries that slot, colour, side and hair layer. Marks are composed into a material overlay, with adjustable marks warped over the baked rest surface in metres and radians; an unpinned adjustable mark rolls its adjustment by mark id. Only colour changes need no new bake, a reloaded model keeps them by material name and slot, and geometry changes build a new bake while the old figure keeps standing and its clip runs. `artery.creator` is the reusable creator panel over one character file, pins and resolved look: its state is only search, active group, view frame and open custom rows, and it hands back plain `Action`s, while `applied` and `diced` turn them into pins. The editor or a game owns undo, storage and camera framing.

`artery.character.Character` holds a body model's pose and shape rules and any garments dressed onto it: `Character.new(body)`, `Character.dress(c, garment, tuck_keys)`, `Character.shapes(c, mesh_base, Shapes)`, `Character.set_stacks`, `Character.set_key` and `Character.look_key`. `Character.pose` applies shape-driven joints, then driven helper bones, then correctives to model poses and morph weights, in that order. `Character.play` samples a model clip and calls `pose`. `Character.bake` returns a `Baking` that is stepped with a work budget on the calling thread and taken as a model with shapes baked in and any `Character.set_marks` overlays composed into material images. A Tuck key set by `Character.dress` applies only to mesh groups below that garment, never to the garment itself.

`Character.bounce(c)` builds the swinging joints and capsules of a character from its extras. After a figure's poses are animated and posed, call `Bounce.swing(b, poses, place, seconds)` for that picture; it turns the swinging joints in model space before `Skeleton.to_model` and leaves the world alone. `Bounce.rest` resets it. `artery.play` does this for every dressed figure of a level. `Part.source_vertices` in a model part maps each split vertex to its original glTF vertex so `.shapes` files reach every copy after normals and tangents split vertices. `docs/characters.md` is the guide for model makers.

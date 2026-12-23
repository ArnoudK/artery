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

`sound` is called apart from frames, for as many samples as the host needs.

Files, saves and messages are asked for through `Output.ask` and arrive in a later `Input`. Code that loads is a state machine that is given arrivals.

## The world

A game writes its own world: a structure with `Entities`, `Places` and a `Table` for each kind of data. Systems are functions over the tables they need. After despawning, give every table `sweep(entities.gone())`, then call `forget`.

## Drawing

Everything goes through the streams of `artery.gpu`. Writes count for the whole frame, since hosts play them before any pass.

What is not a plain textured mesh is a surface: WGSL with `place` and `surface`, described at `SHARED_WGSL` in `render/shaders.blood`. The renderer makes the shaders for each of its passes from those two, so a surface casts shadows, is lit and gets every later effect without knowing of it. A see-through surface can read the depth and colours of the solid scene behind it, and a surface can sink below its shape or say itself what light does to it. Draw with it by giving the renderer `Draw`s. Group 0 belongs to the renderer, 1 to a surface's material, 2 to its objects, 3 to whatever else it needs. Keep to 4 groups, 8 storage buffers a stage, and the other limits that every WebGPU browser has.

## Models and figures

`artery.assets.Assets` turns paths into models, pictures and texts. Ask with `model(ask, path)` and keep the id; a path asked for twice is loaded once. Give `Assets.step` the frame's arrivals and a budget of work in every frame, and look at `model_state`: it is waiting, ready, or failed with a reason. Nothing stands in for what failed.

`artery.figure.Figures.add` takes a model and gives a figure at once. Its instances may be made, moved and posed from then on, and are drawn once `load`, called in every frame with a budget, has put the figure on the GPU. In a frame:

1. `move_to`, `pose` and `morph` for what changed. A pose is one `artery.world.Pose` for each node of the model, as animation makes it. Morph weights lie side by side, for each node with a mesh in the order of nodes, and in it for each morph of the mesh. What jumps rather than moves is told by `jump_to`, so that it leaves no streak.
2. `settle`, once: it works out where every joint and part is, and keeps where they were in the last picture.
3. `draws` for each camera, and what it adds goes to `Renderer.draw`.

An error in a simpler level of a part is kept under `detail` pixels.

## Animation

A `Rig` is built once from clips and a `RigSpec`, and shared. Each figure owns a `Motion`, the whole state of its animation, and is moved in two halves:

- **In a step**: set the parameters, then call `Motion.step`. It decides which states change, passes time, and leaves `events` and `stride`: what happened, once each, and how far the clips carry the figure. Only these may touch the world. Physics may cut a `stride` short, and what it allows is what moves the figure.
- **For a picture**: `Poser.pose` with `Clock.between` reads the `Motion` and changes nothing, so that a figure can be drawn at any rate, or not at all. What works on the finished pose follows, in this order: `Look.aim`, `Talk.say`, `Feet.plant`, `Skeleton.reach` for hands, `Springs.swing`, `Skeleton.to_model`. Looks, feet, talk and springs remember the last picture and are given the seconds since it. They are for the eye alone: a rule of the game never reads them.

A step that needs a joint, as for a hit or a footprint, calls `Poser.pose` with `between` 1.

Poses are one `artery.world.Pose` for each node of the model, relative to its parent. To aim a weapon up, down and aside, put a 2D space of additive clips in an adding layer, or give `Skeleton.gaze` the hand as its eye.

## Programs

A program that shows a package working lives in `demos/<name>`: the program itself, with `desktop` and `web` packages of a few lines beside it, as in `first_light`. Its files go in `demos/<name>/assets`.

# Levels

A level is a file called `level.json` or ending in `.level.json` that `artery.level` reads and writes: `{"version": 1, "items": [...]}`. An item has an `id` of 16 hex digits that never changes, a `name`, a `parent` or `null`, `at` (metres), `turn` (a unit quaternion `x y z w`), `scale` and `parts`, an object with one member for each kind of part it has. Every part stands on a line of its own, so changes read well in git. Files are named by their path within the project. A missing, unknown or out-of-range field is refused. A file field may be empty, meaning none is chosen yet; then `Set.problems` says `no model chosen` and the item shows a marker.

All lengths are metres, times are seconds, masses are kilograms, angles are radians, and colours are linear light unless a field says otherwise. Axes are right-handed, Y is up, a camera looks along -Z and a figure looks along +Z. The engine only uses real units: lamps in lumens, the sun in lux (stored in kilolux in pictures), light given off in kilonits.

The kinds below are `kinds()` in `artery.play`. A game adds its own to the same `artery.level.Kinds`.

## surroundings

Sky, time of day, fog, exposure and film of the scene. One surroundings part sets the scene's light; with `sky` = `air` the sky follows the air and time, with `fade` it fades between `zenith`, `horizon` and `ground`.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `sky` | `fade` or `air` | | faded colours or real atmosphere |
| `hour` | 0 to 24 | h | hour of the day at the start |
| `day` | 0 to 365 | d | day of the year |
| `latitude` | -90 to 90 | deg | latitude on earth |
| `day_length` | number | s | real seconds for a whole day; 0 keeps the time still |
| `zenith`, `horizon`, `ground` | colours | linear | sky overhead, at the horizon, and light from the ground, for `fade` |
| `dust` | number | | dust and mist; 1 clear, 5 hazy |
| `clouds`, `cloud_depth` | 0 to 1 | | share of the sky under clouds and their thickness |
| `cloud_height` | number | km | height of the clouds |
| `wind` | number | m/s | speed clouds drift |
| `stars` | number | | brightness of stars |
| `haze` | number | | light a metre of fog takes away |
| `fog_fall`, `fog_base` | number | | how fog thins with height and where it is thickest |
| `fog_glow` | 0 to 0.95 | | how strongly the sun lights the fog |
| `shafts` | number | | strength of sun shafts in fog |
| `exposure`, `contrast`, `saturation` | number | | film exposure, contrast and colour strength |
| `film` | `agx`, `aces`, `neutral` or `none` | | tone mapping |
| `auto_exposure` | true/false | | let the lens find its own exposure |
| `glow` | number | | share of light spread around bright things |
| `mood` | preset name or `custom` | | last ready-made mood chosen in the editor: `clear_noon`, `golden_hour`, `overcast`, `blue_hour`, `lamp_night` or `fog` |
| `white`, `lift`, `gamma`, `gain` | colours | linear | white point, shadow lift, curve and highlight gain of the film |
| `grade` | `none`, `warm`, `cool`, `soft`, `faded` or `dusk` | | ready-made grade table shown on the finished picture |
| `grade_share` | 0 to 1 | | share of the grade table |
| `vignette`, `grain`, `sharpness` | number | | corner darkening, film grain and sharpening of the picture |

The ready-made moods are settings of this part, not a switch: choosing one in the editor fills every field above, and each field can be changed afterwards. `mood` records the last one chosen. All the lights and film are tuned so a face in each mood keeps its shape and colour; the grade tables stay gentle on mid-tones. A mood's `exposure` keeps night darker than day, and fog fades what is seen and the sky behind it into the fog's own light. `shafts` scales sunlight in the fog and `fog_glow` bends it forward around that light; the fog's cells set how finely openings and trees cut the shafts.

## light_grid

With no `light_grid`, the first camera gets a local grid of 4 × 3 × 4 probes when there is a floor and a ceiling within eight metres above and below it. The engine checks drawn shapes and models along the world axes. Where a side is open, the box reaches three metres from the eye. The fit stays put during small movements and is checked again after a metre of travel or edits to the level. It warms up while the level opens. To cover an open courtyard, a tall hall or several rooms with one fixed grid, place one by hand.

One authored `light_grid` takes precedence. It can gather light from nearby walls, floors and objects as the sun and lamps change. Put its centre in the room or street. The probes follow the item's position and run along the world axes regardless of its rotation or scale. The outer probes are the centres of the outer cells: leave them half a spacing inside the walls and the bottom row half a spacing above the floor, so walls and the floor still receive the grid's full light and it fades to the sky only beyond them. Probes that fall inside a solid shape, ball, cylinder, capsule or cone are left out so they neither darken the room nor leak light through it. The editor's Tools › Add Light Grid fits one around the selected items or solid things near the view, counts the probes inside solid things, and refuses a fit with no probe in open air.

For a room five metres across, three high and five deep, put `"light_grid":{"spacing":1,"across":5,"high":3,"deep":5}` at its centre. Outside the box the light fades back to the sky. A few probes update each picture, so a large box takes longer to follow a change. The editor shows this light with Level light on.

## environment_volume

A local volume that blends its light, exposure and fog inward from its boundary. Volumes are applied in ascending `priority`; a camera inside several takes each in turn. `shape` is `box` with full `size` or `sphere` with `radius`, in the item's space. `blend_distance` is metres inward over which its weight fades from 0 to 1 (0 is abrupt).

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `shape` | `box` or `sphere` | | the form of the volume |
| `size` | 3 numbers | m | full box size |
| `radius` | number | m | ball radius |
| `blend_distance` | number | m | distance inward over which it blends in |
| `priority` | whole | | higher priority volumes blend after lower ones |
| `sun_scale` | 0 to 1 | | share of sunlight inside |
| `sky_visibility` | 0 to 1 | | share of sky and ambient light inside |
| `ambient_color` | 4 numbers | linear | tint of local ambient light |
| `ambient_brightness` | number | | local ambient brightness; 18 is the default volume's neutral |
| `exposure` | number | × | exposure multiplier inside; 1 unchanged |
| `fog` | true/false | | whether local fog applies |
| `fog_end` | number | m | the distance at which local fog hides nearly everything |

## camera

A camera looking along the item's -Z, at the item's origin. The first camera or follow of a level fills picture 0.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `fov` | number | rad | field of view from top to bottom |
| `near` | number | m | nearest distance it sees |

## follow

A camera that follows another item and stays out of walls. The camera sits `distance` metres behind at `pitch` above the target's pivot and looks at it.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `target` | item id or `null` | | the item it follows; `null` follows its own item |
| `distance` | number | m | metres behind the target |
| `min_distance`, `max_distance` | number | m | closest and farthest it goes |
| `pivot` | number | m | height above the target's origin that it looks at |
| `turn` | number | rad | angle round the target; 0 looks from +Z |
| `pitch` | number | rad | angle above the ground |
| `fov` | number | rad | field of view from top to bottom |
| `smoothing` | number | s | how quickly it returns after a wall; 0 at once |

## shape

Simple geometry, in the item's own space.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `form` | one of `block`, `ball`, `cylinder`, `capsule`, `cone`, `plane` | | the form |
| `size` | 3 numbers | m | full size: `block` x y z; `ball` x y z diameters; `cylinder`, `capsule` and `cone` x diameter and y height (z repeats x); `plane` x by z, facing +Y |

## paint

The surface of the item's shapes.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `color` | colour | linear | reflectance |
| `roughness` | 0 to 1 | | 0 is a mirror, 1 is chalk |
| `metal` | 0 to 1 | | 1 is metal |
| `emission` | colour | kilonits | light given off |
| `alpha` | 0 to 1 | | opacity |
| `double_sided` | true/false | | draw both sides |
| `texture` | picture path | sRGB | colour painted over the surface; empty uses `color` alone |
| `normal_map` | picture path | tangent space | normal directions where R and G are X and Y; empty is flat |
| `roughness_map` | picture path | 0 to 1 | red scales `roughness` and green scales `metal`; empty leaves both as set |
| `emission_map` | picture path | linear | RGB scales `emission`; empty is white |

A folded `Finish` group on both `paint` and `model` also exposes the rest of the standard surface (`later` fields, so existing levels may leave them out): `coat` and `coat_roughness`, `sheen` and `sheen_roughness`, `stretch`, `thin`, `soft`, `glass`, `bending`, `thickness`, `murk` and `unlit`. Any `glass` above 0 draws through and bends what lies behind it; `unlit` draws flat without sun, lamps or sky.

Pictures repeat over the surface and are resampled to the colour texture's size or the first map's size. The item is not shown until all its pictures and maps have loaded; a broken picture is reported on `paint` and shows a marker.

A `paint` may name its own `shader` file and set values for the properties that file declares in `shader_properties`. Models, figures and appearance parts give own shaders in `shaders`, one entry per material name (`material`), each with its `shader` file and `shader_properties`. The file is WGSL with property comments and one `surface` function:

```wgsl
// property tint: color = (1.0, 0.45, 0.15, 1.0)
// property glow: float = 1.6 range(0.0, 10.0)
// property pattern: texture = "checker.png"
fn surface(p: Placed, front: bool, base: Surface, props: ShaderProps) -> Surface {
    var s = base;
    s.color = base.color * props.tint.rgb;
    s.emission = props.tint.rgb * props.glow * sample_pattern(p.uv).rgb;
    return s;
}
```

A `color` property is `vec4f` (three or four default values from 0 to 1; level colours set RGB and alpha 1), a `float` or `number` property is `f32` with an optional `range(min, max)`, and a `texture` property is a quoted picture path; its `sample_NAME(uv)` and `sample_NAME_level(uv, level)` functions return the picture's RGBA. A file declares at most 4 colours, 8 numbers and 4 textures. A file may also begin with `// mode holes`, `// mode through` or `// mode add` to choose cutout, see-through or additive drawing on any part (including figures and appearance clothing), and `// double_sided` to draw both sides. `base` is the surface `paint` or the model material makes from its colour and maps; every pass, including shadows, uses the shader. A file may also declare `fn bend(p: Placed, props: ShaderProps) -> vec3f`; it moves the vertex's world place, and the shadow, depth, picking and mark passes use the same place. A shader may read `shader_time()` (seconds since the program began), `shader_wind()` (wind in metres a second), `shader_depth(p)` (metres in front of the eye), `shader_scene_depth(p)` (metres to the solid scene behind a see-through pixel, or `1e6` when solid) and `p.world` / `p.at` for its place in the world and picture. Each `shader_properties` entry has `name`, `kind` (`number`, `color` or `texture`) and the matching `number`, `color` or `texture` field. A property the file does not declare, a kind that differs from the declaration, a duplicated name, a value outside its range, an unknown material name, or a broken declaration with its line is reported as a fault on the part. A shader that fails to compile or build its pipelines is a fault naming the file and line in it: on `paint` the item shows a refused marker and draws nothing while checked; on a model, figure or appearance a failed shader keeps the last good one (or the model's own surface) and reports the reason. The rest of the level keeps drawing, and a corrected shader is reloaded live once the host accepts it. Properties not set in the level take the file's defaults. The inspector shows exactly the properties the file declares, with their kinds, ranges and defaults. Own shaders on figures leave out the material's occlusion map, whose occlusion stays 1, to fit WebGPU's texture limit.

### Ready-made shaders

The studio demo (`demos/studio/assets/shaders/`, also packed into `demos/studio/assets/project.zip` for new projects and shown side by side in `demos/studio/assets/shaders.level.json`) includes eight ready-made shaders:

- `shaders/rim_glow.wgsl` — luminous Fresnel rim glow around silhouettes: `rim_color` (glow tint), `rim_power` (`0.5..8.0`, edge sharpness), `glow` (`0.0..10.0`, emission strength), `pulse_speed` (`0.0..10.0`, breathing rate), `pulse_depth` (`0.0..1.0`, breathing share).
- `shaders/hologram.wgsl` (`mode through`, `double_sided`, with `bend`) — translucent scanline hologram with upward carrier sweep and periodic glitch shifts: `color` (projection tint), `scan_density` (`4.0..80.0`, lines per metre), `scan_speed` (`0.0..8.0`, upward drift), `glow` (`0.2..8.0`, brightness), `glitch` (`0.0..1.0`, slice jitter and flash share), `opacity` (`0.1..1.0`, overall alpha).
- `shaders/force_field.wgsl` (`mode through`, `double_sided`) — triplanar hexagonal energy shell with a bright `shader_scene_depth` intersection seam where it meets solid geometry: `color` (field tint), `edge_color` (seam and Fresnel highlight), `hex_scale` (`2.0..24.0`, cells per metre), `edge_width` (`0.02..1.0`, intersection seam width in metres), `pulse_speed` (`0.0..6.0`, energy wave speed), `glow` (`0.2..8.0`, emission strength).
- `shaders/dissolve.wgsl` (`mode holes`, `double_sided`) — world-space 3D noise dissolve with blackened char, fiery orange ember lip and shadows that dissolve with the holes: `edge_color` (ember hue), `amount` (`0.0..1.0`, share dissolved), `edge_width` (`0.01..0.3`, char and ember width), `scale` (`0.5..20.0`, noise frequency), `glow` (`0.0..10.0`, ember emission), `pulse` (`0.0..0.5`, breathing offset added to `amount`).
- `shaders/lava.wgsl` — craggy basalt crust over multi-layer parallax magma fissures ranging from dark crimson through molten orange to hot yellow cores: `hot_color` (innermost core tint), `mid_color` (molten orange magma), `crust_color` (dark basalt rock), `scale` (`0.5..12.0`, plate frequency), `flow_speed` (`0.0..2.0`, magma convection rate), `heat` (`0.2..8.0`, magma emission), `depth` (`0.0..0.25`, parallax depth beneath the crust).
- `shaders/ice.wgsl` (`mode through`) — refractive glacial crystal (`bending` 1.31) with multi-layer refracted Voronoi fractures, trapped air bubbles and frosted facets: `tint` (surface crystal colour), `deep_color` (internal glacier blue tint), `crack_scale` (`1.0..16.0`, fracture density), `frost` (`0.0..1.0`, surface roughness and frost cover), `depth` (`0.0..0.4`, internal crack parallax depth), `thickness` (`0.05..2.0`, optical thickness for background refraction).
- `shaders/wind_cloth.wgsl` (`double_sided`, with `bend`) — wind-driven cloth ripples (following `shader_wind()` and casting matching moving shadows) pinned along UV `v = 0`, with derived fold normals, woven thread relief and fabric sheen: `strength` (`0.0..0.35`, ripple amplitude), `speed` (`0.0..8.0`, wave speed), `frequency` (`1.0..16.0`, folds per metre), `flutter` (`0.0..1.0`, high-frequency edge flutter), `sheen_strength` (`0.0..1.0`, cloth sheen and thin backlighting).
- `shaders/scrolling_screen.wgsl` — dark reflective monitor glass with scrolling monospace glyph rows, divider rules, blinking cursor, fine anti-aliased scanlines and optional texture: `screen_color` (phosphor colour), `bg_color` (unlit glass tint), `scroll_speed` (`-4.0..4.0`, vertical scroll rate), `scale` (`0.5..8.0`, character density), `glow` (`0.1..8.0`, phosphor brightness), `scanlines` (`0.0..1.0`, scanline contrast), `screen_tex` (optional scrolling picture).

## toon

A toon look for the item's shapes, model or figure: light falls in flat bands, the side no light reaches takes a shade tint, a flat highlight sits on smooth surfaces, a rim runs along edges that turn away from the eye, and an ink outline goes round silhouettes with thinner, fainter lines at folds and where one part covers another. Sun, lamps, shadows and the sky all take part, as in the rest of the scene. Ink keeps its width on screen, thins with distance after `outline_thin` metres, follows skinned and morphed figures and holes, and is hidden behind things in front of it (cloth over a body inks only the cloth). Ink is drawn after the solid picture and before time smoothing, so moving things keep calm edges. Without a toon part nothing extra is drawn or paid for.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `shade_color` | colour | linear | tint on the side light does not reach |
| `bands` | 2, 3 or 4 | | flat bands of light, counting the shade |
| `threshold` | 0 to 1 | | where the first band edge lies from facing away to facing the light |
| `softness` | 0 to 1 | | blend across band edges; 0 keeps them one pixel wide |
| `highlight` | number | | strength of the flat highlight; rough surfaces show it fainter |
| `rim_color`, `rim_strength`, `rim_width` | colour, number, 0 to 1 | linear, multiple, share | rim colour, how bright it is, and how far it reaches in |
| `outline_color`, `outline_width` | colour, number | linear, per mille of view height | ink colour and width; 0 draws no ink |
| `outline_thin` | number | m | distance past which ink thins as distance divided by this; 0 keeps its width |
| `outline_inner` | number | × | strength of inner fold and overlap lines; 0 inks only the outline |

## model

A glTF model (`.glb` or `.gltf`), with coarser models for distance. The model shows in the item's space. A missing or broken file shows a magenta marker and puts the reason in `Set.problems`.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `file` | path ending `.glb` or `.gltf` | | the model |
| `details` | list of groups | | coarser models: `file` and the `distance` (m) from the eye at which each takes over, in increasing distance |
| `draw_distance` | number | m | beyond this it is not drawn; 0 draws at any distance |

## figure

A model posed by clips and a state machine, with morph weights and clothing models that ride on the same skeleton. The skeleton is the model's nodes. Morph weights are given by the morph names in the model. A garment is a `.glb` or `.gltf` model whose joint names match the figure's; its nodes take the figure's pose by name.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `file` | path ending `.glb` or `.gltf` | | the figure's model; empty means none chosen |
| `height` | number | m | metres from feet to top; 0 keeps the model's own size |
| `rig` | path ending `.rig.json`, or `null` | | the clips and state machine; null plays `clip` or rests |
| `clip` | text | | a clip of the model to loop when there is no `rig`; empty rests |
| `speed` | number | | playback speed, 1 as made, 0 holds still; on a walker see below |
| `start` | number | s | seconds into the motion at which it begins |
| `morphs` | list of groups | | `name` of the morph and its `weight` |
| `pieces` | list of file paths | | clothing models that ride the same skeleton |
| `soft_stacks` | list of lists of shape names | `[]` | combine overlapping creator shapes softly |

On an item with a `walker` part, a `clip` that says how fast it goes (a number `speed` above 0 in the extras of the
glTF animation, metres a second) plays as fast as the walker really goes, so that its feet stand still on
the ground. How much ground a round covers depends on the figure's size and on creator shapes such as long
legs; `Character.pace` works it out. `speed` multiplies this. A rig sets its own rates for the body as it was made; on a
walker whose shapes give it longer or shorter legs it plays that much slower or faster while the walker goes.

A game calls `Set.look_at(item, .Some(place))` for a person to look at a place in the world, as often as that moves, and
`.None` to stop. The eyes are there first, up to 25° to the sides, 18° up and 20° down, and head, neck and chest follow;
the lids go along downwards. The model needs the joints `Chest`, `Neck`, `Head`, `Eye.L` and `Eye.R`, else the figure gets
a fault that names what is missing.

For a body with character extras, each model needs its matching `.shapes` file.
The `morphs` list can name creator shapes too. For example, `"soft_stacks": [["Heavy", "Broad"]]`
lets the two shapes move the same vertex. Where their sum is longer than either move,
only half the excess counts. Each stack needs at least two nonblank names. A name can
occur only once across all stacks. The same groups apply to the body and its pieces.

A rig file is a JSON object with `parameters`, `clips` and `layers`; each may be left out, and is then empty. A field that is there with the wrong type, an unknown field or an unknown value is refused with the field's name; nothing falls back to a default when a value is wrong. Fields that may be left out and what then holds:

- `parameters`: each is `{"name": "speed", "start": 0, "ease": 0.15}`. `name` is required; `start` may be left out (0) and `ease` (0, not below 0), the seconds a change takes to blend. A game sets them with `Stage.set` after finding them on the rig.
- `clips`: each is `{"name": "Walk", "loops": true, "tolerance": 0.002, "marks": [{"name": "left", "at": 0.3, "beat": true}], "root": {"joint": "hips", "even": true, "turns": true}}`. `name` is required; `loops` may be left out (`false`), `tolerance` (0.002, not below 0), `marks` (empty) and `root` (`null`, a clip that stays in place). In a root, `joint` is required and `even` and `turns` may be left out (`true`). A mark needs `name`; `at` may be left out (0) and `beat` (`false`).
- `layers`: each is `{"name": "all", "states": { ... }, "mask": [{"joint": "spine", "weight": 1, "soft": 0}], "adds": false, "weight": null}`. `name` and `states` are required; `mask` may be left out (empty), `adds` (`false`) and `weight` (`null`, all of the layer). In a mask entry `joint` is required; `weight` may be left out (1) and `soft` (0, a whole number from 0 to 4294967295).
- A state machine has `first` and `states`, required, and `changes`, which may be left out (empty). Each state needs `name`; `speed` may be left out (1), `speed_by` (`null`), and `plays` (`null`, which lets lower layers through): `null`, a clip name, `{"clip": "Walk"}`, `{"space": {"x": "speed", "y": null, "together": "beats"|"share", "points": [{"clip": "Survey", "x": 0}, {"clip": "Walk", "x": 1.4}]}}`, or `{"machine": {...}}`. In a space, `x` and `points` are required; `y` may be left out (`null`), `together` (`"beats"`), and a point's `y` (`0`); a point needs `clip` and `x`.
- Each change needs `to`; `from` may be left out (`null`, from any state), `when` (empty), `after` (0), `at` (`null`), `how` (`{"smooth": 0.3}`), `start` (`"beginning"`), `priority` (0, a whole number), `interrupt` (`always`) and `again` (`false`). A condition needs `parameter` and `is` (`above`, `below`, `on`, `off` or `fired`); `value` may be left out (0). `how` is an object with exactly one of `smooth` or `fade` and a number of seconds not below 0; `start` is `"beginning"`, `"in_step"` or `{"at": 0.5}`.

## collider

A physics shape in the item's space. A collider without a `body` is fixed. Shapes use the real engine units: friction is a coefficient, bounce is the share of speed kept from 0 to 1, and layers are bits 0 to 31.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `shape` | `box`, `ball`, `capsule` or `cylinder` | | the collision shape |
| `size` | 3 numbers | m | full size: box x y z; ball x diameter; capsule and cylinder x diameter, y height |
| `offset` | 3 numbers | m | where the shape's middle lies from the item's origin |
| `friction` | number | | coefficient of friction |
| `bounce` | 0 to 1 | | share of speed kept when hitting something |
| `rolling` | number | m | how hard it is to roll; the larger of two bodies counts |
| `layer` | whole 0 to 31 | | the collision layer bit |
| `touches` | 32-bit mask | | bits of layers it touches; 4294967295 touches all |
| `sensor` | true/false | | feels what enters and touches nothing |
| `one_way` | 3 numbers | direction | zero for none; otherwise only what comes against this direction is held |

## body

Makes the item and its colliders one physics body. `motion` is `fixed`, `carried` (kinematic, moved by a game) or `moving` (dynamic). A collider without a body gets a `fixed` body.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `motion` | `moving`, `carried` or `fixed` | | how the body moves |
| `mass` | number | kg | 0 takes the mass from the colliders' volume and density |
| `damping` | number | | share of speed lost a second |
| `spin_damping` | number | | share of spin lost a second |
| `gravity` | number | | share of the world's gravity, 1 as on earth |
| `lock_turns` | `none`, `x`, `y`, `z`, `xy`, `xz`, `yz`, `all` | | turns the body may not make |
| `velocity` | 3 numbers | m/s | initial speed |
| `spin` | 3 numbers | rad/s | initial turn about world axes |

## walker

An upright capsule that walks, climbs steps, stays on slopes and pushes moving bodies. A game sets its wish, jump and crouch; without a game it stands where the item is.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `radius` | number | m | radius of the capsule |
| `standing`, `crouched` | number | m | heights standing and crouched |
| `stair` | number | m | tallest ledge walked up without jumping |
| `snap` | number | m | how far down it sticks to the ground |
| `max_slope` | 0 to 89 | deg | steepest slope it can stand on |
| `push` | number | N | force it can push a moving body with |
| `layers` | 32-bit mask | | layers it walks through |
| `water` | 32-bit mask | | sensor layers that count as water |

## tags

Single words of letters, digits, `_` or `-` that name what an item is. `Set.tags` reads them for an item, and `Set.items(kind)` walks the items that have a kind in a few microseconds.

| Field | Form | Meaning |
| --- | --- | --- |
| `tags` | list of text | the item's tags |

## motion

Moves the item from its authored place during play: spins about its axes, bobs up and down and orbits a horizontal circle centred on where it was placed. A game calls `Set.step(stage, seconds)` in each fixed step. Editing the part or moving the item restarts the motion from its new place.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `spin` | 3 numbers | rad/s | angular speed about item X, Y and Z |
| `bob_height` | number | m | metres it rises and falls |
| `bob_speed` | number | Hz | bob cycles a second |
| `orbit_radius` | number | m | radius of the horizontal circle |
| `orbit_speed` | number | Hz | orbit turns a second |
| `phase` | number | s | seconds into the motion at which it begins |

## nav_agent

A walker that finds paths over the ground with `artery.navigate`: terrain height tiles and static box colliders make the floors, stone and walls, and `nav_link` parts join floors the mesh does not. It needs a `walker` part on the same item. The profile name is used only to filter links; the walker's radius, height, stair and slope shape the mesh. A game calls `Set.navigate(stage, item, goal)` and reads `Set.navigation(item)` (`idle`, `moving`, `arrived` or `unreachable`); `Set.step` moves it along the path and crosses its links. Moving agents and path walkers steer around each other and other walkers with reciprocal avoidance.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `profile` | word | | profile name, used to choose links |
| `speed` | number | m/s | walking speed |
| `stopping_distance` | number | m | how near the goal counts as arrived |

## nav_link

A way across a gap, a ladder or a door that the navigation mesh does not join, in the item's space. `walk` goes straight across, `jump` follows an arc, and `climb` goes straight up or down then across at the far end. `profiles` limits which `nav_agent` profiles may use it; empty allows all.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `end` | 3 numbers | m | far end from the item's place |
| `traversal` | `walk`, `jump` or `climb` | | how an agent crosses |
| `duration` | number | s | seconds a crossing takes |
| `both_ways` | true/false | | whether agents may cross back |
| `enabled` | true/false | | whether agents may use it now |
| `profiles` | list of text | | profiles that may use it; empty allows all |

## path_walker

A walker that walks to world points in order. It needs a `walker` part on the same item. A game calls `Set.step(stage, seconds)` in each fixed step before its own logic. While walking, path walkers and moving `nav_agent`s avoid each other and other walkers.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `points` | list of 3 numbers | m | world points to walk to, in order |
| `speed` | number | m/s | how fast it walks |
| `turn_rate` | number | rad/s | how fast it turns towards its way |
| `loop` | true/false | | start again at the first point after the last |
| `reach` | number | m | how close it must come to pass a point |

## terrain

Ground around the world origin, drawn with `artery.terrain.Terrain`, and each leaf tile gives the physics space a static field so bodies and walkers stand on it. The item's own place does not move it. `source` is `country` (a seeded island made in pieces over frames) or `files` (tiles of `folder/<level>/<x>_<z>.ground`). A tile file begins with `AGT1` and holds zlib-compressed heights as 16-bit deviations from a predictor in steps of 0.03125 m from -512 m, a bit per sample for holes, and eight bytes a sample for layers 1 to 7 and wetness; `artery.terrain.Tile.write` makes one.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `source` | `country` or `files` | | where the ground comes from |
| `spacing` | number | m | metres between level 0 samples |
| `levels` | 0 to 12 | | levels of tiles; the world is `256 * 2^levels * spacing` metres wide |
| `seed` | whole | | seed of a country |
| `nodes` | whole | nodes | grid nodes of the country's first stage, a power of two 32 to 4096 |
| `peaks`, `land`, `steepest`, `gullies`, `terraces`, `spring` | number | m, share, rise, share, share, m2 | country shape |
| `folder` | text | | folder of `.ground` tiles for `files` |
| `files_at_once` | whole | | tile files asked for at once |
| `budget` | whole | rows | rows of ground made in a picture |
| `snow`, `wetness`, `sea_level` | number | share, share, m | look of the ground |
| `rules` | list of layer rules | | how the eight ground layers paint; each has `layer`, bands `height`, `slope`, `flow`, `curve` (`low`, `high`, `soft`), `patches`, `cover`, `strength` |
| `layers` | list of layer looks | | the terrain's own look for each paint layer, in place of the shared eight: `texture` (picture path, sRGB; empty is solid `color`), `color` (4 linear tint numbers), `tile` (metres one repeat covers); layers left out keep the shared procedural look |

## plants

Grass, flowers, bushes, trees and rocks planted by rules on a terrain. It needs a terrain part; `ground` names its item or `null` takes the first terrain.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `ground` | item id or `null` | | the terrain to plant on |
| `seed` | whole | | seed that changes every plant's place |
| `grass_reach`, `grass_chunk` | number | m | distance grass grows from the eye and chunk size |
| `grass_budget` | whole | | grass chunks grown in a picture |
| `plant_reach`, `plant_chunk` | number | m | distance plants grow from the eye and chunk size |
| `plant_budget` | whole | | plant chunks grown in a picture |
| `wind` | number | | how strongly grass bends in wind |
| `collider_reach`, `collider_chunk`, `collider_budget` | number, number, whole | m, m, chunks | trunks of trees and boulders of rocks become solid within `collider_reach` metres of walkers; chunks of `collider_chunk` metres are built at most `collider_budget` a picture and let go as walkers leave |
| `rules` | list of rules | | what grows where: `kind` (`grass`, `flower`, `bush`, `tree`, `rock`, `prefab`), `variant` (the species, 0 to 17, as [the design](design.md#scatter) lists them), `layer` (255 any), bands `height`, `slope`, `flow`, `curve`, `density`, `spacing`, `cluster_scale`, `cluster_cover`, `low_size`, `high_size`; a rule may also give `density_map` (picture path whose red channel scales growth), `density_low` and `density_high` (red levels where scaling goes from zero to full); a `prefab` rule names a `prefab` level file, places seeded copies on the ground tilted to its slope and scaled by `low_size` to `high_size`, and keeps copies within `plant_reach` in chunks of `plant_chunk` built at `plant_budget` a picture |

## water

A body of water. `sea` is open water at `level`; `basin` is an ellipse centred on the item's place with `size` width and depth; `river` flows through world `points` (x, water level, z) with `half` width. Waves are deterministic from `seed`; `water.step` is driven by pictures.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `kind` | `sea`, `basin` or `river` | | the shape of the body |
| `level` | number | m | water height for a sea or basin |
| `size` | 2 numbers | m | basin width and depth |
| `points` | list of 3 numbers | m | river control points x, water level, z |
| `half`, `flow` | number | m, m/s | river half width and speed |
| `waves` | `calm`, `sea`, `lake`, `river` | | the wave spectrum |
| `seed` | whole | | seed of the waves |
| `wave_height` | number | m | height of the waves |
| `shallow`, `deep`, `murk`, `foam` | colours | linear | water look |
| `roughness`, `shore_depth`, `distortion`, `caustic`, `ripple`, `foam_amount`, `crest_foam`, `flow_foam`, `deep_distance` | number | | water look |
| `detail` | `low`, `medium`, `high` | | how much work the water takes |

## effect

A particle effect from the ready presets of `artery.fx`: `fire`, `fire_glow`, `smoke`, `sparks`, `embers`, `explosion`, `explosion_sparks`, `explosion_smoke`, `shockwave`, `dust`, `magic`, `rain`, `rain_splash`, `ripple`, `snow`, `splash`, `spray`, `mist`, `motes`, `leaves`, `spores`, `fireflies` or `wisps`, or `preset` = `custom` with the fields below. It emits at the item's place and turn.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `preset` | one of the names above | | the effect |
| `rate` | number | | multiplier of the preset's birth rate |
| `burst` | whole | | extra particles made at once at the start |
| `duration` | number | s | seconds it lasts; 0 keeps the preset's own |
| `shape` | `point`, `sphere`, `cone` or `box` | | custom emission volume |
| `life` | 2 numbers | s | shortest and longest particle life |
| `speed` | 2 numbers | m/s | shortest and longest launch speed |
| `size` | 2 numbers | m | width at birth and at death |
| `start_color`, `end_color` | 4 numbers | linear | colour and alpha at birth and death |
| `glow` | number | × | multiplies the colour |
| `shape_radius` | number | m | ball or cone-base radius |
| `angle` | number | deg | cone half-angle |
| `box_size` | 3 numbers | m | box width, height and depth |
| `gravity` | number | m/s2 | downward acceleration |
| `drag` | number | | share of speed lost a second |
| `turbulence` | number | | strength of wandering acceleration |
| `blend` | `add`, `alpha`, `lit` or `flame` | | `add` adds light, `alpha` covers with its own colour, `lit` is smoke that takes sun, lamps and shadows, `flame` burns |
| `max_particles` | whole 0 to 100000 | | most particles this emitter keeps alive at once |
| `world_space` | true/false | | whether particles stay behind when the emitter moves |
| `seed` | whole 0 to 16777216 | | seed of this emitter's own particle pattern |

## sound

A sound played at the item's place. Files are WAV, FLAC, Ogg Vorbis, MP3 or QOA; they are read as they play. An empty `file` says `no sound chosen` and shows a marker.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `file` | path ending `.wav`, `.ogg`, `.flac`, `.mp3` or `.qoa` | | the sound; empty means none chosen |
| `volume` | 0 to 4 | | loudness as a factor of the file's own |
| `pitch` | 0.25 to 4 | | playback speed and pitch |
| `looping` | true/false | | repeat for ever |
| `autoplay` | true/false | | start when the file is ready |
| `spatial` | true/false | | heard from the item's place |
| `reach` | number | m | metres at full volume; halves with each doubling beyond |
| `channel` | `effects`, `ambience`, `voice` or `music` | | which bus it plays on |

## springs

Hanging strands of joints on a figure that swing like weights on springs: tails, hair, ears, straps and cloth. They apply to the `figure` part on the same item. Joints that the model itself marks with `bounce` extras, such as soft flesh and the hair of a dressed figure, swing without this part; a strand over one of them is a fault.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `strands` | list of groups | | `first` and `last` joint names, `swings`, `calm`, `air`, `gravity`, `radius`, `most` radians |
| `capsules` | list of groups | | parts the strands stay out of: `joint`, `from` and `to` points in the joint's space, `radius` |

## lamp

A light at the item. `ball` shines to all sides; `spot` shines along `toward` in a cone of half-angles `inner` to `outer`. A spot's cone narrows its light without gathering it, so turning it does not change how bright it is.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `kind` | `ball` or `spot` | | the shape of its light |
| `color` | colour | linear | colour of the light |
| `lumens` | number | lm | luminous power |
| `reach` | number | m | distance at which its light ends |
| `radius` | number | m | size of its shining surface |
| `shadows` | true/false | | cast shadows |
| `toward` | 3 numbers | direction | where a spot shines, in the item's space |
| `inner` | number | rad | half-angle of a spot's full cone |
| `outer` | number | rad | half-angle where a spot's cone ends |

## sun

The sun that lights the scene. One sun part in a level is enough; the last one applied wins. With `by_time` off, `to_sun`, `illuminance` and `color` drive it; with `by_time` on, the sun follows `hour`, `day` and `latitude` like the real sun, and the editor turns `by_time` on when you edit a time or place and off when you edit the sun itself.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `to_sun` | 3 numbers | direction | unit vector in the world from the ground toward the sun |
| `illuminance` | number | lx | light on a surface facing the sun |
| `color` | colour | linear | colour of the sunlight |
| `shadows` | true/false | | whether shadows cover `shadow_distance`; false keeps only a tiny reach |
| `shadow_distance` | number | m | distance that shadows cover |
| `by_time` | true/false | | take direction, colour and strength from `hour`, `day` and `latitude`; editing them turns it on, editing the sun turns it off |
| `hour`, `day`, `latitude` | number | h, d, deg | time and place of the sun when `by_time` is on |

## level

Another level file placed inside this one, transformed by this item's place, to any depth. Items inside are shown and picked as this item; bounds include them. A file that includes itself, directly or through others, is refused with a reason. `changes` are applied after reading the nested file, in order.

Each change has `item` (the 16-digit id of an item in the nested level), `part` and `field`, or `place` (`at`, `turn` or `scale`, or empty), and `value` as JSON text. A change with `place` sets a component of the item's place; a change with `part` and `field` replaces that field; a change with `part` and empty `field` replaces the whole part with an object.

| Field | Form | Meaning |
| --- | --- | --- |
| `file` | path ending `.level.json` | the nested level; empty means none chosen |
| `changes` | list of groups | `item`, `part`, `field`, `place`, `value` |

## Large levels

`Set.follow` given the few ids an edit touched touches only those items; moving one item among 10,000 costs about 1.4 microseconds here, a picture of 10,000 plain items about 62 nanoseconds, and changing one paint value with `want` and `follow` together about 100 microseconds (about 35 when that paint was made before). Removing 5,000 items at once costs about 4 milliseconds, sweeping the stage once. A child follows its parent's move. `OnLevel` takes in at most 256 items a step (`LOAD_CHUNK`), so 10,000 items open over 40 steps, and files and GPU work are bounded by counts (`Stage.work` and `Figures.load`), not time. While the level opens and the game does not step yet, `OnLevel` spends up to `OPEN_WORK` (1,000,000) a frame, then gives back `Stage.work` for play. `Set.loading` reports from 0 to 1 how far the level's models, figures and painted pictures have loaded; a `LevelGame` can read it in `draw` while opening and its `step` starts at 1. Changing a part changes only that part's meshes, bodies, lights or LODs; faults are kept by item and only the named items are checked. Figures, water and terrain of removed or changed parts free their GPU resources.

## Files

- **Level files** are UTF-8 JSON with `version` 1 and `items`; the writer of `artery.level` is canonical, one part per line. An empty file field means none chosen; `Set.problems` gives the reason and the item shows a marker.
- **Models** are glTF 2.0 `.glb` or `.gltf` files with their images and buffers beside them. Nodes are joints; a figure's skeleton is all nodes, its clips name tracks in the file, and morph targets are named in the mesh. A clothing model in `figure.pieces` rides the figure when its joint names match the figure's; joints with other names keep their rest pose. A model for a static `model` part shows in the item's space; a figure with `height` above zero is scaled with its feet at the item's origin. Levels of detail in `model.details` are separate model files shown from the given distance on.
- **Pictures** are PNG, JPEG or WebP files decoded to RGBA8 sRGB, as `artery.assets` reads them. A paint's `texture` repeats once a metre over a shape; it multiplies the surface's light and its alpha is the surface alpha.
- **Sounds** are WAV, FLAC, Ogg Vorbis, MP3 or QOA files, read as they play; `sound` makes a voice on the matching channel bus.
- **Terrain files** are the compact `.ground` tiles of `artery.terrain.Files`: `folder/<level>/<x>_<z>.ground`, beginning with `AGT1` and followed by zlib-compressed heights (272 by 272 samples with a 7 sample border, quantised to 0.03125 m from -512 m and stored as 16-bit differences from a neighbour predictor), one hole bit per sample, then eight bytes per sample for layers 1 to 7 and wetness. `artery.terrain.Tile.write` writes them.
- **Rig files** are UTF-8 JSON for `figure.rig`, described under `figure`. Optional fields and what they hold when left out are listed there; a field that is present with a wrong value fails with its name.

## From game2

Game2's components are `core.*` documents in `crates/world`; this is where each goes. Both use metres and Y up; game2 stores distances in whatever units its scene uses (its primitive sizes and collider sizes are full extents), its angles in degrees for cameras, motion, lights and profiles, and radians for physics, and its colours in sRGB; levels use metres, radians for angles (except where a field says `deg`), and linear colour.

| game2 part | here | What changes |
| --- | --- | --- |
| `core.primitive_mesh` | `shape` | `size` is full extents as in game2; `form` maps cube/ball/cylinder/capsule/cone/plane to block/ball/cylinder/capsule/cone/plane |
| `core.material` | `paint` | `base_color` sRGB becomes linear `color` and its alpha `alpha`; `emissive` times `emissive_strength` becomes linear `emission` in kilonits; `base_color_texture` is `texture`; `normal_map` is `normal_map`; `roughness`/`metallic` are scalars and `roughness_map`/`emission_map` are extras here; `double_sided` maps; `alpha_mode` opaque/blend map to `alpha`, cutout maps to `alpha_cutoff`, additive maps to `additive`, and `uv_scale`/`uv_offset` map on both `paint` and `model`; `coat`, `sheen`, `stretch`, `thin`, `soft`, `glass` (`bending`/`thickness`/`murk`) and `unlit` map in the folded `Finish` group on both `paint` and `model`; own surface `shader` files take named `shader_properties` values (numbers, colours, textures) with the same declarations |
| `core.toon` | `toon` | shade colour, bands, threshold, softness, highlight, rim colour/strength/width and outline colour/width map to `shade_color`, `bands`, `threshold`, `softness`, `highlight`, `rim_color`, `rim_strength`, `rim_width`, `outline_color`, `outline_width`; colours become linear; `outline_thin` and `outline_inner` may be added |
| `core.model` | `model`, `figure` | `model` is identical in meaning; a rigged/animated model uses `figure` with `height` and `rig`; details map to `details` files and distances |
| `core.point_light` | `lamp` with `kind` = `ball` | `intensity` lumens is `lumens`, `range` is `reach`; colour becomes linear |
| `core.spot_light` | `lamp` with `kind` = `spot` | angles in degrees become radians `inner`/`outer`; the entity's -Z aim becomes `toward` in the item's space |
| `core.directional_light` | `sun` | illuminance in lux is `illuminance`; -Z becomes `to_sun` in world space; cascades have no counterpart |
| `core.environment` | `surroundings` | sky colour/atmosphere, fog, exposure, tonemapping map to `sky`, `hour`/`day`/`latitude`, `haze` and `film`; screen-space AO, temperature, bloom and environment maps have no counterpart; game2 exposure EV becomes a relative linear `exposure` multiplier |
| `core.environment_volume` | `environment_volume` | shape `box`/`sphere`, `size`/`radius`, `blend_distance`, `priority`, `sun_scale`, `sky_visibility`, `ambient_color`, `ambient_brightness`, `exposure`, `fog` and `fog_end` map; colours become linear; fog density is `3 / fog_end`; `fog_color`, `fog_start` and `reverb` have no counterpart yet, leave them out |
| `core.camera` | `camera` | `fov_degrees` becomes radians `fov`; near is `near`; far has no counterpart (no far clip) |
| `core.follow_camera` | `follow` | target item, distance limits and pivot map; pitch degrees become radians; orbit input is for the game to drive, not from `mouse_look` |
| `core.character` | `walker` | radius, height and step height map to `radius`, `standing`, `stair`; slope degrees become `max_slope`; named layers become bit masks |
| `core.collider` | `collider` | box/sphere/capsule/cylinder map; sphere/cylinder sizes use diameters like game2; named layer becomes a bit number and `layer`/`touches`; restitution and friction map |
| `core.rigid_body` | `body` | dynamic/kinematic/static becomes moving/carried/fixed; mass, damping, gravity scale and lock rotation map; angular damping is `spin_damping` |
| `core.bounce` | none, `springs` | the model's own `bounce` extras swing by themselves; global amount and per-bone settings have no counterpart; `springs` adds strands and capsules for joints the model does not mark |
| `core.tags` | `tags` | identical words; `Set.tags` and `Set.items` expose them |
| `core.terrain` | `terrain` | a `.terrain` asset becomes a `terrain` part with world shape, source (`country` or tile `files`) and layer rules; `core.terrain.layers` textures, linear tints and tile metres become `terrain.layers` (`texture`, `color`, `tile`, up to eight layers); layer 1 is index 0 and unlisted layers keep the engine's defaults |
| `core.foliage` | `plants`, `terrain` rules | grass/model layer density, scale and draw reach map to scatter `rules` `density`, `low_size`/`high_size` and reach; explicit paint maps become rule `density_map` pictures (red channel 0 to 1) with `density_low`/`density_high`; tree trunks and rock boulders become static colliders near walkers within `collider_reach`; layer colour, foliage collision cylinder shape, model path and seed arrangement have no direct counterpart |
| `core.scatter` | `plants` rules with `kind` = `prefab` | plant rules cover density, spacing and seeded clusters on the ground; a `prefab` rule names a level `prefab`, copies it on the terrain with height and slope, scales by `low_size`..`high_size`, and keeps and drops chunks near the eye; a scatter prefab pool is one rule per prefab file |
| `core.water` | `water` | ocean/size/colours/wave length and speed map to `sea`/`basin` and look fields; a `core.water` entity's transform becomes the water item's place |
| `core.particle_emitter` | `effect` | ready presets replace per-field emitters; with `preset` = `custom`, `shape`, `life`, `speed`, `size`, `start_color`, `end_color`, `glow`, `shape_radius`, `angle` (degrees become the cosine spread), `box_size`, `gravity`, `drag`, `turbulence`, `blend` (`add`/`alpha`/`lit`/`flame`) map to `EmitterSpec`; radius 0 becomes 0.001 and gravity pulls down; `max_particles`, `world_space` and `seed` map to `EmitterSpec` fields and limit or seed each emitter |
| `core.sound` | `sound` | clip, volume, pitch, looping, spatial and reach map; named channel becomes `channel`; play-on-start is `autoplay` |
| `core.animator` / `core.appearance` / `core.shape_keys` | `figure` (partly) | `figure.rig` gives clips, parameters and layer state machines; fixed `morphs` weights by name; appearance templates, blendshape animation, and character helper bones are not here yet (see `artery.character`) |
| `core.motion` | `motion` | `spin` degrees a second becomes radians a second about item X/Y/Z; bob and orbit speeds are cycles a second (`bob_speed`, `orbit_speed` in Hz); `bob_height`, `orbit_radius` metres and `phase` seconds map; phase begins the cycle and edits restart from the authored place |
| `core.soft_body` | none | no soft bodies; `core.appearance` softness and creator shapes belong to `figure`/`character` |
| `core.prefab_instance` | none | no prefab instances; use nested `level` files |
| `core.nav_agent` / `core.nav_link` | `nav_agent`, `nav_link` | `profile`, `speed` and `stopping_distance` map; link `end`, `traversal` (`walk`/`jump`/`climb`), `duration`, `both_ways`, `enabled` and `profiles` map; `artery.navigate` builds the mesh from terrain height tiles and static box colliders on demand; `Set.navigate`/`Set.navigation`/`Set.step` find and follow paths and cross links; profiles only filter links and agent body shape comes from `walker`; walkers on paths avoid each other and other walkers; streaming is not here yet |
| `core.world_streaming` | none | no streaming world cells |

## A full example

```json
{
"version": 1,
"items": [
{"id": "0000000000000001", "name": "ground", "parent": null,
 "at": [0, 0, 0], "turn": [0, 0, 0, 1], "scale": [1, 1, 1],
 "parts": {
  "shape": {"form":"plane", "size":[20, 1, 20]},
  "paint": {"color":[0.3, 0.32, 0.28], "roughness":0.9, "metal":0, "emission":[0,0,0], "alpha":1, "double_sided":false, "texture":""}
 }},
{"id": "0000000000000002", "name": "sun", "parent": null,
 "at": [0, 0, 0], "turn": [0, 0, 0, 1], "scale": [1, 1, 1],
 "parts": {
  "sun": {"to_sun":[0.3, 0.8, 0.5], "illuminance":9000, "color":[1, 1, 1], "shadows":true, "shadow_distance":40}
 }}
]
}
```

<!-- kinds:begin -->

### shape — Geometry made from one simple form (Look)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `form` | one of block, ball, cylinder, capsule, cone, plane | `"block"` | The form made |
| `size` | 3 numbers m | `[1.0,1.0,1.0]` | Full size in the item's space: block x y z; ball x y z diameters; cylinder and cone x diameter, y height; capsule x diameter, y height; plane x z |

### paint — The surface of the item's shapes (Look)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `color` | linear colour | `[0.8,0.8,0.8]` | Linear reflectance of the surface |
| `roughness` | number 0.0 to 1.0 | `0.6` | Roughness from 0 for a mirror to 1 for chalk |
| `metal` | number 0.0 to 1.0 | `0.0` | How metallic the surface is, from 0 to 1 |
| `emission` | linear colour | `[0.0,0.0,0.0]` | Linear light given off, in kilonits |
| `alpha` | number 0.0 to 1.0 | `1.0` | Opacity from 0 to 1 |
| `double_sided` | true/false | `false` | Whether both sides are drawn |
| `texture` | path ending .png, .jpg, .jpeg, .webp | `""` | A picture to paint on the surface, sRGB; empty uses the colour alone |
| `normal_map` | path ending .png, .jpg, .jpeg | `""` | A tangent-space normal map, RGB; empty keeps the surface flat; may be left out |
| `roughness_map` | path ending .png, .jpg, .jpeg | `""` | A picture whose red channel scales roughness and green metalness; may be left out |
| `emission_map` | path ending .png, .jpg, .jpeg | `""` | A picture whose RGB scales the light given off; may be left out |
| `alpha_cutoff` | number 0.0 to 1.0 | `0.0` | Alpha below this is cut away; 0 draws every texel; may be left out |
| `additive` | true/false | `false` | Whether its light adds onto what is behind it; may be left out |
| `uv_scale` | 2 numbers | `[1.0,1.0]` | How many times the texture repeats; may be left out |
| `uv_offset` | 2 numbers | `[0.0,0.0]` | Shift of the texture coordinates; may be left out |
| `coat` | number 0.0 to 1.0 | `0.0` | Clear layer on top, as on car paint, from 0 to 1; may be left out |
| `coat_roughness` | number 0.0 to 1.0 | `0.1` | Roughness of the clear coat, from 0 to 1; may be left out |
| `sheen` | linear colour | `[0.0,0.0,0.0]` | Linear colour fine fibres scatter back, as on velvet; may be left out |
| `sheen_roughness` | number 0.0 to 1.0 | `0.5` | Roughness of the sheen layer, from 0 to 1; may be left out |
| `stretch` | number -1.0 to 1.0 | `0.0` | Stretch highlights across U (up to 1) or along it (down to -1); may be left out |
| `thin` | linear colour | `[0.0,0.0,0.0]` | Linear light that passes through a thin thing, such as a leaf or paper; may be left out |
| `soft` | linear colour | `[0.0,0.0,0.0]` | How far each colour wanders under the surface; 1 is ten centimetres; may be left out |
| `glass` | number 0.0 to 1.0 | `0.0` | How clear the surface is; above 0 bends what is behind it; may be left out |
| `bending` | number 1.0 to 3.0 | `1.5` | Index of refraction inside glass; 1.33 for water, 1.5 for glass; may be left out |
| `thickness` | number 0.0 to 10.0 m | `0.0` | Metres to the other side, for refraction and murk; may be left out |
| `murk` | linear colour | `[0.0,0.0,0.0]` | Linear light taken away per metre inside glass; may be left out |
| `unlit` | true/false | `false` | Draw flat without sun, lamps or sky; may be left out |
| `shader` | path ending .wgsl | `""` | A surface shader file of its own; empty uses the standard surface; may be left out |
| `shader_properties` | list of group { name kind number color texture } | `[]` | Values for the shader's declared properties, by name; may be left out |

### toon — Flat cel light bands, shade tint, highlight, rim and ink for the item's shapes, model or figure (Look)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `shade_color` | linear colour | `[0.32,0.25,0.51]` | Linear tint on the side light does not reach |
| `bands` | whole 2 to 4 | `2` | Flat bands of light, counting the shade |
| `threshold` | number 0.0 to 1.0 | `0.5` | Share of light where the first band ends |
| `softness` | number 0.0 to 1.0 | `0.03` | Width of the blend between bands |
| `highlight` | number 0.0 to 10.0 | `0.6` | Strength of the flat highlight |
| `rim_color` | linear colour | `[1.0,1.0,1.0]` | Linear colour of the rim |
| `rim_strength` | number 0.0 to 10.0 | `0.5` | Brightness of the rim as a multiple of the light |
| `rim_width` | number 0.0 to 1.0 | `0.3` | How far the rim reaches from the edge, 0 to 1 |
| `outline_color` | linear colour | `[0.015,0.01,0.02]` | Linear colour of the ink |
| `outline_width` | number 0.0 to 20.0 | `2.0` | Ink width in thousandths of the view height |
| `outline_thin` | number 0.0 to 1000.0 m | `12.0` | Metres where ink begins to thin; 0 keeps its width |
| `outline_inner` | number 0.0 to 4.0 | `1.0` | Strength of lines at folds and overlaps; 0 inks only the outline; may be left out |

### model — A glTF model, with coarser ones for distance (Look)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `file` | path ending .glb, .gltf | `""` | The model file; empty means none chosen |
| `details` | list of group { file distance } | `[]` | Coarser models shown from a distance on |
| `draw_distance` | number 0.0 to 100000000.0 m | `0.0` | Distance beyond which it is not drawn; 0 draws at any distance |
| `alpha_cutoff` | number 0.0 to 1.0 | `0.0` | Alpha below this is cut away in its materials; 0 keeps the model's own modes; may be left out |
| `additive` | true/false | `false` | Whether its light adds onto what is behind it; may be left out |
| `uv_scale` | 2 numbers | `[1.0,1.0]` | Extra repeat of its materials' textures; may be left out |
| `uv_offset` | 2 numbers | `[0.0,0.0]` | Extra shift of its materials' textures; may be left out |
| `coat` | number 0.0 to 1.0 | `0.0` | Clear layer on top, as on car paint, from 0 to 1; may be left out |
| `coat_roughness` | number 0.0 to 1.0 | `0.1` | Roughness of the clear coat, from 0 to 1; may be left out |
| `sheen` | linear colour | `[0.0,0.0,0.0]` | Linear colour fine fibres scatter back, as on velvet; may be left out |
| `sheen_roughness` | number 0.0 to 1.0 | `0.5` | Roughness of the sheen layer, from 0 to 1; may be left out |
| `stretch` | number -1.0 to 1.0 | `0.0` | Stretch highlights across U (up to 1) or along it (down to -1); may be left out |
| `thin` | linear colour | `[0.0,0.0,0.0]` | Linear light that passes through a thin thing, such as a leaf or paper; may be left out |
| `soft` | linear colour | `[0.0,0.0,0.0]` | How far each colour wanders under the surface; 1 is ten centimetres; may be left out |
| `glass` | number 0.0 to 1.0 | `0.0` | How clear the surface is; above 0 bends what is behind it; may be left out |
| `bending` | number 1.0 to 3.0 | `1.5` | Index of refraction inside glass; 1.33 for water, 1.5 for glass; may be left out |
| `thickness` | number 0.0 to 10.0 m | `0.0` | Metres to the other side, for refraction and murk; may be left out |
| `murk` | linear colour | `[0.0,0.0,0.0]` | Linear light taken away per metre inside glass; may be left out |
| `unlit` | true/false | `false` | Draw flat without sun, lamps or sky; may be left out |
| `shaders` | list of group { material shader shader_properties } | `[]` | Own surface shaders by material name; may be left out |

### figure — A model that moves by clips, a state machine, morphs and layers of clothing (Look)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `file` | path ending .glb, .gltf | `""` | The figure's model file; empty means none chosen |
| `height` | number 0.0 to 1000.0 m | `0.0` | Metres from its feet to its top, or 0 for the model's own size |
| `rig` | null or path ending .rig.json | `null` | A state machine and clips in a rig file; null plays one clip or rests |
| `clip` | text | `""` | A clip of the model to loop when there is no rig; empty rests |
| `speed` | number 0.0 to 100.0 | `1.0` | Playback speed of the figure's motion; 0 holds it still |
| `start` | number 0.0 to 100000.0 s | `0.0` | Seconds into the motion at which it begins |
| `morphs` | list of group { name weight } | `[]` | Morph weights by morph name |
| `pieces` | list of path ending .glb, .gltf | `[]` | Clothing models that ride on the same skeleton |
| `soft_stacks` | list of list of text | `[]` | Groups of creator shapes that add softly; may be left out |
| `shaders` | list of group { material shader shader_properties } | `[]` | Own surface shaders by material name; may be left out |

### appearance — A character resolved from a character file, a seed and what is pinned (Look)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `character` | path ending .character.json | `""` | The character file; empty means none chosen |
| `body` | text | `""` | Body id to pin; empty rolls a body from the seed |
| `seed` | whole 0 to 9007199254740991 | `0` | Seed of every choice not pinned |
| `parts` | list of group { slot part } | `[]` | Parts pinned by slot; an empty part pins the slot empty |
| `controls` | list of group { name value } | `[]` | Control values pinned by control id |
| `control_offsets` | list of group { name offset } | `[]` | Left-right offsets pinned by control id; may be left out |
| `colours` | list of group { name choice } | `[]` | Colour choices pinned by colour id |
| `marks` | list of group { mark on } | `[]` | Skin marks pinned on or off by mark id |
| `colour_values` | list of group { name colour } | `[]` | Free linear colours pinned by colour id, instead of a palette choice; may be left out |
| `mark_colours` | list of group { mark colour } | `[]` | Free linear colours pinned by mark id; may be left out |
| `mark_opacities` | list of group { mark opacity } | `[]` | Free opacities pinned by mark id; may be left out |
| `mark_adjusts` | list of group { mark place size turn mirror } | `[]` | Place, size, turn and mirror pinned by mark id; may be left out |
| `skin` | list of group { name value } | `[]` | Skin detail amounts pinned by name (redness, shine, pores, freckles), each 0 to 2; may be left out |
| `height` | number 0.0 to 1000.0 m | `0.0` | Metres from feet to top; 0 rolls within the body's range |
| `shaders` | list of group { material shader shader_properties } | `[]` | Own surface shaders by material name; may be left out |

### collider — A shape that collides or senses, in the item's space (Play)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `shape` | one of box, ball, capsule, cylinder | `"box"` | The collision shape |
| `size` | 3 numbers m | `[1.0,1.0,1.0]` | Full size: box x y z; ball x diameter; capsule and cylinder x diameter, y height |
| `offset` | 3 numbers m | `[0.0,0.0,0.0]` | Where the shape's middle is from the item's origin |
| `friction` | number 0.0 to 100.0 | `0.5` | Roughness, 0 for ice |
| `bounce` | number 0.0 to 1.0 | `0.0` | Share of speed it leaves with, 0 to 1 |
| `rolling` | number 0.0 to 100.0 m | `0.0` | How hard it is to roll; the larger of two counts |
| `layer` | whole 0 to 31 | `0` | The collision layer bit, 0 to 31 |
| `touches` | whole 0 to 4294967295 | `4294967295` | Bits of the layers it touches |
| `sensor` | true/false | `false` | Feels what enters and touches nothing |
| `one_way` | 3 numbers direction | `[0.0,0.0,0.0]` | If not zero, a direction from which it holds; the rest passes |

### body — How the item and its colliders move (Play)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `motion` | one of moving, carried, fixed | `"moving"` | fixed never moves, carried moves by a game, moving falls and is pushed |
| `mass` | number 0.0 to 1000000000.0 kg | `0.0` | Kilograms; 0 takes the mass from the colliders' volume |
| `damping` | number 0.0 to 100.0 | `0.0` | Share of its speed it loses a second |
| `spin_damping` | number 0.0 to 100.0 | `0.05` | Share of its spin it loses a second |
| `gravity` | number -100.0 to 100.0 | `1.0` | Share of the world's gravity it feels |
| `lock_turns` | one of none, x, y, z, xy, xz, yz, all | `"none"` | Turns it may not make |
| `velocity` | 3 numbers m/s | `[0.0,0.0,0.0]` | Initial speed |
| `spin` | 3 numbers rad/s | `[0.0,0.0,0.0]` | Initial turn, radians a second about each world axis |

### surroundings — Sky, sun by time of day, fog, exposure and film of the scene (Look)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `sky` | one of fade, air | `"fade"` | A faded sky, or the air of a real sky |
| `hour` | number 0.0 to 24.0 h | `10.0` | Hour of the day, 0 to 24, at the start |
| `day` | number 0.0 to 365.25 d | `172.0` | Day of the year, 0 to 365 |
| `latitude` | number -90.0 to 90.0 deg | `50.0` | Latitude on earth |
| `day_length` | number 0.0 to 10000000.0 s | `0.0` | Real seconds for one day; 0 keeps the time still |
| `zenith` | linear colour | `[0.08,0.2,0.55]` | Sky overhead for a faded sky |
| `horizon` | linear colour | `[0.55,0.68,0.82]` | Sky at the horizon for a faded sky |
| `ground` | linear colour | `[0.16,0.15,0.12]` | Light bounced from the ground |
| `dust` | number 0.0 to 10.0 | `1.0` | Dust and mist of the air; 1 clear, 5 hazy |
| `clouds` | number 0.0 to 1.0 | `0.0` | Share of the sky under clouds |
| `cloud_depth` | number 0.0 to 1.0 | `0.7` | How thick clouds are |
| `cloud_height` | number 0.0 to 20.0 km | `2.0` | Kilometres up of the clouds |
| `wind` | number 0.0 to 100.0 m/s | `8.0` | Metres a second that clouds drift |
| `stars` | number 0.0 to 10.0 | `1.0` | Brightness of the stars |
| `haze` | number 0.0 to 10.0 | `0.0` | Light a metre of fog takes away |
| `fog_fall` | number 0.0 to 1.0 | `0.0` | Share by which fog thins with each metre up |
| `fog_base` | number -10000.0 to 10000.0 m | `0.0` | Height at which the fog is thickest |
| `fog_glow` | number 0.0 to 0.95 | `0.6` | How strongly the sun lights the fog, 0 to 0.95 |
| `shafts` | number 0.0 to 10.0 | `1.0` | Strength of sun shafts in the fog |
| `exposure` | number 0.0001 to 100.0 | `1.0` | Film exposure |
| `contrast` | number 0.0 to 4.0 | `1.0` | Contrast, 1 unchanged |
| `saturation` | number 0.0 to 4.0 | `1.0` | Colour strength, 1 unchanged |
| `film` | one of agx, aces, neutral, none | `"agx"` | Tone mapping of the picture |
| `auto_exposure` | true/false | `true` | Let the lens find its own exposure |
| `glow` | number 0.0 to 5.0 | `0.04` | Share of light spread around bright things |
| `mood` | one of custom, clear_noon, golden_hour, overcast, blue_hour, lamp_night, fog | `"custom"` | Ready-made mood last chosen in the editor; the other fields hold its values; may be left out |
| `white` | linear colour | `[1.0,1.0,1.0]` | Light that counts as white; a lower channel makes that colour stronger; may be left out |
| `lift` | linear colour | `[0.0,0.0,0.0]` | Colour added to the dark parts; may be left out |
| `gamma` | linear colour | `[1.0,1.0,1.0]` | Curve of each channel; 1 leaves it; may be left out |
| `gain` | linear colour | `[1.0,1.0,1.0]` | Colour that scales the bright parts; may be left out |
| `grade` | one of none, warm, cool, soft, faded, dusk | `"none"` | A colour grade table from the ready-made looks; may be left out |
| `grade_share` | number 0.0 to 1.0 | `1.0` | Share of the grade table, 0 to 1; may be left out |
| `vignette` | number 0.0 to 2.0 | `0.0` | How much darker the corners are; may be left out |
| `grain` | number 0.0 to 0.2 | `0.0` | Film grain; may be left out |
| `sharpness` | number 0.0 to 2.0 | `0.3` | Sharpening of the finished picture; may be left out |

### light_grid — Bounced light from the walls and ground around this item (Look)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `spacing` | number 0.1 to 100.0 m | `1.0` | Distance between probes |
| `across` | whole 2 to 16 | `6` | Probes along world X |
| `high` | whole 2 to 8 | `3` | Probes along world Y |
| `deep` | whole 2 to 16 | `6` | Probes along world Z |

### environment_volume — A box or ball of local light, fog and exposure that blends inward from its boundary (Look)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `shape` | one of box, sphere | `"box"` | The form of the volume |
| `size` | 3 numbers m | `[32.0,16.0,32.0]` | Full size of a box volume in the item's space |
| `radius` | number 0.01 to 100000.0 m | `8.0` | Radius of a ball volume |
| `blend_distance` | number 0.0 to 100000.0 m | `4.0` | Metres inward over which the volume fades in; 0 is abrupt |
| `priority` | whole -2147483648 to 2147483647 | `0` | Volumes blend in ascending priority |
| `sun_scale` | number 0.0 to 1.0 | `0.0` | Share of sunlight inside, 0 to 1 |
| `sky_visibility` | number 0.0 to 1.0 | `0.0` | Share of sky light inside, 0 to 1 |
| `ambient_color` | 4 numbers | `[0.42,0.55,0.68,1.0]` | Linear colour of the local ambient light |
| `ambient_brightness` | number 0.0 to 1000000.0 | `18.0` | Local ambient brightness; 18 is the volume default |
| `exposure` | number 0.001 to 1000.0 | `1.0` | Exposure multiplier inside; 1 unchanged |
| `fog` | true/false | `true` | Whether the local fog applies |
| `fog_end` | number 0.01 to 1000000.0 m | `60.0` | Metres at which local fog hides nearly everything |

### camera — A camera that looks along the item's -Z (Play)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `fov` | number 0.01 to 3.14 rad | `0.8` | Field of view from top to bottom |
| `near` | number 0.001 to 1000.0 m | `0.05` | Nearest distance it sees |

### follow — A camera that follows another item and stays out of walls (Play)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `target` | null or item id | `null` | The item it follows; null follows this item |
| `distance` | number 0.1 to 1000.0 m | `6.0` | Metres behind the target |
| `min_distance` | number 0.1 to 1000.0 m | `1.5` | Closest it comes to the target |
| `max_distance` | number 0.1 to 1000.0 m | `14.0` | Farthest it goes from the target |
| `pivot` | number -100.0 to 100.0 m | `1.5` | Height above the target's origin that it looks at |
| `turn` | number -6.2832 to 6.2832 rad | `0.0` | Radians round the target; 0 looks from +Z |
| `pitch` | number -1.4 to 1.5 rad | `0.35` | Radians it looks down |
| `fov` | number 0.01 to 3.14 rad | `0.8` | Field of view from top to bottom |
| `smoothing` | number 0.0 to 10.0 s | `0.0` | Seconds to cover most of the way back from a wall |

### nav_agent — A walker that finds and follows paths across the ground with navigation (Play)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `profile` | text | `"humanoid"` | The walking profile the paths are made for |
| `speed` | number 0.01 to 1000.0 m/s | `3.0` | Walking speed in metres a second |
| `stopping_distance` | number 0.0 to 1000.0 m | `0.5` | Metres from the goal at which it has arrived |

### nav_link — A way across a gap, up a ladder or through a door that the navigation mesh does not join (Play)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `end` | 3 numbers m | `[0.0,0.0,-2.0]` | The far end from this item's place |
| `traversal` | one of walk, jump, climb | `"jump"` | How it crosses or climbs |
| `duration` | number 0.001 to 10000.0 s | `0.6` | Seconds an agent takes to cross |
| `both_ways` | true/false | `true` | Whether agents may also cross back |
| `enabled` | true/false | `true` | Whether agents may use it now |
| `profiles` | list of text | `[]` | Profile names that may use it; empty allows all |

### path_walker — A walker that goes along points, looping or stopping at the end (Play)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `points` | list of 3 numbers m | `[]` | World points to walk to, in order |
| `speed` | number 0.0 to 1000.0 m/s | `1.5` | Metres a second it walks |
| `turn_rate` | number 0.0 to 1000.0 rad/s | `6.0` | Radians a second it turns towards its way |
| `loop` | true/false | `false` | Start again at the first point after the last |
| `reach` | number 0.0 to 100.0 m | `0.3` | How close it must come to a point to pass it |

### motion — A spin, bob and orbit that moves the item during play from its authored place (Play)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `spin` | 3 numbers rad/s | `[0.0,0.0,0.0]` | Angular speed about the item's X, Y and Z axes |
| `bob_height` | number 0.0 to 1000.0 m | `0.0` | Metres the item rises and falls |
| `bob_speed` | number 0.0 to 1000.0 Hz | `0.0` | Bob cycles a second |
| `orbit_radius` | number 0.0 to 10000.0 m | `0.0` | Metres across the horizontal circle it goes round |
| `orbit_speed` | number 0.0 to 1000.0 Hz | `0.0` | Orbit turns a second |
| `phase` | number 0.0 to 100000.0 s | `0.0` | Seconds into the motion at which it begins |

### walker — Someone who walks on the ground with an upright capsule (Play)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `radius` | number 0.01 to 10.0 m | `0.3` | Radius of the capsule |
| `standing` | number 0.1 to 100.0 m | `1.8` | Height standing |
| `crouched` | number 0.1 to 100.0 m | `1.1` | Height crouched |
| `stair` | number 0.0 to 10.0 m | `0.28` | Tallest ledge walked up without jumping |
| `snap` | number 0.0 to 10.0 m | `0.15` | How far down it sticks to the ground |
| `max_slope` | number 0.0 to 89.0 deg | `49.5` | Steepest slope it can stand on |
| `push` | number 0.0 to 1000000.0 N | `300.0` | Newton force it can push a moving body with |
| `layers` | whole 0 to 4294967295 | `4294967295` | Bits of the layers it walks through |
| `water` | whole 0 to 4294967295 | `0` | Bits of sensor layers that count as water |

### tags — Words that name what an item is, to find it by (Play)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `tags` | list of text | `[]` | Single words of letters, digits, _ or - |

### terrain — Ground around the world origin, made by a country or read from tile files (World)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `source` | one of country, files | `"country"` | Where the ground comes from |
| `spacing` | number 0.05 to 100.0 m | `1.0` | Metres between ground samples at the finest level |
| `levels` | whole 0 to 12 | `4` | Levels of tiles from the finest to the one covering the world |
| `seed` | whole 0 to 4294967295 | `7` | Seed of a made-up country |
| `nodes` | whole 32 to 4096 | `128` | Grid nodes of the country's first stage, a power of two |
| `peaks` | number 0.0 to 10000.0 m | `640.0` | Metres of the highest mountains of a country |
| `land` | number 0.0 to 1.0 | `0.8` | Share of a country that is land |
| `steepest` | number 0.0 to 5.0 | `0.85` | Steepest loose ground a country stands |
| `gullies` | number 0.0 to 10.0 | `1.0` | How deep gullies cut into slopes |
| `terraces` | number 0.0 to 1.0 | `0.6` | How much rock steps in a country |
| `spring` | number 1.0 to 100000000.0 m2 | `90000.0` | Square metres of land whose rain makes a stream |
| `folder` | text | `"ground"` | Folder of tile files for the files source |
| `files_at_once` | whole 1 to 64 | `4` | Tile files asked for at once |
| `budget` | whole 1 to 100000 | `544` | Rows of ground made in a picture |
| `snow` | number 0.0 to 1.0 | `0.0` | Snow on the ground, 0 to 1 |
| `wetness` | number 0.0 to 1.0 | `0.0` | Wetness of the ground, 0 to 1 |
| `sea_level` | number -10000.0 to 10000.0 m | `0.0` | Sea level for the ground's own look |
| `rules` | list of group { layer height slope flow curve patches cover strength } | `[]` | Layers of ground paint, each over those before it |
| `layers` | list of group { texture color tile } | `[]` | The look of each paint layer, in place of the shared ones; may be left out |

### plants — Grass, flowers, bushes, trees and rocks planted by rules on a terrain (World)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `ground` | null or item id | `null` | The terrain item to plant on; null takes the first terrain |
| `seed` | whole 0 to 4294967295 | `1` | Seed that changes every plant's place |
| `grass_reach` | number 0.0 to 10000.0 m | `110.0` | Metres from the eye that grass grows |
| `grass_chunk` | number 1.0 to 1000.0 m | `36.0` | Metres along a grass chunk |
| `grass_budget` | whole 0 to 1000 | `2` | Grass chunks grown in a picture |
| `plant_reach` | number 0.0 to 100000.0 m | `620.0` | Metres from the eye that plants grow |
| `plant_chunk` | number 1.0 to 10000.0 m | `96.0` | Metres along a plant chunk |
| `plant_budget` | whole 0 to 1000 | `4` | Plant chunks grown in a picture |
| `wind` | number 0.0 to 10.0 | `1.0` | How strongly grass bends in the wind |
| `rules` | list of group { kind variant layer height slope flow curve density spacing cluster_scale cluster_cover low_size high_size density_map density_low density_high prefab } | `[]` | What grows where |
| `collider_reach` | number 0.0 to 1000.0 m | `48.0` | Metres from a walker that trunks and boulders become solid; 0 makes none; may be left out |
| `collider_chunk` | number 1.0 to 1000.0 m | `24.0` | Metres along a collider chunk; may be left out |
| `collider_budget` | whole 0 to 1000 | `2` | Collider chunks built in a picture; may be left out |

### water — A body of water: sea, basin or river, with waves and how it looks (World)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `kind` | one of sea, basin, river | `"sea"` | The shape of the water body |
| `level` | number -10000.0 to 10000.0 m | `0.0` | Water height in the world for a sea or basin |
| `size` | 2 numbers m | `[64.0,64.0]` | Basin width and depth |
| `points` | list of 3 numbers m | `[]` | River control points: x, water level, z, from source to mouth |
| `half` | number 0.01 to 1000.0 m | `2.0` | Half width of a river |
| `flow` | number 0.0 to 100.0 m/s | `1.0` | Metres a second that a river runs |
| `waves` | one of calm, sea, lake, river | `"sea"` | The kind of waves |
| `seed` | whole 0 to 4294967295 | `1` | Seed of the waves |
| `wave_height` | number 0.0 to 100.0 m | `0.5` | Metres of the waves |
| `shallow` | linear colour | `[0.02,0.075,0.082]` | What shallow water scatters back |
| `deep` | linear colour | `[0.003,0.018,0.032]` | What deep water scatters back |
| `murk` | linear colour | `[0.34,0.085,0.05]` | What a metre of water takes from light |
| `foam` | linear colour | `[0.82,0.86,0.88]` | Colour of foam |
| `roughness` | number 0.001 to 1.0 | `0.07` | Surface roughness of the water |
| `shore_depth` | number 0.001 to 100.0 m | `0.1` | Metres of depth over which shore foam fades |
| `distortion` | number 0.0 to 10.0 | `0.55` | How far the normal bends what is seen through water |
| `caustic` | number 0.0 to 10.0 | `0.55` | Strength of light patterns on the bottom |
| `ripple` | number 0.0 to 10.0 | `1.0` | Strength of fine ripples |
| `foam_amount` | number 0.0 to 10.0 | `1.0` | How much foam shows |
| `crest_foam` | number 0.0 to 1.0 | `0.35` | Foam on tall wave crests, 0 to 1 |
| `flow_foam` | number 0.0 to 1.0 | `0.7` | Foam streaks in a running river |
| `deep_distance` | number 0.01 to 1000.0 m | `12.0` | Metres at which water takes its deep colour |
| `detail` | one of low, medium, high | `"high"` | How much work the water takes |

### effect — A particle effect: fire, smoke, blasts, weather, spray, mist, leaves, fireflies and more (Visual)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `preset` | one of fire, fire_glow, smoke, sparks, embers, explosion, explosion_sparks, explosion_smoke, shockwave, dust, magic, rain, rain_splash, ripple, snow, splash, spray, mist, motes, leaves, spores, fireflies, wisps, custom | `"fire"` | The ready-made effect, or custom for the fields below |
| `rate` | number 0.0 to 100000.0 | `1.0` | Multiplier of the preset's birth rate, or particles a second for custom |
| `burst` | whole 0 to 100000 | `0` | Extra particles made at once when the effect starts |
| `duration` | number 0.0 to 100000.0 s | `0.0` | Seconds the emitter lasts; 0 keeps the preset's own |
| `shape` | one of point, sphere, cone, box | `"point"` | Where custom particles appear; may be left out |
| `life` | 2 numbers s | `[0.6,1.2]` | Shortest and longest seconds a particle lives; may be left out |
| `speed` | 2 numbers m/s | `[0.8,1.6]` | Shortest and longest metres a second along its direction; may be left out |
| `size` | 2 numbers m | `[0.45,0.05]` | Metres across at birth and at death; may be left out |
| `start_color` | 4 numbers | `[1.0,0.55,0.15,1.0]` | Linear colour and alpha at birth; may be left out |
| `end_color` | 4 numbers | `[0.9,0.15,0.02,0.0]` | Linear colour and alpha at death; may be left out |
| `glow` | number 0.0 to 100.0 | `4.0` | Brightness multiplier of the colour; may be left out |
| `shape_radius` | number 0.0 to 10000.0 m | `0.3` | Metres across the ball or cone's base; may be left out |
| `angle` | number 0.0 to 180.0 deg | `15.0` | Half-angle in degrees of the cone particles head in; may be left out |
| `box_size` | 3 numbers m | `[1.0,1.0,1.0]` | Full width, height and depth of the box; may be left out |
| `gravity` | number -1000.0 to 1000.0 m/s2 | `0.0` | Metres a second squared pulling down; may be left out |
| `drag` | number 0.0 to 100.0 | `0.0` | Share of speed lost a second; may be left out |
| `turbulence` | number 0.0 to 100.0 | `0.0` | Strength of wandering acceleration; may be left out |
| `blend` | one of add, alpha, lit, flame | `"add"` | How particles mix with the picture: add light, cover it, take the light of the scene as smoke does, or burn; may be left out |
| `max_particles` | whole 0 to 100000 | `400` | Most particles this emitter keeps alive at once; may be left out |
| `world_space` | true/false | `true` | Whether particles stay behind when the emitter moves; may be left out |
| `seed` | whole 0 to 16777216 | `1` | Seed of this emitter's own particle pattern; may be left out |

### sound — A sound played at the item's place, once or looping (Audio)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `file` | path ending .wav, .ogg, .flac, .mp3, .qoa | `""` | The sound file; empty means none chosen |
| `volume` | number 0.0 to 4.0 | `1.0` | Loudness as a factor of the file's own |
| `pitch` | number 0.25 to 4.0 | `1.0` | Playback speed, which also raises or lowers pitch |
| `looping` | true/false | `true` | Repeat for ever |
| `autoplay` | true/false | `true` | Start playing when it is ready |
| `spatial` | true/false | `true` | Heard from the item's place, fading with distance |
| `reach` | number 0.1 to 1000.0 m | `4.0` | Metres within which a spatial sound plays at full volume |
| `channel` | one of effects, ambience, voice, music | `"effects"` | Which kind of sound it is |

### springs — Hair, tails, ears, straps and cloth that swing on a figure (Visual)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `strands` | list of group { first last swings calm air gravity radius most } | `[]` | Chains of joints that swing |
| `capsules` | list of group { joint from to radius } | `[]` | Parts of the body that strands stay out of |

### level — Another level file placed in this level, with changes applied to it (Play)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `file` | path ending .level.json | `""` | The nested level file; empty means none chosen |
| `changes` | list of group { item part field place value } | `[]` | Changes to items of the nested level |

### lamp — A light that shines from the item (Light)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `kind` | one of ball, spot | `"ball"` | Shapes its light |
| `color` | linear colour | `[1.0,1.0,1.0]` | Linear colour of the light |
| `lumens` | number 0.0 to 1000000000.0 lm | `800.0` | Luminous power in lumens |
| `reach` | number 0.01 to 1000000.0 m | `10.0` | Distance at which its light ends |
| `radius` | number 0.0 to 10000.0 m | `0.03` | Size of its shining surface |
| `shadows` | true/false | `false` | Whether it casts shadows |
| `toward` | 3 numbers direction | `[0.0,-1.0,0.0]` | Direction a spot shines, in the item's space |
| `inner` | number 0.0 to 3.1415927 rad | `0.4` | Half-angle of a spot's full cone |
| `outer` | number 0.0 to 3.1415927 rad | `0.8` | Half-angle where a spot's cone ends |

### sun — The sun that lights the scene (Light)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `to_sun` | 3 numbers direction | `[0.3,0.8,0.5]` | Unit vector in the world from the ground toward the sun |
| `illuminance` | number 0.0 to 200000.0 lx | `9000.0` | Light falling on a surface facing the sun |
| `color` | linear colour | `[1.0,1.0,1.0]` | Linear colour of the sunlight |
| `shadows` | true/false | `true` | Whether the sun casts shadows |
| `shadow_distance` | number 1.0 to 1000000.0 m | `40.0` | Distance that shadows cover |
| `by_time` | true/false | `false` | Take direction, colour and strength from hour, day and latitude; editing those turns this on, editing the sun itself turns it off; may be left out |
| `hour` | number 0.0 to 24.0 h | `12.0` | Hour of day for the sun when by_time is on; may be left out |
| `day` | number 0.0 to 365.25 d | `172.0` | Day of year for the sun when by_time is on; may be left out |
| `latitude` | number -90.0 to 90.0 deg | `50.0` | Latitude on earth for the sun when by_time is on; may be left out |

<!-- kinds:end -->

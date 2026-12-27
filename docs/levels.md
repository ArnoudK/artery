# Levels

`artery.level` reads and writes levels: files called `level.json` or ending in `.level.json`. `artery.play` puts them on a stage.

- [The file](#the-file): format, units, faults
- [Scripts of actions](#scripts-of-actions): atomic JSON scripts and undo transactions
- [What the tables leave out](#what-the-tables-leave-out): behaviour of each kind
- [Own shaders](#own-shaders), [Rig files](#rig-files), [Other files](#other-files)
- [Large levels](#large-levels), [From game2](#from-game2)
- [Every kind and field](#every-kind-and-field): the reference, from `kinds()` in `artery.play`

## The file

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

| Member | Holds |
| --- | --- |
| `id` | 16 small hex digits, never all 0, never changed |
| `parent` | id of another item, or `null`; no rings |
| `at`, `turn`, `scale` | place in the parent: metres, unit quaternion `x y z w`, factors |
| `parts` | at most one part of each kind |

- The writer puts each part on its own line, and the same level always gives the same text.
- Metres, seconds, kilograms and radians, except where a field says otherwise. Right-handed, Y up; cameras look along -Z, figures along +Z.
- Colours are linear and not below 0. Lamps are in lumens, the sun in lux, emission in kilonits.
- Files are named by their path within the project, with `/` and without `..`.
- A missing, unknown, repeated or out-of-range field is refused. Fields marked "may be left out" then hold their first value.
- An empty file field means none chosen. `Set.problems` gives the reason, such as `no model chosen`, and the item shows a marker. So does a file that is missing or broken.
- A game adds its own kinds to the same `artery.level.Kinds`.
- **Faults & schema:** every fault names item name + id, part, field, value found and allowed range/choices, with `"did you mean '…'?"` for near-matches. `Kinds.schema_json()` dumps all kinds, fields, types, units, bounds, choices and defaults as deterministic JSON (`Tools › Copy Part Schema` in the editor).

## Scripts of actions

`artery.level.run_script(mut editing, kinds, text, dry_run)` runs a deterministic JSON script (`{"name"?, "note"?, "seed"?, "actions": [...]}`) atomically and returns a `Report` (`Report.json()`). `Editing.begin(name)`, `commit()` and `abort()` group edits into one logical undo step (nested transactions flatten; any inner `abort` rolls back to the outermost `begin`).

| `do` | Members (`?` optional) |
| --- | --- |
| `add` | `name`, `parent?`, `at?`, `turn?`, `scale?`, `parts?`, `id?`, `as?` |
| `remove` | `target` (removes subtree) |
| `rename` | `target`, `to` |
| `move`, `turn`, `scale` | `target`, `to` or `by`; `move` takes `space?`: `parent` or `world` |
| `set_transform` | `target`, `to` or `by` (`at`, `turn`, `scale`) |
| `reparent` | `target`, `parent` (`null` for root), `keep?`: `world`, `local`, `nothing` |
| `set_part`, `remove_part` | `target`, `part`, (`value` on `set_part`; missing optional fields use kind defaults) |
| `set_field` | `target`, `part`, `field` (e.g. `layers[0].count`), `value` |
| `duplicate` | `target`, `by?`, `name?`, `as?` (preserves internal refs in subtree) |
| `group` | `target`, `name`, `parent?`, `at?`, `as?` |
| `assert` | `target` or `where`; `exists?`, `part?`, `field?`, `equals?`, `count?` |
| `query` | `target` or `where`; `part?`, `field?`, `as?` |
| `inspect` | `target` or `where`; `as?` |

- `target` accepts a unique name, 16-hex id, `$handle` from `as`, or a list of them. `where` filters by `name` (with `*`), `part`, `under`. `turn` accepts `[x, y, z]` degrees or `[x, y, z, w]` quaternion.
- `Report.json()` returns `ok`, `dry_run`, `actions`, `created`, `touched`, `queries`, `faults`, plus `step`/`summary` or `failed` (0-based index)/`error`. Any failure rolls back completely.
- From a shell, without a window: `build/studio FOLDER --level PATH --script FILE [--dry-run]` ([the editor](editor.md#scripts-without-a-window)).

## What the tables leave out

### Light

- **surroundings**: `sky` = `air` follows air and time; `fade` blends `zenith`, `horizon` and `ground`. Choosing a `mood` in the editor fills every field; `mood` only records the choice.
- **sun**: one is enough; the last applied wins. `by_time` takes direction, colour and strength from `hour`, `day` and `latitude`, else `to_sun`, `illuminance` and `color` count. The editor switches `by_time` by which of them you edit.
- **lamp**: `ball` shines to all sides, `spot` along `toward`. Narrowing a spot does not make it brighter.
- **light_grid**: at most one in a level; two are a fault. The item is its centre; the box keeps to the world axes whatever the item's turn or scale.
  - Outer probes are centres of outer cells: keep them half a `spacing` inside the walls and above the floor. Outside the box light fades back to the sky.
  - Probes inside solid shapes are left out. A few probes update each picture, so big boxes follow changes slowly.
  - A room 5 m × 3 m × 5 m: `"light_grid":{"spacing":1,"across":5,"high":3,"deep":5}` at its centre.
  - With none, the first camera gets 4 × 3 × 4 probes wherever there is a floor and a ceiling within 8 m; open sides reach 3 m. It is fitted again after 1 m of travel or an edit. Place one by hand for courtyards, tall halls and connected rooms.
- **environment_volume**: blends over the light inward from its edge, in ascending `priority`. Local fog density is `3 / fog_end`.

### Looks

- **shape**: a `block` and a `plane` repeat a texture once a metre; a `ball`, `cylinder`, `capsule` and `cone` wrap it once around.
- **paint**: `texture` multiplies `color`, and its alpha is the surface's. Pictures are resampled to the colour texture's size, or the first map's. The item shows once all are loaded.
- **paint**, **model** and **prop** share the folded `Finish` fields, from `coat` to `unlit`. Any `glass` above 0 draws through and bends what lies behind.
- **toon**: works on shapes, models and figures and with all lights. Ink goes round silhouettes, thinner at folds and overlaps, and is hidden by what stands in front. Without this part it costs nothing.
- **model**: `details` go by increasing `distance`.
- **prop**: made from `kind`, `seed` and `wear`, with no file ([Props](design.md#props)). Items alike in these and in `Finish` share one mesh; `color` may differ and tints the main material alone: the timber, the stone, a cottage's plaster, or a stump's bark. `cliff_outcrop` is a ledge some 5 m long and 2.5 m high with a flat top to walk on: its face looks along +Z, and its back goes into a slope. `ruin_arch` leaves a way of 1.9 m free along Z and is whole at `wear` 0; from about 0.4 its ring may have fallen in. `hollow_stump` spreads its roots over some 3 m.
  - It stands on the item's origin with its front along +Z. `stone_bridge` (8 m), `timber_fence` and `stone_wall` (3 m each) run along X, and fences and walls join end to end. A bridge reaches 1.2 m below the ground and leaves 4.8 m open.
  - `mossy_boulder` (some 2 m), `stone_arch` (3.5 m along X and as high, 2.2 m open) and `standing_stone` (2.3 to 3 m high, rings cut in its front) reach 0.16 m below the ground, so they may stand on a slope. Moss covers a boulder at any age, and the other two only as they get older.
  - `solid` gives it fixed boxes and cylinders. With a `body` part these move with it. `nav_agent` walks over bridges and in at cottage doors.
  - It gives no light itself. A lantern's flame is at 0.62, 2.14, 0; put a `lamp` there on a child item. A fire wants a `lamp` and an `effect` too.
- **figure**: `pieces` ride the skeleton by joint name; a joint of another name keeps its rest pose. Bodies with character extras need a `.shapes` file beside each model, and `morphs` then names creator shapes too ([Characters](characters.md)).
  - `height` above 0 scales it with its feet at the item's origin.
  - `soft_stacks`: groups of at least two names, each name in one group only. Where the sum of the moves is longer than the longest, only half the excess counts.
  - On a `walker`, a `clip` with a number `speed` above 0 (m/s) in its glTF animation extras plays as fast as the walker goes, for the body's own legs (`Character.pace`). The field `speed` multiplies that. A rig keeps its own rates, corrected for longer or shorter legs.
  - `Set.look_at(item, .Some(place))` turns eyes (25° aside, 18° up, 20° down), then head, neck and chest; `.None` stops. It needs `Chest`, `Neck`, `Head`, `Eye.L` and `Eye.R`.
- **appearance**: see [Pins](characters.md#pins-the-appearance-part). A `figure` on the same item then gives only `rig`, `clip`, `speed` and `start`, and own `shaders`.
- **springs**: only for joints the model does not mark with `bounce`; a strand over a marked joint is a fault.

### Physics and play

- **camera**, **follow**: the first of a level fills picture 0. `follow` sits `distance` behind at `pitch` above the pivot, and stays out of walls.
- **collider**, **body**: a collider without a body is `fixed`. `mass` 0 takes the mass from volume and density. `one_way` holds only what comes against its direction.
- **walker**: a game sets its wish, jump and crouch.
- **motion**, **path_walker**, **nav_agent**: moved by `Set.step(stage, seconds)`, which a game calls in each fixed step before its own logic.
- **motion**: the item starts at its place, and the circle's centre lies `orbit_radius` along world -X of it. Editing the part or moving the item starts it anew.
- **path_walker**, **nav_agent**: need a `walker` on the same item. They avoid each other and all other walkers.
- **nav_agent**: `Set.navigate(stage, item, goal)` asks for a path; `Set.navigation(item)` says `idle`, `moving`, `arrived` or `unreachable`. Floors come from terrain and fixed box colliders, the body shape from `walker`. `profile` only filters links.
- **nav_link**: `walk` goes straight, `jump` follows an arc, `climb` goes up or down and then across.
- **tags**: `Set.tags(item)` gives them; `Set.items(kind)` gives the items that have a kind.
- **level**: another level at this item's place, to any depth. Its items are shown and picked as this one. A file that includes itself is refused. Each of `changes` is one of:

| Set | To |
| --- | --- |
| `item`, `place` = `at`, `turn` or `scale` | change that part of the item's place |
| `item`, `part`, `field` | change one field |
| `item`, `part`, empty `field` | replace the whole part with an object |

`value` is JSON as text, and unused members stay empty.

### World

- **terrain**: lies round the world origin; the item's place does not move it. The world is `256 * 2^levels * spacing` metres wide. `nodes` is a power of two.
  - Each of `rules` has `layer` 0 to 7, the bands `height`, `slope`, `flow` and `curve` (each `low`, `high`, `soft`), `patches`, `cover` and `strength`.
  - `layers` replaces the shared looks from layer 0 on, up to eight; those left out keep theirs.
- **plants**: need a terrain. Each of `rules` has:

| Field | Meaning |
| --- | --- |
| `kind` | `grass`, `flower`, `bush`, `tree`, `rock` or `prefab` |
| `variant` | [the species](design.md#scatter), 0 to 17 |
| `layer` | ground layer, 255 for any |
| `height`, `slope`, `flow`, `curve` | bands of `low`, `high`, `soft` |
| `density`, `spacing` | count a square metre, least metres apart |
| `cluster_scale`, `cluster_cover` | metres across patches, share they cover |
| `low_size`, `high_size` | metres tall, or the scale of a prefab |
| `density_map`, `density_low`, `density_high` | picture whose red scales growth, from none at low to full at high |
| `prefab` | level file copied on the ground and tilted with it, for `kind` = `prefab`; follows `plant_reach`, `plant_chunk`, `plant_budget` |

- Trunks, boulders and the woody cores of bushes (species 3, 4 and 9) become solid within `collider_reach` of walkers. Ferns, reeds, and bushes low enough to step over do not.
- **water**: `sea` lies at `level`, `basin` is an ellipse of `size` round the item, `river` runs through 2 to 1024 world `points`. The same `seed` gives the same waves.
- **effect**: plays at the item's place and turn. Fields from `shape` on count only for `preset` = `custom`. `blend`: `add` gives light, `alpha` covers, `lit` takes sun, lamps and shadows, `flame` burns.
- **sound**: loudness halves with each doubling of distance beyond `reach`.

## Own shaders

A `paint` names one `shader` with `shader_properties`. `shaders` on `model`, `figure` and `appearance` has one entry per `material` name. A file is WGSL with one `surface` function:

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

| Property | In WGSL | Declared as | At most |
| --- | --- | --- | --- |
| `color` | `vec4f` | 3 or 4 values from 0 to 1; levels set RGB, alpha 1 | 4 |
| `float` or `number` | `f32` | a value, optional `range(min, max)` | 8 |
| `texture` | `sample_NAME(uv)`, `sample_NAME_level(uv, level)` | a quoted picture path | 4 |

| Line or function | Does |
| --- | --- |
| `// mode holes`, `through` or `add` | cutout, see-through or additive drawing |
| `// double_sided` | draws both sides |
| `fn bend(p: Placed, props: ShaderProps) -> vec3f` | moves the vertex's world place, in every pass |
| `shader_time()`, `shader_wind()` | seconds since the start, wind in m/s |
| `shader_depth(p)` | metres in front of the eye |
| `shader_scene_depth(p)` | metres to the solid scene behind a see-through pixel, else `1e6` |
| `p.world`, `p.at` | place in the world and in the picture |

- `base` is the surface as the paint or the model's material makes it.
- An entry of `shader_properties` has `name`, `kind` (`number`, `color`, `texture`) and the value under that name. Unset properties keep the file's defaults.
- Wrong names, kinds, ranges, materials or declarations are faults with the line. A shader that does not compile is too: a `paint` then draws only a marker; others keep the last good shader or their own surface. Mended files load live.
- On models and figures an own shader drops the occlusion map, to fit WebGPU's texture limit.

Ready-made in `demos/studio/assets/shaders/`, side by side in `shaders.level.json`; the files declare the ranges:

| File | Look | Properties |
| --- | --- | --- |
| `rim_glow.wgsl` | glowing silhouette edges | `rim_color`, `rim_power`, `glow`, `pulse_speed`, `pulse_depth` |
| `hologram.wgsl` | through, bends: scanlines and glitches | `color`, `scan_density`, `scan_speed`, `glow`, `glitch`, `opacity` |
| `force_field.wgsl` | through: hexagons, bright where it meets solids | `color`, `edge_color`, `hex_scale`, `edge_width`, `pulse_speed`, `glow` |
| `dissolve.wgsl` | holes with char and embers | `edge_color`, `amount`, `edge_width`, `scale`, `glow`, `pulse` |
| `lava.wgsl` | crust over glowing cracks | `hot_color`, `mid_color`, `crust_color`, `scale`, `flow_speed`, `heat`, `depth` |
| `ice.wgsl` | through: refraction, cracks and frost | `tint`, `deep_color`, `crack_scale`, `frost`, `depth`, `thickness` |
| `wind_cloth.wgsl` | bends: cloth in the wind, pinned at `v = 0` | `strength`, `speed`, `frequency`, `flutter`, `sheen_strength` |
| `scrolling_screen.wgsl` | monitor with scrolling glyphs | `screen_color`, `bg_color`, `scroll_speed`, `scale`, `glow`, `scanlines`, `screen_tex` |

## Rig files

`figure.rig` names a `.rig.json` with `parameters`, `clips` and `layers`, each empty when left out. Wrong types and unknown names are refused.

```json
{"parameters": [{"name": "speed", "ease": 0.15}],
 "clips": [{"name": "Survey", "loops": true},
  {"name": "Walk", "loops": true, "marks": [{"name": "left", "at": 0.3, "beat": true}], "root": {"joint": "hips"}}],
 "layers": [{"name": "all", "states": {"first": "move", "states": [
  {"name": "move", "plays": {"space": {"x": "speed", "points": [{"clip": "Survey", "x": 0}, {"clip": "Walk", "x": 1.4}]}}}]}}]}
```

| Object | Required | May be left out, and then holds |
| --- | --- | --- |
| parameter | `name` | `start` 0, `ease` 0 (seconds a change takes) |
| clip | `name` | `loops` false, `tolerance` 0.002, `marks` none, `root` null (stays in place) |
| mark | `name` | `at` 0, `beat` false |
| root | `joint` | `even` true, `turns` true |
| layer | `name`, `states` (a machine) | `mask` none, `adds` false, `weight` null (all of it), else a parameter |
| mask entry | `joint` | `weight` 1, `soft` 0 (whole) |
| machine | `first`, `states` | `changes` none |
| state | `name` | `plays` null (lower layers show), `speed` 1, `speed_by` null, else a parameter |
| space | `x`, `points` | `y` null, `together` `"beats"`, or `"share"` |
| point | `clip`, `x` | `y` 0 |
| change | `to` | `from` null (any), `when` none, `after` 0, `at` null, `how` `{"smooth": 0.3}`, `start` `"beginning"`, `priority` 0 (whole), `interrupt` `"always"`, `again` false |
| condition | `parameter`, `is` | `value` 0 |

- `plays`: null, a clip name, `{"clip": …}`, `{"space": …}` or `{"machine": …}`.
- `how`: `smooth` or `fade`, in seconds. `start`: `"beginning"`, `"in_step"` or `{"at": 0.5}`. `interrupt`: `"always"`, `"by_higher"` or `"never"`. `is`: `above`, `below`, `on`, `off` or `fired`.
- A game sets parameters with `Stage.set`.

## Other files

| File | Form |
| --- | --- |
| Models | glTF 2.0, `.glb` or `.gltf` with buffers and images beside it; every node is a joint |
| Pictures | PNG or JPEG, decoded to RGBA8; `paint.texture` and shader pictures also WebP |
| Sounds | WAV, FLAC, Ogg Vorbis, MP3 or QOA, read as they play |
| Terrain | `folder/<level>/<x>_<z>.ground`, written by `artery.terrain.Tile.write` |

A `.ground` tile is `AGT1`, then zlib data for 272 × 272 samples with a border of 7: heights in steps of 0.03125 m from -512 m, as 16-bit differences from a neighbour predictor; one hole bit a sample; eight bytes a sample for layers 1 to 7 and wetness.

## Large levels

- `Set.follow` with the touched ids touches only those items. Among 10,000 items, moving one costs about 1.4 µs, a picture 62 ns, a changed paint 35 to 100 µs, and removing 5,000 at once 4 ms.
- `OnLevel` takes in `LOAD_CHUNK` (256) items a step, so 10,000 open over 40 steps, with `OPEN_WORK` (1,000,000) a frame until the game steps, then `Stage.work`. Work is bounded by counts, not time.
- Clips, tangents and the pictures of particles are made in steps of the same work, so none makes a frame long. In a game, effects wait for their pictures; a shot makes those at once.
- `Set.loading` goes from 0 to 1. A `LevelGame` can show it in `draw`; its `step` begins at 1.
- Removed or changed figures, water and terrain give back their GPU memory.

## From game2

game2 uses degrees for cameras, motion and lights, radians for physics, and sRGB colours. Turn angles into radians, except in fields in `deg`, and colours into linear. Sizes are full extents in both.

| game2 | Here | Changes |
| --- | --- | --- |
| `core.primitive_mesh` | `shape` | cube becomes `block` |
| `core.material` | `paint` | alpha of `base_color` → `alpha`; `emissive` × `emissive_strength` → `emission` in kilonits; `base_color_texture` → `texture`; `alpha_mode` → `alpha`, `alpha_cutoff` or `additive` |
| `core.toon` | `toon` | `outline_thin` and `outline_inner` are new |
| `core.model` | `model`, `figure` | animated models use `figure` |
| `core.point_light`, `core.spot_light` | `lamp` | `intensity` → `lumens`, `range` → `reach`; the spot's -Z → `toward` |
| `core.directional_light` | `sun` | -Z → `to_sun`; no cascades |
| `core.environment` | `surroundings` | exposure EV → factor; no AO setting, temperature or environment map |
| `core.environment_volume` | `environment_volume` | no `fog_color`, `fog_start` or `reverb` |
| `core.camera`, `core.follow_camera` | `camera`, `follow` | no far plane; the game drives the orbit |
| `core.character` | `walker` | step height → `stair`; layer names → bits |
| `core.collider`, `core.rigid_body` | `collider`, `body` | dynamic, kinematic, static → `moving`, `carried`, `fixed`; restitution → `bounce`; layer names → bits |
| `core.bounce` | `bounce` extras, `springs` | no overall amount or per-bone settings |
| `core.terrain` | `terrain` | layer 1 becomes index 0 of `layers` |
| `core.foliage`, `core.scatter` | `plants` | paint maps → `density_map`; a pool → one rule per prefab |
| `core.water` | `water` | its place → the item's |
| `core.particle_emitter` | `effect` | use a preset or `custom`; gravity pulls down |
| `core.sound` | `sound` | play-on-start → `autoplay` |
| `core.appearance` | `appearance` | [character files](characters.md#character-files) |
| `core.shape_keys` | `figure` | `morphs`, by name |
| `core.motion` | `motion` | spin in rad/s; the rest unchanged |
| `core.nav_agent`, `core.nav_link` | `nav_agent`, `nav_link` | the body shape comes from `walker` |
| `core.tags` | `tags` | none |
| `core.animator` | `figure.rig` | only in part, see [Rig files](#rig-files) |
| `core.prefab_instance` | `level` | nested levels, with `changes` |
| `core.soft_body`, `core.world_streaming` | none | |

## Every kind and field

`First` is what a newly added part begins with. `kinds_markdown()` in `play/kinds.blood` writes what follows, and a test compares them: change the kinds, not the text.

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

### prop — A thing for outdoors, made from a kind and a seed, with no file (Look)

| Field | Form | First | Help |
| --- | --- | --- | --- |
| `kind` | one of stone_bridge, timber_fence, stone_wall, ruin_pillar, crate, barrel, lantern_post, signpost, bench, stone_well, campfire, cottage, mossy_boulder, stone_arch, standing_stone, cliff_outcrop, ruin_arch, hollow_stump | `"crate"` | What it is |
| `seed` | whole 0 to 4294967295 | `0` | Another number makes another one of its kind; items that are alike share one mesh |
| `wear` | number 0.0 to 1.0 | `0.35` | Age, from 0 for new to 1 for cracked and mossy, in steps of a sixteenth |
| `color` | linear colour | `[1.0,1.0,1.0]` | Linear colour that its main material is multiplied by |
| `solid` | true/false | `true` | Whether one bumps into it and can stand on it |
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
| `wind` | number 0.0 to 10.0 | `1.0` | How strongly grass, bushes and trees bend in the wind |
| `rules` | list of group { kind variant layer height slope flow curve density spacing cluster_scale cluster_cover low_size high_size density_map density_low density_high prefab } | `[]` | What grows where |
| `collider_reach` | number 0.0 to 1000.0 m | `48.0` | Metres from a walker that trunks, boulders and bushes become solid; 0 makes none; may be left out |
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

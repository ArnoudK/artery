# Levels

A level is a `.level.json` file that `artery.level` reads and writes: `{"version": 1, "items": [...]}`. An item has an `id` of 16 hex digits that never changes, a `name`, a `parent` or `null`, `at` (metres), `turn` (a unit quaternion `x y z w`), `scale` and `parts`, an object with one member for each kind of part it has. Every part stands on a line of its own, so changes read well in git. Files are named by their path within the project. A missing, unknown or out-of-range field is refused. A file field may be empty, meaning none is chosen yet; then `Set.problems` says `no model chosen` and the item shows a marker.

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

## model

A glTF model (`.glb` or `.gltf`), with coarser models for distance. The model shows in the item's space. A missing or broken file shows a magenta marker and puts the reason in `Set.problems`.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `file` | path ending `.glb` or `.gltf` | | the model |
| `details` | list of groups | | coarser models: `file` and the `distance` (m) from the eye at which each takes over, in increasing distance |
| `draw_distance` | number | m | beyond this it is not drawn; 0 draws at any distance |

## figure

A model posed by clips and a state machine, with morph weights and clothing models that ride on the same skeleton. The skeleton is the model's nodes. Morph weights are given by the morph names in the model. A garment is a `.glb` or `.gltf` model whose joint names match the figure's; its nodes take the figure's pose by name. (The `artery.character` package will join here for fitted garments and helper bones.)

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `file` | path ending `.glb` or `.gltf` | | the figure's model; empty means none chosen |
| `height` | number | m | metres from feet to top; 0 keeps the model's own size |
| `rig` | path ending `.rig.json`, or `null` | | the clips and state machine; null plays `clip` or rests |
| `clip` | text | | a clip of the model to loop when there is no `rig`; empty rests |
| `speed` | number | | playback speed, 1 as made, 0 holds still |
| `start` | number | s | seconds into the motion at which it begins |
| `morphs` | list of groups | | `name` of the morph and its `weight` |
| `pieces` | list of file paths | | clothing models that ride the same skeleton |

A rig file is JSON with `parameters`, `clips` and `layers`:

- `parameters` are `{"name": "speed", "start": 0, "ease": 0.15}`. A game sets them with `Stage.set` after finding them on the rig.
- `clips` are `{"name": "Walk", "loops": true, "tolerance": 0.002, "marks": [{"name": "left", "at": 0.3, "beat": true}], "root": {"joint": "hips", "even": true, "turns": true}}`; `root` is `null` for a clip that stays in place.
- `layers` are `{"name": "all", "states": { ... }, "mask": [{"joint": "spine", "weight": 1, "soft": 0}], "adds": false, "weight": null}`. A state machine has `first`, `states` and `changes`. Each state has `name`, `speed`, `speed_by` and `plays`: `null`, a clip name, `{"clip": "Walk"}`, `{"space": {"x": "speed", "y": null, "together": "beats"|"share", "points": [{"clip": "Survey", "x": 0}, {"clip": "Walk", "x": 1.4}]}}`, or `{"machine": {...}}`. Each change has `from`, `to`, `when` (`{"parameter": "speed", "is": "above"|"below"|"on"|"off"|"fired", "value": 0.5}`), `after`, `at`, `how` (`{"smooth": 0.3}` or `{"fade": 0.3}`), `start` (`"beginning"`, `"in_step"` or `{"at": 0.5}`), `priority`, `interrupt` (`always`, `by_higher`, `never`) and `again`.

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

## path_walker

A walker that walks to world points in order. It needs a `walker` part on the same item. A game calls `Set.step(stage, seconds)` in each fixed step before its own logic.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `points` | list of 3 numbers | m | world points to walk to, in order |
| `speed` | number | m/s | how fast it walks |
| `turn_rate` | number | rad/s | how fast it turns towards its way |
| `loop` | true/false | | start again at the first point after the last |
| `reach` | number | m | how close it must come to pass a point |

## terrain

Ground around the world origin, drawn with `artery.terrain.Terrain`. The item's own place does not move it. `source` is `country` (a seeded island made in pieces over frames) or `files` (tiles of `folder/<level>/<x>_<z>.ground`). A tile file begins with `AGT1` and holds zlib-compressed heights as 16-bit deviations from a predictor in steps of 0.03125 m from -512 m, a bit per sample for holes, and eight bytes a sample for layers 1 to 7 and wetness; `artery.terrain.Tile.write` makes one.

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
| `rules` | list of rules | | what grows where: `kind` (`grass`, `flower`, `bush`, `tree`, `rock`), `variant`, `layer` (255 any), bands `height`, `slope`, `flow`, `curve`, `density`, `spacing`, `cluster_scale`, `cluster_cover`, `low_size`, `high_size` |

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

A particle effect from the ready presets of `artery.fx`: `fire`, `smoke`, `sparks`, `embers`, `explosion`, `explosion_sparks`, `explosion_smoke`, `dust`, `magic`, `rain`, `snow`, `splash` or `shockwave`. It emits at the item's place and turn.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `preset` | one of the names above | | the effect |
| `rate` | number | | multiplier of the preset's birth rate |
| `burst` | whole | | extra particles made at once at the start |
| `duration` | number | s | seconds it lasts; 0 keeps the preset's own |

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

Hanging strands of joints on a figure that swing like weights on springs: tails, hair, ears, straps and cloth. They apply to the `figure` part on the same item.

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

The sun that lights the scene. One sun part in a level is enough; the last one applied wins.

| Field | Form | Unit | Meaning |
| --- | --- | --- | --- |
| `to_sun` | 3 numbers | direction | unit vector in the world from the ground toward the sun |
| `illuminance` | number | lx | light on a surface facing the sun |
| `color` | colour | linear | colour of the sunlight |
| `shadows` | true/false | | whether shadows cover `shadow_distance`; false keeps only a tiny reach |
| `shadow_distance` | number | m | distance that shadows cover |

## level

Another level file placed inside this one, transformed by this item's place, to any depth. Items inside are shown and picked as this item; bounds include them. A file that includes itself, directly or through others, is refused with a reason. `changes` are applied after reading the nested file, in order.

Each change has `item` (the 16-digit id of an item in the nested level), `part` and `field`, or `place` (`at`, `turn` or `scale`, or empty), and `value` as JSON text. A change with `place` sets a component of the item's place; a change with `part` and `field` replaces that field; a change with `part` and empty `field` replaces the whole part with an object.

| Field | Form | Meaning |
| --- | --- | --- |
| `file` | path ending `.level.json` | the nested level; empty means none chosen |
| `changes` | list of groups | `item`, `part`, `field`, `place`, `value` |

## A full example

```json
{
"version": 1,
"items": [
{"id": "0000000000000001", "name": "ground", "parent": null,
 "at": [0, 0, 0], "turn": [0, 0, 0, 1], "scale": [1, 1, 1],
 "parts": {
  "shape": {"form":"plane", "size":[20, 1, 20]},
  "paint": {"color":[0.3, 0.32, 0.28], "roughness":0.9, "metal":0, "emission":[0,0,0], "alpha":1, "double_sided":false}
 }},
{"id": "0000000000000002", "name": "sun", "parent": null,
 "at": [0, 0, 0], "turn": [0, 0, 0, 1], "scale": [1, 1, 1],
 "parts": {
  "sun": {"to_sun":[0.3, 0.8, 0.5], "illuminance":9000, "color":[1, 1, 1], "shadows":true, "shadow_distance":40}
 }}
]
}
```

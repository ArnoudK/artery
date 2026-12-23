# Levels

A level is a `.level.json` file that `artery.level` reads and writes: `{"version": 1, "items": [...]}`. An item has an `id` of 16 hex digits that never changes, a `name`, a `parent` or `null`, `at` (metres), `turn` (a unit quaternion `x y z w`), `scale` and `parts`, an object with one member for each kind of part it has. Every part stands on a line of its own, so changes read well in git. Files are named by their path within the project. A missing, unknown or out-of-range field is refused.

All lengths are metres, times are seconds, masses are kilograms, angles are radians, and colours are linear light unless a field says otherwise. Axes are right-handed, Y is up, a camera looks along -Z and a figure looks along +Z. The engine only uses real units: lamps in lumens, the sun in lux (stored in kilolux in pictures), light given off in kilonits.

The kinds below are `kinds()` in `artery.play`. A game adds its own to the same `artery.level.Kinds`.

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

# Characters

How to make bodies, garments and hair, and how to offer them as choices.

- **Making models**: [in a level](#in-a-level), [node extras](#node-extras), [garments](#garments-and-hair-pieces), [materials](#materials), [`_DETAIL`](#_detail), [`.shapes` files](#shapes-files), [the viewer](#looking-at-a-body)
- **Offering choices**: [character files](#character-files), [pins](#pins-the-appearance-part), [how a look is rolled](#how-a-look-is-rolled), [saved looks](#saved-looks), [the creator](#the-creator)
- **From code**: [`artery.character`](#from-code)

Metres, radians and seconds. +Y is up, a bone points along its own +Y, and a figure faces +Z. Wrong data is refused with the bone, material or member and the reason.

## In a level

```json
{"figure":{"file":"person.glb","pieces":["base_layer.glb"],"height":1.8,
  "clip":"Walk","start":0.2,"speed":1,"rig":null,
  "morphs":[{"name":"Heavy","weight":0.5}]}}
```

- A body with `driven`, `correctives`, `shape_transform`, `shape_translation` or `bounce` extras needs a `.shapes` file beside itself and beside each piece: the model's name with `.shapes` for `.glb` or `.gltf`.
- A weight can drive joints, baked shapes and live morphs at once. Equal outfits with equal weights share a bake.
- `bounce` parts swing by themselves. A `springs` part is for joints without them.
- Every picture shows bodies in their base layer. A garment that fails to load is a fault, never a reason to draw the bare body.

## Node extras

JSON on glTF nodes. Unknown members are left alone. For each pose the order is `shape_translation` and `shape_transform`, then `driven`, then `correctives`.

### `driven`: helper bones

```json
{"driven": {
  "twists": [{"bone": "ForearmTwist.L", "from": "UpperArm.L", "share": 0.5}],
  "poses": [{"bone": "KneeHelper.L", "from": "UpperLeg.L", "samples": [
    {"direction": [0, 0.94, -0.34], "rotation": [0, 0, 0.7071, 0.7071], "translation": [0, 0.02, 0]}
  ]}]
}}
```

- **Twist**: turns `bone` about its +Y by `share` of the twist from `from` to `bone`. Zero at rest, and continuous past half a turn.
- **Pose**: moves `bone` by where the +Y of `from` points, blended by inverse squared distance and exact at each sample. `direction` is a unit vector, `rotation` a unit quaternion `x y z w`, `translation` metres, all in the rest axes of `from`. Rest, `[0, 1, 0]`, is implied; no direction may repeat.
- Both bones must be joints of a skin that has `bone`. No path to a source may pass through a driven joint.

### `correctives`: morphs for bent joints

```json
{"correctives": [
  {"from": "UpperLeg.L", "axis": "X", "keys": [{"angle": 1.5708, "key": "KneeBend.L"}, {"angle": 2.1817, "key": "KneeFold.L"}]},
  {"from": "Shoulder.L", "axis": "swing", "keys": [{"key": "ArmUp.L", "direction": [0, 0.5, -0.866]}], "neutral": [[0, 0.766, 0.643]]}
]}
```

- **Hinge**, `axis` `"X"` or `"Z"`: strictly increasing `angle`s. A key is 1 at its angle, 0 at its neighbours and linear between; the outermost holds beyond. Negative angles are a side of their own.
- **Swing**: `direction`s are unit vectors as in a driven pose. At rest and at each of `neutral` all keys are 0.
- Each key must be a morph of some mesh of the skeleton. The bone must have a skin, and `from` be in it.

### `shape_transform`, `shape_translation`: joints that shapes move

```json
{"shape_translation": {"key": "LegsLong", "along": 0.04},
 "shape_transform": [{"key": "Heavy", "translation": [0.01, -0.02, 0], "scale": [0.05, 0, 0.05], "turn": [0, 0, 0.1], "reach": 0.1}]}
```

| Member | Times the key's weight |
| --- | --- |
| `along` | metres along the node's rest +Y |
| `translation`, `scale` | added to the node's rest translation (metres, its rest axes) and scale |
| `turn` | turn vector in the parent's axes, laid over the clip's turn; several add softly |
| `reach` | share by which a clip moves the joint farther from its rest place, as hips over longer legs |

- All but `key` may be left out. `shape_transform` also takes `{"entries": [...]}`.
- Where no entry of a node has `reach`, the clip's translation of that node is not used.
- **Adding softly**: the largest move counts in full, what the sum goes beyond it at half.

### `hold`: joints that stay where a clip put them

```json
{"hold": {"while": "Sit", "bones": ["UpperArm.L", "LowerArm.L"], "bend": [0, 0, -1], "on": "UpperLeg.L",
  "by": [{"key": "Heavy", "move": [0, 0.01, 0.03]}]}}
```

While the live morph `while` has weight, the joint keeps the place and turn that the clip gives it on the unchanged body. The clip carries a track for that morph, and the editor offers no slider for it.

| Member | Meaning |
| --- | --- |
| `bones`, `bend` | the two joints that bring it there, and which way their middle goes, in model axes; without them the joint moves itself, as hips do |
| `on` | the joint it lies on, instead of the model; `bones` without `on` make it a foot |
| `slide` | with `bones`: way along which it gives when the limb is too short, in the axes of `by` |
| `tip` | with `bones`: far end in the joint's own axes; turns up to 0.9 radians so that the tip still reaches |
| `by` | moves of its place for shape keys, in metres, in the axes of the model or of `on`; they add softly |

Joints that move themselves come first, then limbs, then what lies on another joint.

### `bounce`, `colliders`: swinging parts

```json
{"bounce": {"stiffness": 140, "damping": 10.5, "drag": 4.8, "droop": 0.14,
  "reach": 0.03, "length": 0.12, "down": [0, -0.71, -0.71], "turn": true, "radius": 0.008},
 "colliders": [{"from": [0, 0.1, 0], "to": [0, 0.35, 0], "radius": 0.06}]}
```

| Member | Meaning |
| --- | --- |
| `stiffness` | pull back to the clip, per second squared, above 0 |
| `damping` | calms motion against the body, per second, from 0 |
| `drag` | calms motion through the air, per second, from 0; 0 when left out |
| `droop` | share of gravity it feels, from 0 |
| `reach` | farthest the tip strays, in metres; flesh (no `radius`) nears it ever more slowly |
| `length` | of the bone along its +Y, above 0 |
| `down` | where gravity points in the bone's rest axes; not zero; the modelled shape already hangs so |
| `turn` | must be `true`; bones that shift instead are not done yet |
| `radius` | ball round the tip kept out of capsules; without it the tip passes through |

- Chains work: parents turn first. Fixed short steps make them the same at any frame rate.
- `colliders` are capsules in their node's space and scale with it. A tip never goes deeper than the clip's own does.
- Soft flesh is `bounce` bones in belly, chest, seat, thighs and upper arms, with skin weight from one parent each.

## Garments and hair pieces

A garment is a glTF model for the same skeleton.

- Nodes join the body's by name; those must carry no mesh, skin, light or camera. Other nodes are added with their extras, so locks and cloth can bring `bounce`, `colliders` and shape keys. Two clips of one name are refused.
- Its `.shapes` file numbers its own meshes and primitives from 0.
- `Tuck…` shape keys, such as `TuckTorso`, pull in what lies under a garment. They act on the pieces below it, never on itself.
- Worn meshes take the body's morph weights by name, unless a clip moves the worn mesh itself.
- A morph such as `Blink*Surprised` is a combination: its weight is always the product of those it names.
- Hair and beards are modular: a short base in one slot, and front, top, side, back and tied pieces in others, that blend into it.

**Hidden skin** goes when baking: triangles whose three corners a garment encloses at rest, or that `Tuck…` keys move over 1 mm.

- Enclosed means that rays in a 35° cone round the normal all meet the inside of a cover within 5 cm. At least a fifth of the cover's joints must be the skin's, or at most two steps from them.
- Hair, see-through materials and anything with `"covers": false` in its material's or node's extras cover nothing.

## Materials

A material's `extras` name one finish. Unknown names, wrong kinds and two finishes at once are refused.

| Extras | For | Needs |
| --- | --- | --- |
| `"hair": true` | hair and beards | roughness in (0, 1]; opaque or masked: `_DETAIL`, `alphaCutoff` in (0, 1) |
| `"surface": "fibre"` | brows, lashes, short hair | roughness in (0, 1] |
| `"skin_wrap": 0.58` | skin; 0 to 1, how far warm light spreads | roughness in (0, 1] |
| `"eye": …` | `sclera`, `limbus`, `iris`, `pupil`, `cornea` | |
| `"surface": …` | `cotton`, `wool`, `knit`, `denim`, `leather`, `silk`, `satin`; `smooth` and `metal` are plain | |

Any part with a normal map needs tangents.

### Hair, brows and lashes

- **Strands** (`OPAQUE` or `MASK`): U runs across the strands and V from root to tip. `baseColorTexture` has strand value relative to white, and feathered strands in alpha, times the alpha of `COLOR_0`. `normalTexture` has the ridges.
- **Hairline cards** (`hair` with `BLEND`): a soft fringe along hairline and temples, without `_DETAIL`.
- **`fibre`**: any alpha mode, no `_DETAIL`. `"sink"` from -0.01 to 0.01 metres sets how far behind its shape a hair is tested for depth; `-0.004` keeps brows on the skin at extreme sliders. Toon gives these hairs no rim or highlight.

### Skin

The shader guesses nothing from position: without maps or `_DETAIL`, gloss and colour stay even.

| Map | Holds |
| --- | --- |
| `baseColorTexture` | redness, undertones and lips, relative to white, so that any skin colour multiplies it |
| `normalTexture` | folds, lip lines, creases; the shader tiles pores, freckles and mottling in this map's `texCoord` |
| `metallicRoughnessTexture` | green: about 0.28–0.38 on nose, forehead and lips, 0.58–0.72 on cheeks, jaw and neck |
| `occlusionTexture` | red: nostrils, ear folds, corners of eyes and mouth |

| Extras, only with `skin_wrap` | Meaning |
| --- | --- |
| `"skin_gloss": "map"` or `"detail"` | requires the roughness map or a `_DETAIL.y` that is not all 0 |
| `"skin_mask": "detail"` | requires `_DETAIL.z` or `w` that is not all 0 |
| `skin_redness`, `skin_shine`, `skin_pores`, `skin_freckles` | 0 to 2; first 1, 1, 1 and 0 |
| `skin_pore_scale` | 0.2 to 5, first 1 |

`Figures.set_skin(id, SkinLook { redness, shine, pores, freckles })` sets the amounts of one instance, 0 to 2: `freckles` is added, the others multiply.

### Eyes

The five parts are materials of their own. The `cornea` is a clear dome that bends what lies behind it (IOR 1.376) over the real gap to a sunk iris. Without one, iris and pupil get a wet shell. The figure's skin material with the most triangles tints the shade on the sclera.

### `_DETAIL`

A `VEC4` of normalised bytes per vertex, kept through splits, dressing, baking and detail levels.

| | Hair | Skin |
| --- | --- | --- |
| `x` | root 0 to tip 1 | thickness: 0 thin ears, lips, lids, fingers; 1 thick |
| `y` | number of its lock | gloss: 0 dull to 1 shiny |
| `z` | depth: 0 scalp to 1 outer lock | redness: 0 neutral to 1 flushed |
| `w` | unused | pores and freckles: 0 smooth to 1 open |

A combed sheet without single locks has 0.5 in `x` and `y`. Skin without `_DETAIL` counts as thick.

## `.shapes` files

Creator shapes, packed. Little-endian:

| Bytes | Holds |
| --- | --- |
| 8 | `SHAPES02` |
| u32 | count of meshes |
| for each mesh: 4 × u32 | mesh index, primitive index, original vertex count, shape count |
| for each shape: u32, bytes | length of its name, then UTF-8 |
| u32 | 0 when moves follow; n for the moves of the n-th shape of this primitive, which must come before |

The moves:

1. u32 count of moved vertices. Nothing follows a 0.
2. f32 step of positions in metres, f32 step of normals, both above 0.
3. Runs of vertices until the count is reached: the gap since the last run (at first vertex 0), then the run's length less one. Both have seven bits a byte, lowest first; the top bit says that more follow.
4. For every 32 moves, the last block having the rest: six i16, the smallest number on each axis, and three bytes with six bit widths of 0 to 15, x in the low half of the first.
5. For every block its bits, each block from a new byte: all x, then all y and so on through position and normal, each number less the smallest, in as many bits as its width says, lowest bit first.

A move is six whole numbers: position x y z in the first step, normal x y z in the second. Times the weight they are added to the vertex; the normal is then normalised and the tangent squared to it. Vertices that glTF splits move together. Trailing bytes, an early end or a vertex out of range are refused. The V5 models use steps of 0.02 mm and 0.004, about 4 bytes a move.

| Name | Means |
| --- | --- |
| `Heavy` | a shape of its own |
| `HairLong*HairTied` | a combination, weighing the product of its shapes; it holds the difference that both together need. All must be in the file, each once. It is never set by name |
| `EyesNarrow>Blink` | added to the live morph `Blink` when baked at that weight, so that narrowed lids still meet. Before `>` may stand a combination of shapes, after it one of morphs. The mesh must have the morph |

## Character files

A `.character.json` lists what may be chosen. Unknown, missing or repeated members and names of nothing are refused. `version` is 1; `bodies` and `slots` are required, all else may be left out. `?` marks what may be left out below. A **template** is a part id in which `{body}` becomes the chosen body's id.

| Top member | Entries |
| --- | --- |
| `id?` | names the file in choice codes |
| `bodies` | `id`, `label`, `file`, `height` `[low, high]`, `weight`, `keys?` (shape weights), `defaults?` (slot → part, or `null` for empty) |
| `slots` | `id`, `label`, `group?`, `view`, `may_be_empty`, `none_weight?`, `parts` |
| `features?` | `id`, `label`, `group?`, `view`, `yaw?`, `pitch?`, `zoom?`, `pick?` (point to click, from the head anchor), `pick_radius?` (0.03) |
| `controls?` | sliders, [below](#controls) |
| `control_budgets?` | `id`, `controls` (two or more), `limit` above 0, `body_limit?` (body → limit) |
| `presets?` | `id`, `label`, `group?`, `controls`, `slots?` (slot → template, `""` or `null` for empty), `weight?` (0, only by hand), `body_weight?` |
| `style_rolls?` | `group`, `keep?` (slots never varied), `style_chance`, `vary_chance` (each: every body → 0 to 1) |
| `slot_sets?` | `weight`, `slots` (slot → template) |
| `part_rules?` | `slot`, `parts?`, `needs`, `allowed?` (templates; empty means any) |
| `colours?` | `id`, `label`, `reaches`, `choices` (linear RGB, 0 to 1), `link_chance?` (1) |
| `colour_links?` | an object: colour id → the colour it follows; no rings |
| `marks?` | skin marks, [below](#marks) |
| `mark_limit?` | most marks that chance turns on at once; 0 for no limit |
| `skin?` | `id` (`redness`, `shine`, `pores`, `freckles`), `label?`, `low`, `high`, `default?`, `roll` `[low, high]`, `chance?` (1); all within 0 to 2 |
| `soft_stacks?` | groups of two or more shapes that add softly; a shape in one group only |

`view` is `body`, `head`, `eyes`, `lower_face`, `face`, `torso`, `waist`, `legs`, `arms`, `feet` or `back`.

### Parts and slots

A part has `id` (unique in the file), `label`, `file`, `bodies`, `weight`, `keys?` and `asks?`.

- **`asks`** sets a shape on the part worn in another slot: `slot`, `shape`, `weight`, and `when?` as `{"slot": id, "filled": true|false}`. It is local to that part and overrides sliders and keys there. Two active asks that disagree, one at an empty slot, or a shape that is not in that part's file fail.
- **`part_rules`**: while one of `parts` (none means all) is worn in `slot`, `needs` must hold a part, one of `allowed` if given. `needs` comes before `slot` in the file. Pins that break a rule fail; rolls keep to it.
- **`slot_sets`**: one set is rolled for each seed. Slots that any set names take its part or stay empty. Pins and body defaults win.

### Controls

| Member | Meaning |
| --- | --- |
| `id`, `label`, `group?` | |
| `feature?`, `subgroup?`, `level?` | place in the creator; `level` is `main` or `detail`; `subgroup` needs `feature` |
| `bodies?` | bodies it is for |
| `low`, `high`, `body_bounds?` | hard bounds, and others for a body |
| `roll?`, `body_roll?` | ranges to roll in, inside the bounds; else all of them |
| `key`, or `negative` and `positive` | one shape with `low` from 0, or two opposing ones over a range that spans 0 |
| `drives?` | `{"control", "factor"}` entries: adds its value times the factor to others; no loops |
| `sides?` | `true` with `offset` (most that a pin may set) and `offset_roll` (0 to `offset`, most that `uneven` rolls): left takes value + offset, right value − offset |
| `uneven_group?`, `uneven_sign?` | with `sides`: controls that lean to one seeded side together; sign 1 or -1 |
| `uneven?` | `true` on at most one control, `low` from 0: how uneven the whole face is |
| `when?` | `slot` and `parts?` (templates): the control counts only while such a part is worn; pinned otherwise it is refused |

- A control needs a key, a pair, `drives` or `uneven`. No shape is driven by two controls, nor may a key be a combination.
- What reaches a control is its own value plus what drives it, held to the bounds.

### Presets and styles

- A preset pins its slots and controls in one action, and undoes in one step.
- A preset with `weight` needs a `group` with a `style_rolls` entry, and sets every slot of that group and no other. A bald style sets them all empty. Every body needs a weighted preset in each rolled group.
- `style_chance` chooses a preset by weight; `vary_chance` then swaps one slot not in `keep` for another fitting part.

### Colours

Each of `reaches` is a material name, or an object with `material` and any of `slot` or `slots`, `where` or `side`.

| Member | Reaches |
| --- | --- |
| `slot` or `slots` | those slots only, else all |
| `side` | `L` or `R`: nodes whose name ends in `.L` or `.R`, such as eyes |
| `where` | a second hair colour: `tips` by metres below the crown and outside the scalp, `roots` within a few centimetres of the scalp, `streaks` on whole locks |

- Two colours may not reach the same material in the same slot, layer and side. Layers lie as streaks, roots, tips over the base.
- A colour replaces the material's own; textures and vertex colours still multiply it. Changing colours needs no new bake.
- An unpinned colour with a link follows it by `link_chance`, else rolls its own.

### Marks

`id`, `label`, `file` (PNG, JPEG, WebP), `view`, `reaches` (material names), `colour`, `opacity`, `chance`, `body_chance?`, `skin_lighten?` and `adjust?`.

- The picture's alpha is the mask. Active marks lie in file order over the material wherever it has texture coordinates. Reaching none is a fault.
- `skin_lighten` 0 to 1 makes the colour that of the colour named `skin`, lifted that share toward white, unless pinned.
- `adjust` has `place` (largest shift across and up, metres on the skin), `size` and `turn` (`[low, high]`), `mirror`, and a tighter `roll` with the same four. Without it the mark is fixed.
- Each connected painted area is moved over the skin as a decal of its own, across seams, and follows the baked shapes.

## Pins: the `appearance` part

| Field | Entries |
| --- | --- |
| `character`, `body`, `seed`, `height` | the file; a body or empty; 0 to 9007199254740991; metres, or 0 to roll |
| `parts` | `slot`, `part` (empty pins the slot empty) |
| `controls`, `control_offsets` | `name`, `value`; `name`, `offset` (left adds, right subtracts) |
| `colours`, `colour_values` | `name`, `choice` (index); `name`, `colour` (free linear) |
| `marks` | `mark`, `on` |
| `mark_colours`, `mark_opacities` | `mark`, `colour`; `mark`, `opacity` |
| `mark_adjusts` | `mark`, `place`, `size`, `turn`, `mirror` |
| `skin` | `name`, `value`: 0 to 2, and within the file's bounds |

Unknown names, values out of bounds, pins given twice, and a colour pinned both ways are faults on the part. A `figure` on the same item gives rig, clip, speed and start; without one the person rests.

## How a look is rolled

- Every choice has a random stream of its own, keyed by its kind and name. Adding a slot or mark changes no other roll, and a seed gives the same bits on desktop and browser.
- For a slot, a pin wins over a body default, then a style's preset, then a slot set, then part weights. For a control, a pin wins over a preset.
- Controls roll in a bell shape across their range, leaders first and driven ones close round what drives them. Then each budget, in file order, scales its unpinned controls toward neutral until the norm of their departures is within `limit`.
- Option keys apply first (body, then parts), then controls.
- One bake is shared by all looks with the same body, parts, weights, marks and stacks. On a change the old figure stands and plays on, with provisional shapes, until the new one is ready.

## Saved looks

| Call | Gives |
| --- | --- |
| `Look.text(look)` | version 3 JSON: `body`, `body_file`, `height`, `pieces`, `slots`, `weights`, `side_weights`, `controls`, `soft_stacks`, `colours`, `materials`, `paints`, `marks`, `skin` |
| `Look.read(text)` | the same look, bit for bit. Reads versions 2 (without `skin`) and 3; refuses anything else |
| `Look.pins(look, file, seed)` | pins that resolve to the same look again; load, copy and paste use it |
| `Pins.code(pins, file)` | a short `artery:` base64url code with version and checksum: the file's `id` and the pins, no paths |
| `Pins.from_code(text, file)` | the pins, checked against `file` |

Every `f32` is written as the eight small hex digits of its bits.

## The creator

`artery.creator` is a panel over a character file, pins and a look. It returns `Action`s; `applied`, `applied_explained` and `diced` turn them into pins. The game or editor owns undo, storage and camera.

- Bodies, presets, parts and marks show as pictures on this very person, always in the base layer. A card whose base layer fails shows its name and the reason instead.
- Parts and sliders that a rule or `when` excludes are hidden. `applied_explained` drops pins that a change makes unfit and says which.
- **Feelings** only preview: glad, angry, sad, surprised, afraid, disgusted and blinking show the morphs `Joy`, `Angry`, `Sorrow`, `Surprised`, `Fear`, `Disgust` and `Blink`. Those a body lacks are left out.
- Pictures are made in small slices, nearest to the view first, in bounded caches. `Previews.failure` tells why one failed.

## From code

| `Character.` | Does |
| --- | --- |
| `new(body)` | checks extras and skeleton |
| `mesh_base(c)` | where the next garment's meshes begin; take it before `dress` |
| `dress(mut c, garment, keys)` | adds a garment with its tuck keys, such as `[("TuckTorso", 1.0)]` |
| `dress_slot(mut c, garment, keys, slot)` | the same, noting the slot for colours |
| `shapes(mut c, mesh_base, Shapes.read(bytes)?)` | adds a `.shapes` file; the body's `mesh_base` is 0 |
| `set_stacks(mut c, stacks)` | shapes that add softly |
| `set_key(mut c, name, weight)` | a shape key, tuck key or morph |
| `set_side_key(mut c, name, left, right)` | one key with two weights, left is +X, blended over the middle 9 mm |
| `set_marks(mut c, marks)` | overlays to bake into the materials |
| `play(c, clip, seconds, mut poses, mut weights)` | samples a clip, then calls `pose` |
| `pose(c, mut poses, mut weights)` | applies all extras |
| `bake(c)` | a `Baking`: on the calling thread, `step(mut b, work)` until `done(b)`, then `(move b).take()` |
| `settle(mut c, baking)` | before `take`: sets a changed body on its own soles, seat and hands |
| `look_key(c)` | equal for characters that can share a bake |
| `pace(c, clip)`, `stride(c)` | metres a second the clip carries this body; how much longer its steps are |
| `stand(c, model)` | box of the baked model as it stands, or none where shapes move no joint |
| `bounce(c)` | swinging parts: `Bounce.swing(mut b, mut poses, place, seconds)` for each picture on fresh poses, `Bounce.rest` after a jump |

- `settle` needs `hold` on hips and feet. Planted feet then stay planted, hips give up to 5 cm, and a body that sits fits its seat and lap. An unchanged body is posed exactly as without it.
- `pace` needs a figure that faces +Z with a joint of each foot on the ground.

## Looking at a body

```sh
blood build character_demo.main --release -o build/character_demo
build/character_demo --assets build/charassets --shot build/char.png 4 1280 720
```

The assets folder holds the `.glb` and `.shapes` files, `fonts/` and `character.txt`:

```
body ID BODY.glb GARMENT.glb BODY.shapes GARMENT.shapes
stack Heavy BellyFull ChestDeep
shape Heavy
expression Joy
shot female_lean arms_up three bones wires Heavy=0.7 Joy=0.8
shot female_lean clip:Walk@0.3 front
```

- `body`: an id, the body, its base layer and both `.shapes`, then any more `MODEL SHAPES` pairs. `stack`, `shape` and `expression` fill the panel.
- `shot`: a body, a pose or `clip:NAME@TIME`, a side (`front`, `back`, `left`, `right`, `three`, by the character's own sides), then `bones`, `wires` and `KEY=VALUE`. At most 10 in a picture.
- Without `--shot` a window opens with sliders for all of it. Drag to turn, wheel to come closer.
- In the browser, build `character_demo_web`, put the files in `assets` beside the page and open `?shot=4&width=1280&height=720`.

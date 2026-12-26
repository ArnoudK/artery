# Characters

A body model carries the rules that make it move in the JSON extras of its glTF nodes, and
creator shapes in a `.shapes` file beside it. `artery.character` reads them, dresses a body in
garments, bakes shapes, and lets a figure pose as its maker meant. Units are metres, radians and
seconds; +Y is up and a bone points along its own +Y.

## Using a character

`Character.new(body)` checks the body's extras and skeleton. Then, in any order:

- `Character.dress(mut c, garment, keys)` joins a garment model and sets its tuck keys;
  `Character.dress_slot(mut c, garment, keys, slot)` also records the appearance slot its
  materials came from, so a colour can reach that slot apart from another with the same material.
- `Character.shapes(mut c, mesh_base, Shapes.read(bytes)?)` attaches a `.shapes` file to the body
  (`mesh_base` 0) or to a garment (`mesh_base` was `Character.mesh_base(c)` before dressing).
- `Character.set_stacks(mut c, stacks)` makes named shapes add softly together.
- `Character.set_key(c, name, weight)` sets a shape key, a tuck key or a morph weight.
- `Character.set_side_key(c, name, left, right)` applies one shape key with distinct weights on
  the left (`+X`) and right (`-X`), blended smoothly over the middle 9 mm (`±4.5 mm`), to body
  and dressed worn-part meshes, morph targets such as `Blink`, shape-driven joints such as
  `Shape_Eye.L`/`Shape_Eye.R`, and `hold` offsets. Equal `left` and `right` produce the same
  bits as `set_key`.

`Character.pose(c, mut poses, mut weights)` applies all extras to a pose and weights made by
animation: shape-driven joints, then driven helper bones, then correctives. `Character.play(c,
clip, seconds, mut poses, mut weights)` samples a model clip and calls `pose`.

`Character.bake(c)` starts baking shape keys into the character's own meshes, shared by
`Character.look_key(c)` among characters that look the same. Call `Baking.step(mut b, work)` a
few times until `Baking.done(b)`, then take the model with `(move b).take()`.

`Character.bounce(c)` builds the swinging parts. After posing each picture, call
`Bounce.swing(mut b, mut poses, place, seconds)` with freshly animated poses and where the
figure stands. Call `Bounce.rest(mut b)` when the figure jumps elsewhere.

## In a level

Give a `figure` the body in `file` and its garments in `pieces`. A body with driven joints,
correctives, shape movements or bounce extras uses the character loader. It expects a
`.shapes` file next to each model, replacing the `.glb` or `.gltf` extension. Missing files
and unknown weights are errors. Models without these rules keep the usual figure loader.

Flesh, hair, ears and tails that carry `bounce` extras swing in a level without anything set. A
`springs` part is for joints the model does not mark; a strand over a marked joint is a fault.

```json
{"figure":{"file":"person.glb","pieces":["base_layer.glb"],"height":1.8,
  "clip":"Walk","start":0.2,"speed":1,"rig":null,
  "morphs":[{"name":"Heavy","weight":0.5}]}}
```

The same weight can drive joints, baked shapes and live morphs. Clips and rigs use the
joined skeleton. Equal outfits with the same weights share a bake even when their clips
differ. Give the viewer’s stacks as `soft_stacks` in the level. While a slider moves,
the old outfit keeps playing its clip with provisional vertices and joint positions.
The full bake replaces it once coverage, normals and the GPU upload are ready.

## Character files and appearance

A `.character.json` file lists what may be chosen and is checked strictly when read. Every
unknown or missing member, wrong kind (numbers, text, whole, flag, list or object), duplicate
id or cross reference that names nothing is refused with the member or name.

- `version` is `1`. Optional `id` names the character file for shareable choice codes.
- `bodies` lists `id`, `label`, `file`, `height` (`[low, high]` metres), `weight`, optional
  `keys` (shape key weights that fit parts to this body, such as `BodyMale`) and optional
  `defaults` (slot id to part id, or `null` for an empty slot).
- `slots` lists `id`, `label`, optional `group`, `view`, `may_be_empty`, optional `none_weight`,
  and `parts`. `view` chooses the slot's creator preview camera and is one of `body`, `head`,
  `eyes`, `lower_face`, `face`, `torso`, `waist`, `legs`, `arms`, `feet` or `back`; a missing or
  other value is refused with the slot id and the reason. A part has `id`, `label`, `file`,
  `bodies` (the body ids it fits), `weight`, optional `keys`, and optional `asks` (a list of
  shapes the part asks of another worn slot).
  Each ask has `slot` (the other slot whose worn part takes the shape), `shape`, `weight`,
  and optional `when` (`{"slot": id, "filled": true|false}`) so an ask only applies while that
  slot holds a part or is empty. Active asks are gathered across the worn parts: if two asks
  for one shape on one slot want different weights at the same time, resolving fails with a
  reason naming the slot, shape and weights. A weight of zero sets the shape to zero. An active
  ask aimed at an empty slot fails, and a named shape must exist on the target part's
  `.shapes` file or loading the figure fails with a reason. An asked weight is local to the
  target slot's own part: it does not enter the shared shape weights, so another part with the
  same shape is unaffected, two target slots can be asked different weights for one shape,
  and an ask of zero overrides a slider or part key on that target part only. A slot may be
  empty only when `may_be_empty` is true; a part id is unique.
- `features` is an optional list of face or body feature entries (`id`, `label`, optional
  `group`, `view`, and optional camera hints `yaw`, `pitch` and `zoom` for creators).
- `controls` lists `id`, `label`, optional `group`, optional `feature` (validated against
  `features` when present), optional `level` (`main` or `detail`), optional `bodies`, `low`,
  `high`, optional `roll` (defaults to the full bounds), optional `body_bounds` (body id to
  `[low, high]` hard slider and pin bounds overriding `low` and `high` for that body), optional
  `body_roll` (body id to `[low, high]` random range overriding `roll` for that body; each
  body's roll range must lie inside its hard bounds), optional `drives` (a list of
  `{"control": id, "factor": number}` entries driven by this control's effective value),
  optional `uneven` (`true` on at most one whole-face even-to-uneven control, whose effective
  value scales coherent per-group seeded asymmetry across sided controls), optional `sides`
  (`true` with required `offset` above 0 and `offset_roll` from 0 to `offset`, plus optional
  `uneven_group` naming which unevenness group this control shares a seeded side and strength
  with, and optional `uneven_sign` of `1` or `-1` so aligned features move the same way; left
  takes `effective + offset` and right takes `effective - offset`, held to hard bounds, applied
  through one shape blended smoothly over the middle 9 mm), either `key` (one shape key, `low`
  at least 0) or `negative` and `positive` (opposing keys with a range that spans 0), or
  neither when the control has `drives` or `uneven`, and optional `when` (a list of
  conditions). What reaches a control is its own value plus all driven contributions from its
  leaders, held to hard bounds; moving a leader never overwrites a person's own value. Unknown
  drive targets, self-loops and cycles are refused when the file is read. Each `when` condition
  names a `slot` and optionally `parts` (part-id
  templates where `{body}` becomes the chosen body id). A control whose condition fails is not
  rolled or applied, so creators hide sliders that do nothing for the worn style; a pinned
  control whose condition fails is refused with a reason. Each listed part must exist and fit
  every body when the file is read. Shape names with `*` are combinations that follow from
  their factors and are refused as control keys, so they are never offered as sliders.
- `control_budgets` is an optional list of soft magnitude caps across related rolled controls
  (`id`, `controls` naming at least two controls, `limit` above 0, and optional `body_limit`
  mapping body ids to positive limits that replace `limit` on those bodies). Unpinned controls
  roll in leader-first topological order: root leaders roll with a bell-shaped distribution
  across their body's `roll` range (averaging two independent streams keyed by the control id),
  and controls driven by a leader roll tighter departures around their driven value; then, for
  each budget in file order, if the Euclidean norm of its active unpinned controls' departures
  from neutral (the nearest point to 0 inside each control's roll range) exceeds the budget's
  limit, those unpinned controls are scaled together toward neutral so the norm matches the
  limit. When an `uneven` control is active, its value scales coherent per-group seeded
  asymmetry (each `uneven_group` chooses its own seeded dominant side and strength, and each
  sided control in it follows with its `uneven_sign`, rather than independent noise per slider
  or one rigid direction for the whole face). Individual features can
  still be prominent while a group of jaw, cheek or facial sliders cannot all hit extreme values
  at once. Pinned controls and preset values are untouched. Because controls now use bell-shaped
  rolls, per-body ranges and budgets, existing seeds roll different faces than before; the same
  seed still resolves bit for bit the same on desktop and browser, and adding a slot never
  changes any other roll.
- Weighted presets belong to a `style_rolls` group and must set every slot in their own group
  and only slots in it; each roll's group needs a weighted preset for every body.
- `presets` lists `id`, `label`, optional `group`, `controls` mapping control ids to values
  inside their bounds, and optional `slots` mapping slot ids to part-id templates (`{body}`
  becomes the chosen body id, `""` or `null` pins the slot empty). Applying a preset sets its
  slots and controls as pins in one action, so a player picks a ready-made hairstyle such as
  Bob or Bald with one click and then changes one piece, and the editor undoes it in one step.
  A preset may also have optional `weight` (relative random hairstyle chance; default zero
  means manual only) and `body_weight` mapping body ids to weights that replace `weight` for
  those bodies. A preset with a positive weight must set slots and must cover every slot in
  its roll's group, so a weighted Bald preset is simply every slot in that group pinned empty.
- `style_rolls` is an optional list of random style rolls. Each entry has `group` (naming both
  the slots and the weighted presets it rolls), optional `keep` (slot ids in that group never
  varied after a style is chosen), `style_chance` and `vary_chance`. Both chances map every
  body id to a chance from 0 to 1. When resolving an unpinned random look, each roll first
  decides from `style_chance` whether to choose one weighted preset of its group for that
  body by weight; its slots and controls then fill what is unpinned. `vary_chance` then decides
  whether to replace exactly one non-`keep` slot of that group from the chosen preset with
  another fitting rolled piece, never breaking a rule. Each group uses its own random streams
  keyed by the group name, so two groups rolled on one person stay independent. Pins still win
  over presets, and without a roll those slots roll one by one as usual.
- `colours` lists `id`, `label`, `reaches`, `choices` (RGB linear triples, each channel 0 to 1)
  and optional `link_chance` (from 0 to 1, default 1). Each entry in `reaches` is either a material name, which reaches that material on every
  slot, or an object with `material` and any of `slot` (one slot id), `slots` (a non-empty list
  of slot ids), `where` (`tips`, `roots` or `streaks`) and `side` (`L` or `R`), which reaches
  that material only on the named slots, hair layer or side. An object with neither slot form
  names all slots like a plain material name; an empty or absent `side` names both sides.
  Two colours may not reach the same material on overlapping slots in the same layer and
  overlapping sides, nor two second hair colours of the same `where` kind on overlapping slots.
  A base colour and any of the three second hair layers (tips, roots and streaks) may share a
  material and slots, separate colours may fill different hair layers on the same slots, and left
  and right sides may take different colours. A colour may not reach the same material twice in
  one layer on overlapping slots. Unknown slot names, both `slot` and `slots` together, a wrong
  `where` or `side`, and `where` together with `side` are refused.
- `colour_links` is an optional object mapping a colour id to another colour id in the file.
  An unpinned colour with a link takes the resolved colour of the colour it follows only while
  an independent roll of its own stream, `colour_link`, falls below the link's `link_chance`
  (the chance to follow the linked colour); otherwise it rolls its own palette choice. Pinning it by palette choice or free value keeps
  its own colour. Unknown ids, following itself and rings of links are refused.
- `marks` lists `id`, `label`, `file` (a PNG, JPEG or WebP picture), `view`, `reaches`, `colour`,
  `opacity` and `chance`. `view` is where the mark's creator preview camera frames it and takes
  the same values as a slot's `view`, refused in the same way when missing or wrong. Optional
  `body_chance` maps a body id to a chance from 0 to 1 that
  replaces `chance` on that body; optional `skin_lighten` from 0 to 1 makes an active mark's
  default colour the resolved `skin` colour lifted that share toward white, unless the mark's
  colour is pinned; optional top-level `mark_limit` caps how many chance-rolled marks (not pins)
  turn on at once. Marks resolve into the look and are selected by pins and seed. Active
  marks are composed in file order into a per-material overlay texture using the mark picture's
  alpha as its mask and the mark's linear colour and opacity, and the overlay is laid over the
  material after its own colour and vertex colours and textures. A mark lies on every surface
  with texture coordinates that uses a material it reaches; on a V5 body that is the UV skin
  atlas, while pieces without texture coordinates are left as they are. If no surface with
  texture coordinates uses any material a mark reaches, the bake fails with a fault naming the
  mark and the material. Optional `adjust` makes the mark adjustable by place, size, turn and
  mirror: `place` is the largest shift across and up the rest surface in metres (both
  non-negative), `size` is a closed range above zero, `turn` is a closed range in radians,
  `mirror` is a flag, and required `roll` gives the tighter `place`, `size`, `turn` and `mirror`
  bounds used when rolling an unpinned mark (each must lie inside `adjust`'s bounds; missing or
  outside bounds are refused with a reason). A mark without `adjust` is fixed; a pin that adjusts
  it, or puts a value outside `adjust`'s bounds, is refused with the mark id and the reason. Each
  connected painted area of the mark is a decal on the rest surface: place slides it along the
  curved surface in metres, size grows or shrinks it around its own centre, turn turns it about
  its surface normal (or its limb axis for a closed band), and mirror puts it on the other side of
  the body across the middle. Decals cross atlas seams, keep thin strokes, stay closed as bands,
  and follow the creator shapes baked into the body. A moved mark whose picture paints no surface
  on the material fails with the mark id and the reason.
- `part_rules` is an optional list of compatibility rules. Each rule has `slot`, optional
  `parts` (part-id templates; empty means every part of the slot), `needs` and optional
  `allowed` (part-id templates; empty means any part). While a matching part of `slot` is
  chosen, `needs` must hold a part (not empty), and when `allowed` is present that part must be
  one of the templates. `{body}` in a template becomes the chosen body's id. The `needs` slot
  must come before `slot` in the file, and every template must exist and fit every body when
  the file is read. A pinned part that breaks a rule fails with a reason; unpinned slots roll
  only options that fit the chosen parts, and a pinned part in `slot` constrains what `needs`
  may roll. `artery.creator` hides parts that break a rule for the current pins and look, and
  `applied_explained` drops pinned parts and controls that a style change makes unfit, saying
  what was dropped. `applied` and `applied_explained` take the chosen body id explicitly so a
  preset template that needs it is applied only when the body is known.
- `slot_sets` is an optional list of weighted sets (`weight` from 0, `slots` mapping slot ids to
  part ids; `{body}` in a part id becomes the chosen body's id). One set is rolled per seed and
  every unpinned slot named by any set takes the chosen set's part, or is empty when the chosen
  set omits it (a non-empty slot then fails with a reason). Slots not named by any set still roll
  from their own weights. Pins and body defaults win over the set. Each part named by a set must
  exist and fit all four bodies when the file is read.
- `soft_stacks` lists groups of at least two shape names that add softly together.
- `skin` is an optional list of skin detail controls whose `id` is one of `redness`, `shine`,
  `pores` or `freckles`, each with `label`, `low` and `high` within `0..=2`, `default`, optional
  `roll` pair `[low, high]`, and optional `chance` (`0..=1`). When omitted, defaults stay `1`, `1`,
  `1`, `0` and any skin pin in `0..=2` is accepted.

An `appearance` part names the character file (`character`), a pinned `body` id or empty, a
`seed` from 0 to 9007199254740991, pinned `parts` (`slot`, `part`; an empty part pins the slot
empty), `controls` (`name`, `value`), optional `control_offsets` (`name`, `offset` for sided
controls, left adds `offset` and right subtracts it), `colours` (`name`, `choice` index),
`marks` (`mark`, `on`),
and `height` in metres or 0 to roll within the body's range. Optional later pins may give a free
value: `colour_values` (`name`, `colour` linear triple) outside the palette, `mark_colours`
(`mark`, `colour`), `mark_opacities` (`mark`, `opacity`), `mark_adjusts` (`mark`, `place`
pair, `size`, `turn`, `mirror`) and `skin` (`name`, `value` in `0..=2` for `redness`, `shine`,
`pores` or `freckles`). A free colour or opacity outside 0 to 1, an adjustment outside
the mark's `adjust` bounds, a skin amount outside its declared `0..=2` range, an offset on a
non-sided control or outside its `offset` bound, an
unknown name, a pin given twice or a colour pinned both by choice
and by value is refused with a fault. Unpinned adjustable marks roll place across and up within
the mark's metre bounds, size, turn and mirror from streams of their own keyed by the mark id,
so adding a mark never changes another. An item with an appearance may
also have a `figure` for its rig, clip, speed and start, or stand in its rest pose without one.
The figure's own file, pieces, morphs, height and soft stacks are ignored while an appearance
is present.

What is not pinned is rolled from the seed, each choice from its own hash stream keyed by the
choice's kind and name (body, height, each slot by slot id, each control, each colour, each
mark, and the slot set). Unpinned slots use only parts allowed by `part_rules` and the parts
already chosen (or pinned) in the slots they need; unpinned controls whose `when` conditions
fail are skipped without rolling. Adding a slot therefore never changes any other roll. The same input
gives the same bits on desktop and in the browser. A body default slot wins over a slot set and
a slot roll; a pinned part wins over all of them. Option keys (body keys and chosen part keys) are applied in order, then control
values; zero weights are omitted. Unknown pins and parts that do not fit the chosen body are
refused with a fault on the `appearance` part that names the slot or part and the reason.

A colour choice reaches material names on every slot or on named slots and replaces the
material's own colour on every figure instance; textures and vertex colours still multiply that
choice, so the same linear choice means the same colour on any body. When garments share a
material name such as `cloth`, slot reaches colour top, trousers, coat and belt apart. A reach
with `where` adds one of three second hair colour layers on that material and slot: `tips`
measures how far hanging hair lies below the crown and outside the head skin's scalp ellipsoid in
metres (so raised curls, top pieces, buns and tie roots stay the base colour), `roots` blends out
from the scalp over the first few centimetres, and `streaks` selects whole locks from the hair's
own detail. Each lock's edge moves a few millimetres by a seeded
hash so the change stays soft, the layers compose as streaks, roots and tips, and a short cut
stays its base colour until its tips reach far enough out. A material has one second colour per
slot and layer, so a file can define each layer for one hair slot or for all of them by listing
or omitting slots. A reach with `side` reaches only nodes whose name ends in `.L` or `.R`, so
the two eyes can take colours apart. Colours
are per instance, so changing only colours updates the standing instance without a new bake or
figure, characters with the same body, parts, shape weights, marks and soft stacks share one bake
and figure even when their colours differ, and a reloaded model keeps an instance's chosen base,
side and second hair colours by material name and slot. A slot or slider change
builds the new look while the old figure stays standing and its clip continues; the new figure
takes over once its bake, GPU upload and coverage are ready.

### Saving a look as text and code

`Look.text(look)` writes a resolved look as version 2 JSON text: `body`, `body_file`, `height`,
`pieces`, `slots` (with each slot's `keys`), `weights`, `side_weights` (`name`, `left`,
`right`), `controls` (`name`, `value`, `driven`, `offset`, `driven_offset`), `soft_stacks`,
`colours`, `materials`, `paints` (each with its slot, material, colour, side and hair layer)
and `marks`, each mark with its colour, opacity, place pair, size, turn and mirror. Every
`f32` is written as the eight lowercase hex digits of its 32-bit value, so awkward values such as
negative zero, subnormals and quiet NaNs survive too. The same look always gives the same text.

`Look.read(text)` reads that text back and checks every member, kind, hex string, array length
and colour triple; any unknown version, missing field, unknown or repeated member, wrong
kind, bad hex or trailing trouble fails with a reason and no default is put in its place.
Reading and writing again gives the same look bit for bit and the same text.

`Pins.code(pins, file)` encodes a character choice (the character file `id`, body, seed, height
and pinned parts, controls, side offsets, colours and marks, with no file paths) into a short
`artery:` base64url code with a version byte and 32-bit checksum. `Pins.from_code(text, file)`
checks the prefix, version, encoding, checksum, character file `id`, float values and every id
and bound against `file`, refusing unknown versions or unknown ids with a reason.

## Choice previews in the creator

The creator panel shows each body, preset, slot choice, mark and "None" as a preview card on the
person's own body, always dressed in the required base layer and painted in the character's
resolved colours. A preview is never drawn without its base layer: if the required base layer is
missing or damaged the card stays a calm placeholder with the name and reports the reason instead
of showing bare skin.

- Slot choices are shown on this person: their body, the body's shape weights and the chosen
  slot's shape weights (with each model's `.shapes` sidecar, combinations and soft stacks), their
  skin colour, active marks and the other pieces they wear. A slot's own current piece is left out
  so the candidate replaces it; presets replace every slot they set; a "None" card shows the
  person with that slot empty. Body cards show the candidate body dressed in its required base
  layer. Worn pieces follow the body's shape-driven joint transforms, their own `.shapes` sidecar
  and their glTF morph targets.
- Every slot has one steady camera fitted to the part being chosen: the head for hair, ears and
  horns; the eyes for brows and lashes; the lower face for beards and moustaches; the torso, waist,
  legs, arms, feet or back for body-part slots; and the whole body for bodies and base layers. A
  choice whose bounds leave its slot's steady camera gets its own wider camera instead of shrinking
  every choice. Presets share a group camera unless one preset is too large for it. "None" uses its
  slot's camera and a muted picture with a clear slashed emblem. Cards fill their thumbnail width.
- Preview pictures are rendered near the pixel size they are shown at, including a larger
  interface scale, and average four rotated-grid samples per pixel with fixed studio light and
  exposure. Matching colours, shapes and shared meshes reuse cached person backdrops and model
  geometry. Every model's `.shapes` sidecar is read through `artery.character.Shapes.read` and
  applied through `Shapes.apply_part`, so combinations and soft stacks have one reader; shaped
  meshes are cached by shape signature. The raw sidecar files stay in the asset store under a
  64 MB least-recently-used bound (raw model files are released after extraction), and the
  V5 hair, beard and face cards together read about 21 MB of sidecars.
- Marks become picture cards on the person with that mark applied. A mark that is a candidate
  card is framed by the body geometry whose UVs fall where that mark's own picture has paint,
  within its `view` region, instead of by the wide fixed view box; the card camera is centred on
  those painted bounds and keeps any neck or base layer geometry inside the square picture whole.
  Active marks' colour and opacity controls sit below
  the mark cards, and an adjustable mark also has place, size, turn and mirror controls bounded by
  its `adjust` entry; several marks can be adjusted at once. Each colour entry in the file,
  including separate left and right eyes, per-hair-slot or all-slot reaches and second hair
  layers, appears with its swatches and a custom colour row; colours stay swatches with the
  colour's label and hex code on hover, and a linked colour follows its target until pinned. Mark
  pictures are loaded through the asset store and reduced to 512-texel preview textures a batch of
  pixels at a time; active marks paint the person's materials wherever their `reaches` names meet
  and their texture coordinates exist.
- A small feelings row under the view frames offers calm, glad, angry, sad, surprised, afraid,
  disgusted and blinking. It drives looking only: `State.feeling` picks the body model morph target
  named `Joy`, `Angry`, `Sorrow`, `Surprised`, `Fear`, `Disgust` or `Blink` plus the combined
  targets those imply, and feelings whose target the body model lacks are left out. It is never
  part of a resolved look, pins, saved looks or level data.
- Work is queued nearest to the scroll window first and done in small slices: opening raw model
  files, reading glTF data, streaming shapes, reducing mark pictures, extracting geometry,
  rasterizing triangles, copying and tonemapping rows. The panel never waits for a whole model or
  picture inside one frame. Visible pictures are refreshed when the body, size, mesh or shape
  version, worn context pieces, marks or a colour that reaches a drawn material changes; a colour
  on an unused material does not redraw anything.
- The caches hold at most 48 extracted meshes, 128 bounds, 12 sampled backdrops, 4 shape-rest
  caches, 32 mark textures, 16 warped mark pictures, 4 mark rest surfaces and a bounded number
  of atlas pictures (smaller at larger interface scales). Scrolling far leaves older pictures behind and reuses their atlas slots. A storm of
  body, colour, mark, feeling and scroll changes ends in the same pictures as drawing the final
  state anew.
- Cards wrap or shorten long names and show the full name (or the load reason) as a tip on hover
  or focus. Arrow keys move card focus, the focused card scrolls into view, Enter chooses it, and
  search works as before. A FAILED choice gives its reason through `Previews.failure`; it does
  not trap or retry forever.

## Node extras

Extras are a JSON object on a glTF node. Unknown members (`tissue`, `muscles`, toon and material
data, and so on) are left alone. A malformed value or name fails with the bone and the reason.

### `driven`: helper bones

Helper bones follow source joints after animation.

```json
{"driven": {
  "twists": [{"bone": "ForearmTwist.L", "from": "UpperArm.L", "share": 0.5}],
  "poses": [{"bone": "KneeHelper.L", "from": "UpperLeg.L", "samples": [
    {"direction": [0, 0.94, -0.34], "rotation": [0, 0, 0.7071, 0.7071], "translation": [0, 0.02, 0]}
  ]}]
}}
```

- A **twist** turns `bone` about its own +Y by `share` of the twist from `from` to `bone` about
  their shared axis below their common ancestor. It is zero at rest and continuous past half a
  turn. `share` is a fraction, usually 0 to 1.
- A **pose** moves `bone` to follow `from`: the implicit rest sample is `direction` [0, 1, 0],
  zero `rotation` and zero `translation`. A sample is chosen by the current +Y direction of the
  source in the source's rest axes, weighted by inverse squared distance, and exact at its own
  direction. `direction` must be a unit vector; `rotation` is a unit quaternion `[x, y, z, w]`
  about the source's rest axes; `translation` is metres in the source's rest axes. Samples
  cannot repeat a direction, including rest.

`bone` and `from` must be joints of a skin that has `bone`. No source path may pass through a
driven joint. Driven helpers run after shape-driven joints and before correctives.

### `correctives`: bent-joint morphs

A corrective writes morph weights from a bone's turn away from `from`. Names the morph must
exist on at least one mesh of the skeleton.

```json
{"correctives": [{"from": "UpperLeg.L", "axis": "X", "keys": [
  {"angle": 1.5708, "key": "KneeBend.L"}, {"angle": 2.1817, "key": "KneeFold.L"}
]}]}
```

A **hinge** uses `axis` `"X"` or `"Z"`, angles in radians, and strictly increasing `angle` knots.
Negative angles turn the opposite way and form a separate side of rest. Each key is 1 at its
knot, 0 at its neighbours on that side, and linear between; the outermost knot holds past itself;
the other side of zero is 0.

```json
{"correctives": [{"from": "Shoulder.L", "axis": "swing",
  "keys": [{"key": "ArmUp.L", "direction": [0, 0.5, -0.866]}],
  "neutral": [[0, 0.766, 0.643]]}]}
```

A **swing** matches `direction` unit vectors in the same rest axes as a driven pose, blended by
inverse squared distance and exact at each key. `neutral` lists directions where every key of
this corrective is 0; rest (+Y) is always neutral. The bone must have a skin and `from` must be
in it.

### `shape_transform` and `shape_translation`: joints moved by keys

```json
{"shape_translation": {"key": "LegsLong", "along": 0.04}}
```

Moves the node along its own rest +Y by `along` metres times the key's weight.

```json
{"shape_transform": [{"key": "Heavy", "translation": [0.01, -0.02, 0], "scale": [0.05, 0, 0.05]}]}
```

Adds the weighted `translation` (metres in the node's rest axes) and `scale` to the node's rest
translation and scale. Two more members work on what the clip does, so that a clip made for one
body fits another:

- `turn`, a turn vector in radians in the parent's axes, is laid over the clip's turn. A wide
  body's arms hang farther out with it. Turns of several keys add softly, as soft stacks do: the
  largest counts in full, what goes beyond it at half.
- `reach` enlarges by that share how far a clip moves the joint from its rest place. Hips over
  legs a tenth longer sink and sway a tenth farther with `0.1`, and the feet stay on the ground.
  Where no entry of a node has it, the clip's own translation of that node is not used.

`Character.pace(clip)` says how many metres a second a clip carries this very character, in the model's own
size: the `speed` in the clip's extras, times how much farther its standing feet go under these shapes. It
looks at the posed joints, so it needs no names. The figure must face +Z and one joint of each foot must
stand on the ground. A walker's clip plays by it.

A changed body has other legs, soles, thighs and hands than the one its clips were made for. A body with `hold`
on its hips and feet, as below, is therefore set down again on its own skin:

- `Character.settle(mut c, baking)`, called when the bake is done and before `take`, tells the character where
  its skin came to lie. It picks its points itself: soles, seat, lap, hands and forearms.
- From then on `Character.pose` makes steps longer or shorter by as much as the legs are (`Character.stride`), so
  that a planted foot stays planted, rolls each foot over its own sole from heel to toe, and keeps soles on the
  ground. Where a long leg over a small foot cannot reach the ground, the hips give softly, 5 cm at most.
- Sitting, the seat is as high as on the body the clip was made for. Hands lie on the thighs as they did there, and
  elbows go out for a thick belly. This is found once for each clip that sits, about 20 ms for a body, and applied
  after. A pose costs about 0.03 ms more, and 0.05 ms more when sitting.
- A body that no shape changed is posed exactly as without all this.

`Character.stand(c, model)` gives the box of the baked model as it stands, with the joints where its shapes put them.
A mesh in its file is no measure of that: its legs may be 20 cm longer or shorter. Levels size people by it.

Every member but `key` may be left out. `shape_transform` accepts the list or
`{"entries": [...]}`. Both run on every posed joint before `driven`.

### `hold`: joints that stay where a clip put them

```json
{"hold": {"while": "Sit", "bones": ["UpperLeg.L", "LowerLeg.L"], "bend": [0, 0, 1]}}
{"hold": {"while": "Sit", "bones": ["UpperArm.L", "LowerArm.L"], "bend": [0, 0, -1], "on": "UpperLeg.L",
  "by": [{"key": "Heavy", "move": [0, 0.01, 0.03]}]}}
```

A clip that sits on a chair is made for one body. While the live morph `while` has weight (the clip
carries a track for it, so it blends with the clip), the joint is where the clip has it on the body at
rest, whatever `shape_transform` did to the joints above it, and is turned the same way.

- `bones` are the two joints that turn to bring it there, and `bend` the way their middle goes, in the
  model's axes. Without them the joint moves itself, as hips do.
- `on` names a joint on which it lies: it keeps its place and turn on that one, not in the model. What has `bones` and
  no `on` is a foot: it stands on the ground.
- `slide` is a way, in the same axes as `by`, along which the joint gives when the limb is too short for its
  place, only as far as it must: hands of short arms lie farther back on the thigh.
- `tip` is the far end of the joint, in its own axes. If sliding leaves the limb short of its goal, the
  joint turns up to 0.9 radians to bring the tip closer. This lets fingers reach the lap when palms cannot.
- `by` moves its place for a shape key, in metres, in the axes of the model or of the joint `on`. Moves
  of several keys add softly, as soft stacks do.

Joints that move themselves are held first, then limbs, then what lies on another joint. The editor does not
offer the morph `while` as a slider: only clips move it.

### `bounce` and `colliders`: swinging parts

```json
{"bounce": {"stiffness": 140, "damping": 10.5, "drag": 4.8, "droop": 0.14,
  "reach": 0.03, "length": 0.12, "down": [0, -0.71, -0.71],
  "turn": true, "radius": 0.008}}
```

A bounce bone swings its tip on a damped spring anchored to where its clip puts it.

- `stiffness` is per second squared, above 0: the spring's pull back to the clip. `damping` and
  `drag` are per second, at least 0. `damping` calms its motion against the body; `drag` calms
  its motion through the air, so a chain trails behind a moving figure by `drag` over
  `stiffness` for each metre per second. `drag` defaults to 0.
- `droop` is the share of gravity it feels, at least 0. `down` is where world gravity points in
  the bone's rest axes; it is normalized, and at rest the modelled shape already hangs that way.
- `reach` is the farthest its tip may stray, in metres. A bone without `radius` nears it ever more
  slowly, as flesh does, and never stops short at it.
- `length` is the bone's length along
  its own +Y, above 0.
- `turn` must be `true`: the bone turns about its head towards its tip. A bone with `turn`
  false shifts instead, which is not done yet and is refused.
- `radius` is the ball around the tip kept out of the character's capsules, in metres. Without
  it the tip passes through capsules.

Bounce bones may hang in chains: a parent turns first, and its children follow its moved tip.
Strands settle in fixed short steps, so they look the same at any frame rate.

```json
{"colliders": [{"from": [0, 0.1, 0], "to": [0, 0.35, 0], "radius": 0.06}]}
```

Capsules belong to the node that carries them, with ends in that node's space and radius in
metres, scaled with the node. Every bounce tip with a `radius` of the same character rests
against all its capsules and never goes deeper than the clip's own tip does.

## Garments

A garment is another glTF model posed against the same skeleton. `Character.dress` matches its
nodes to the body's by name; matched nodes use the body's joints and must not carry a mesh,
skin, light or camera. Garment-only nodes are added, hanging from their mapped parents, or
become new roots and scene roots. Skins are remapped, meshes, materials and images get new
indices, and clips are added (two clips of one name are refused). Extras on garment-only nodes
are copied, so a hair or cloth lock can carry its own `bounce`, `colliders` or shape keys.

A garment's `.shapes` file names its own mesh and primitive numbers beginning at 0; attach it
with the `Character.mesh_base(c)` taken before dressing. Tuck keys such as `TuckTorso` and
`TuckUpperArms` are ordinary shape keys: `Character.dress(c, garment, [("TuckTorso", 1.0)])`
sets them for that garment.

A clip moves the morphs of the body's own meshes. Worn meshes (brows, lashes, clothes) take the
weight of the body's morph of the same name, unless a clip moves the worn mesh itself.

A morph named after several others of its mesh with `*` between them, such as `Blink*Surprised`, is a
combination: its weight is theirs multiplied, whatever a clip or a level says of it. It holds the
difference that both together need, as lids that a surprise has opened must still close in a blink.

Every picture shows bodies wearing their base layer. A garment that fails to load is a fault
to report, never a reason to draw the bare body.

## Material finishes and detail

A glTF material's `extras` choose what its surface is finished as. `hair: true` marks hair,
beards and their strand cards; opaque and masked hair needs vertex detail (below), while a
`BLEND` shadow card takes the light as short fibres do. `skin_wrap` from 0 to 1 marks skin and sets how
warm light spreads under it. `eye` names one of `sclera`, `limbus`, `iris`, `pupil` or `cornea`.
`surface` names cloth as `cotton`, `wool`, `knit`, `denim`, `leather`, `silk` or `satin`, or a
plain `smooth` or `metal` finish. Use `surface: "fibre"` with zero metal for short hair such as
brows and lashes. It needs no strand direction or `_DETAIL` and cannot be combined with
`hair: true`, `skin_wrap` or `eye`. A wrong kind or an unknown name is refused with the material
and the name. Cotton is dry and matte with a little lint, wool thick and fuzzy, knit soft with
a broad sheen, denim a firm matte twill with light lint, leather smooth waxy gloss, silk a fine
flowing sheen and satin smoother and brighter. Fuzzy cloth gathers a soft halo of fibres at its
grazing edges, while leather and silk or satin stay clean there. Cloth reads its weave relief
from the material's own maps with mips and grows broader where the normal turns quickly, so the
weave stays calm at a distance.

Eyes use `sclera`, `limbus`, `iris`, `pupil` and a clear `cornea` dome. Lids and socket throw light of
their own colour back on the white, so it is darker and warmer in dark skin than in pale skin: the
figure's skin material with the most triangles gives that colour, as chosen by `set_materials`. The sclera is a calm warm
off-white that darkens and turns pinker with faint capillaries toward the inner and outer corners,
shades softly under the upper lid and lashes, and carries a thin wet line along the lower lid. The
limbus is a dark smoky outer ring and the iris carries warped radial fibres, a warm collarette and a
dark outer halo, both submerged behind the cornea without inner mirror glare. The pupil is an optical
hole. The cornea bends the solid picture behind it at IOR 1.376 over the actual gap to the sunk iris
so the iris shifts with the view on both sunk and shallower eye meshes, and reflects the actual lights
and environment as one catchlight with the lamp's shape rather than a synthetic dot. Models without a
cornea still get a wet shell over the iris and pupil.

A model may carry `_DETAIL`, four values from 0 to 1 per vertex. On hair it holds the share of
its length from root to tip, a number of its own lock, and how deep it lies from scalp to
outside; a combed sheet without single locks has 0.5 for the first two. On skin `x` holds the
thickness of the flesh, 1 for closed thick places such as the forehead, lower at lips,
eyelids, ears and fingers; `y` holds optional regional gloss (0 dull cheeks to 1 shiny nose,
forehead and lips); `z` holds optional regional redness (0 neutral to 1 flushed nose, cheeks,
ears, lids and lips); and `w` holds optional pore and freckle weight (0 smooth lips and lids to
1 open pores and freckle zones). The values follow vertices when normals or tangents split a mesh and
through dressing, baking, hidden-triangle removal and detail levels. A model without `_DETAIL`
still loads unless a material asks for `"skin_gloss": "detail"` or `"skin_mask": "detail"`: skin
otherwise keeps closed thickness, ordinary surfaces ignore it, and opaque or masked hair is
refused with the reason that its part has no detail. Blended hair layers need no detail
and shade as short fibres.

Hair shades along its strand with two shifted cylindrical highlights — a crisp neutral-white
cuticle reflection shifted toward the root and a saturated hair-coloured internal reflection
shifted toward the tip — with azimuthal falloff, per-strand value/hue/roughness/shift variation
that fades cleanly before aliasing, and single-pass backlit light through thin ends and outer
locks calibrated for every colour from jet black to white and unnatural dyes. Where the strand
direction turns quickly across a highlight or between neighbouring locks, as on curls and beards,
the highlights widen into a soft sheen instead of breaking into dashes.
Skin gathers short-range contact shade from
overhanging hairlines, bangs and locks without guessing positions.

### Hair, brow and lash materials

- **Stranded hair (`"extras": {"hair": true}`, `OPAQUE` or `MASK`)**: roughness must be in
  `(0, 1]` and `MASK` `alphaCutoff` in `(0, 1)` (otherwise refused with a reason). Must carry
  `_DETAIL` (`VEC4`, normalized unsigned bytes: `x` root-to-tip `0..1`, `y` per-lock id `0..1`,
  `z` depth from scalp `0` to outer lock `1`; missing `_DETAIL` is refused with a reason) and
  tangents whenever a normal map is bound. `TEXCOORD_0` runs across strands in `U` and root to
  tip in `V`; `baseColorTexture` carries white-relative strand value in RGB and a feathered
  strand alpha in A (multiplied by vertex `COLOR_0` alpha where present); `normalTexture` carries
  strand ridge relief.
- **Hairline shadow card (`"extras": {"hair": true}`, `BLEND`)**: optional wispy baby-hair and
  root shadow fringe along the hairline and temples. Needs no `_DETAIL`, takes energy-conserving
  root-darkened hair shading, and softens the transition into the forehead skin.
- **Brows and lashes (`"extras": {"surface": "fibre"}`, `OPAQUE`, `MASK` or `BLEND`)**: roughness
  must be in `(0, 1]` and cannot combine with `hair: true`, `skin_wrap` or `eye`. Needs no
  `_DETAIL`. An optional `"sink"` in `[-0.01, 0.01]` metres
  sets how far behind its shape a hair is tested against what stands before it; the shape and its
  outline stay where they are. A little below zero (`-0.004`) keeps brows on top of the skin at
  extreme face sliders, without corrective brow `.shapes`. Other finishes, words and values
  outside the bounds are refused with a reason. In toon these hairs get no rim or highlight. Textured strand cards (`baseColorTexture` with white-relative RGB and individual
  tapered hairs in A) automatically preserve thin-strand coverage across mip levels at portrait
  distance while keeping crisp fine hairs up close, with subtle dielectric hair sheen and
  translucent warmth. Upper-lid and overhanging lash shade falls across the upper sclera, limbus,
  iris and cornea.

Skin shades with two dielectric gloss lobes (a soft broad epidermal sheen and a tighter oily
sebum lobe, both neutral white so dark skin stays luminous), regional roughness from a painted
`metallicRoughnessTexture` or `_DETAIL.y`, tiling pores and fine dermal lines that fade with
distance before aliasing, curvature- and thickness-driven red scatter along shadow edges, warm
transmission through thin ears, nostrils, lips and fingers, and multiplicative organic colour
variation (redness, yellow and cool undertones, and freckles) relative to the chosen skin tone.
In open shade the flesh mixes the light of all sides, warms crevices by multi-bounce occlusion,
and calms cool sky cast so pale faces stay alive instead of turning blue. Where a light stands
behind, thin skin lets light through by its thickness from `_DETAIL`, and hair by its depth and
lock ends, both checking how thick the shadow blocker is so a thick head or inner hair blocks it.

### Skin materials

Set `"extras": {"skin_wrap": 0.58}` on the glTF material for skin shading (value in `0` to `1`;
roughness must be in `(0, 1]`). The shader never guesses facial regions from vertex positions:
without painted maps or `_DETAIL.yzw`, gloss and colour stay even across the skin. What a skin
model supplies:

- **`baseColorTexture`**: relative albedo variation (redness at nose, cheeks, ears and lids;
  yellow undertones around the mouth, forehead and temples; blue-grey under the eyes; lip tint)
  painted relative to white `(1, 1, 1)` so multiplying by the chosen skin tone works on pale and
  dark skins alike.
- **`normalTexture`**: macro and medium sculpt relief (lid folds, vertical lip lines, nose wings,
  creases). Fine pores and dermal micro-lines are tiled by the shader and fade with distance.
  Pores, freckles and mottling lie in the layout (`texCoord`) of this map. Where a layout draws a
  part four times finer than the rest, such as a head beside its body, they keep their true size.
- **`metallicRoughnessTexture`**: green channel is regional skin roughness (`~0.28–0.38` shiny on
  nose tip, bridge, forehead T-zone and lips; `~0.58–0.72` dull on cheeks, temples, jaw and
  neck). Set `"skin_gloss": "map"` in `extras` to require this map at load time (missing or
  all-zero green channel is refused with a reason).
- **`occlusionTexture`**: red channel is cavity occlusion (nostrils, ear folds, eye and mouth
  corners).
- **`_DETAIL` (`VEC4`, normalized unsigned bytes)**: `x` thickness (`0` thin ears, nostrils,
  lips, lids, fingers; `1` thick skull, forehead, cheeks); optional `y` regional gloss (`0` dull
  to `1` shiny, required non-zero when `"skin_gloss": "detail"`); optional `z` regional redness
  and `w` pore/freckle weight (`0` smooth lips and lids to `1` open pores and freckle zones,
  required non-zero when `"skin_mask": "detail"`).
- **Optional material tuning in `extras`**: `"skin_redness"`, `"skin_shine"`, `"skin_pores"`,
  `"skin_freckles"` (each `0` to `2`, defaults `1, 1, 1, 0`), and `"skin_pore_scale"` (`0.2` to
  `5`, default `1`). Wrong names, missing required maps or `_DETAIL`, or out-of-range values are
  refused with a reason.

At runtime `Figures.set_skin(id, SkinLook { redness, shine, pores, freckles })` leads those four
amounts per instance (`0` to `2`), multiplying `redness`, `shine` and `pores` and adding
`freckles` relative to the chosen skin colour. On ears, a higher `skin_wrap` or lower `_DETAIL.x`
lets more warm red light through. The toon look keeps its bands and narrows the bright rim on skin.

## `.shapes` files

A `.shapes` file is little-endian:

- 8 bytes `SHAPES02`;
- u32 mesh count;
- for each mesh: u32 mesh index, u32 primitive index, u32 original vertex count, u32 shape
  count;
- for each shape: u32 UTF-8 name length, that many name bytes, and a u32 that is 0, or n for the
  same moves as the n-th shape of this primitive, which must come before; then, only after a 0,
  its moves.

The moves of a shape are packed. Each move is six whole numbers: x, y and z of the position delta in
steps of the one length, and x, y and z of the normal delta in steps of the other.

- u32 count of moved vertices; nothing follows a 0;
- f32 step of the positions in metres and f32 step of the normals, both above zero;
- the vertices as runs until the count is reached: how many vertices lie between the end of the last
  run (at first vertex 0) and this one, and the run's length less one. Both have seven bits a byte,
  the lowest first, and the top bit says that more follow;
- for every 32 moves, the last block having the rest: six i16, the smallest number on each axis, and
  three bytes with six bit widths of 0 to 15, x in the low half of the first;
- for every block its bits, each block beginning on a new byte: all x, then all y and so on, each
  number less the smallest in as many bits as its width says, the lowest bit first.

Shapes stay packed in memory and only those a character uses are unpacked. The V5 models use steps
of 0.02 mm and 0.004, which takes about 4 bytes a move.

Position deltas are metres being added to the vertex at that weight. Normal deltas are added
to the vertex normal at that weight, and the normal is normalized again; tangents stay square
to the changed normal. A vertex split for normals or tangents in glTF moves all its copies.
A file with a wrong magic, early end, trailing bytes, out-of-range vertex, or a step that is not a
number above zero is refused.

A name such as `HairLong*HairTied` is a combination: its weight is that of the shapes it names,
multiplied. Moves of single shapes only add up, so where two of them reach the same vertices the
file gives the difference as a combination, and at full weight of both the vertices stand exactly
where the file wants them. Each name must be a shape of the same file and may occur once in the
combination. No look or level sets a combination; it follows from the others.

A name such as `EyesNarrow>Blink` holds what a shape changes about a live morph of its mesh: at
that weight of `EyesNarrow` the moves are added to those of `Blink` when the character is baked, so
that lids which a look has narrowed still meet and do not run past each other. Before the `>` may
stand a combination; after it stands the name of one morph, which may itself be a live combination
(`EyesNarrow>Blink*Joy`). A morph that the mesh does not have is refused. `Character.preview` leaves
these out until the next bake.

`Character.set_stacks` names soft stacks such as `["Heavy", "BellyFull", "ChestDeep"]`: shapes
that add at one vertex instead of taking turns. The largest single move counts in full, and
what the sum adds beyond it counts at half, so layered shapes stay sculpted. A shape can be in
only one stack, and each stack needs at least two shapes.

`Character.bake` never runs off the calling thread, so it works in the browser. Step it with a
work budget and reuse the result through `Character.look_key`, which can share a bake and a
figure among characters with the same body, garments, stacks and shape weights.

Baking also leaves out body and under-layer triangles that the garments enclose at rest: a
vertex is enclosed when rays in a 35-degree cone around its normal all meet the inside of a
covering garment within 5 cm whose joints are, for a fifth at least, those of the skin or at most two steps
from them (an arm that leans into a top at rest is not under it), or the `Tuck...` shape keys together move it over a millimetre. A
combination that begins with `Tuck` counts too, so `TuckHairSides*HairCombHigh` can undo a tuck. A triangle
goes only when all three corners are enclosed, so cloth edges stay whole; see-through materials
stay as they are. A garment material or mesh node whose extras say `"covers": false` does not
cover anything, and nor does hair. Every coarser level of a figure uses all of its pieces at
the same level, so a body and its garments change level together.

## Looking at a body

The character viewer is `demos/character`:

```sh
blood build character_demo.main --release -o build/character_demo
mkdir -p build/charassets
# put the .glb and .shapes files, character.txt and fonts/ in build/charassets
build/character_demo --assets build/charassets --shot build/char.png 4 1280 720
```

`character.txt` in the assets folder lists what can be shown:

```
body ID BODY.glb GARMENT.glb BODY.shapes GARMENT.shapes
stack Heavy BellyFull ChestDeep
shape Heavy
expression Joy
shot female_lean arms_up three bones wires Heavy=0.7 Joy=0.8
shot female_lean clip:Walk@0.3 front
```

`body` names a body, its base layer and both `.shapes` files. `stack`, `shape` and `expression`
configure the panel. A `shot` names a body, a pose or `clip:NAME@TIME`, a side
(`front`, `back`, `left`, `right`, `three`), and optionally `bones`, `wires` and
`KEY=VALUE` weights. At most 10 shot lines fit in one picture. Each has its own camera and caption.
Left and right are the character's own sides. The studio turns each pose under the same
lights and fits the view to the posed points. `--shot` runs without a window;
the interactive program opens the same panel with body, pose or clip, time, side, bones,
wires, shape and expression sliders. Drag turns the figure round, wheel comes closer.

For the browser, build `character_demo_web` to a `program.wasm` beside the host files, with the
same `assets` folder, and open it with `?shot=4&width=1280&height=720`. Compare that picture
with the desktop one.

## Not done yet

- `tissue` and `muscles` extras and the toon look are outside this package; they are ignored. Soft
  flesh is made with `bounce` bones that hang in belly, chest, seat, thighs and upper arms and take
  their skin weight from one parent each.
- Bounce bones with `turn` false are refused. Per-character `core.bounce` overrides and an
  overall softness amount are not read, and a run of more than a few frames without drawing is
  capped rather than replayed.
- Bounce tips rest only against the capsules of their own character, not against other
  characters or soft bodies, and there is no distance at which secondary springs sleep.
- `artery.character` does not read game2's `.character.ron` templates. Callers pass garment
  tuck keys to `Character.dress`.

### Loading a look back

`Look.pins(c, seed)` turns a resolved look back into pins for the character file `c`: the body,
height, every slot part, every control that does something for the look's worn parts, every
colour as a free value, every mark's on or off state, the colour and opacity of each active
mark, and the place, size, turn and mirror of each active adjustable mark. Resolving those pins
gives the same look again bit for bit, so load, copy and paste keep exact colours, marks and
rolls.

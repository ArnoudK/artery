# Known issues

What is known to be wrong, weak or missing, worst first in each part. Whoever finds something adds a line; whoever mends it takes the line out in the same commit. What needs a decision says so.

## Shaders and materials

- V5 heads other than the lean woman: lid rim and inner eye corner have one fixed pink, which glows on dark skin.
- Hair cards are cut at half their alpha, so edges are hard. Lashes and brows cast no shadow; the eye shader shades the eyeball.
- Cloth weave follows the model's UV scale. Coarse silhouettes show through silk highlights.
- Unlit veils blend in display colour; additive effects and raw-light canvases in scene units.
- Without a cornea, the wet shell follows iris and pupil normals, and flat eye cards have no curvature.
- Skin without a roughness map, undertone map or `_DETAIL.yzw` has even gloss and colour. Ears without UVs have no pores or freckles.
- Own shaders on models and figures drop the occlusion map, to fit WebGPU's texture limit.
- The words of a shader fault differ between desktop and browser.

## Light

- The automatic room grid fits the first camera: furniture can shorten it, a doorway can extend it, and a new fit needs fresh light. Use a `light_grid` for large or connected rooms.
- A light probe inside a person is not cleared. Two-sided clothes can darken it for a moment.
- Contact shadows see 75% beyond the picture; casters further out fade.
- Fog shafts blur through narrow openings. Low quality has no fog volume.
- Exposed cores above 500× roll to warm white.
- Soft shadow edges are at most 24 map texels wide for a lamp and 20 for the sun, so big close lamps look too hard.

## Drawing

- What is hidden behind something near is still drawn.
- Only lit and burning particles sort among themselves. Ribbons, tails, glowing sprites and water sort as whole draws, so put particles after water behind them, as `demos/water` does.
- Small fast drops, such as `splash`, look faint over bright water.
- Smoke casts no shadow, on the ground or itself, and a camera inside it sees sprites fade out. Tails and trails take no light.
- See-through models cost a draw each. Very different detail models show a stipple until smoothing settles, or with it off.
- Fine ground detail ends about 100 m away, and softens earlier from very low down (limit: `anisotropy`).
- Clouds drift but never grow, turn or dissolve. Big ones overhead have smooth faces, and low quality blurs them all.
- Cloud shadows are 32 m texels, 8 km each way, then an even mean. Under a closed sky they fade into one dim light. High thin clouds cast none.
- The first cloud costs one picture a few milliseconds more, to make the shapes all clouds share.
- Leaves are flat cards: edges and folds show from a hand's breadth away, and pine needles are coarse.
- Tundra shrubs, crags, dead trees, dwarf birches, ferns, crystals, logs, stumps and reeds have one shape each.
- From above, dense woods show the rows their plants are spaced in.
- `artery.play` draws terrain before grass and plants, so levels pay for ground that leaves hide. `demos/land` does not.
- Grass casts no shadow. Trees and bushes always sway the same way; only grass follows veering gusts.
- Caustics and shafts under water are patterns, not the light of the waves above them. Shade falls on them along the straight way to the sun, not bent as in water, like the shade on the bed.
- A stone's wake in a river fades out beyond the 75% that contact shadows see past the picture. Without them, as at low quality, it fades towards the picture's edge. Stones that something nearer hides leave none.
- Rapids lift the surface but never curl over, and none form where the river is quiet. Foam nets look coarse from a hand's breadth away.
- Far haze takes its colour from one sharp point of sky for each column (`r_fog_of` and `r_fog_skylight` in `render/wgsl/around.blood`), so clouds at the horizon draw faint upright streaks over far land. Water undoes this for itself in `w_soft_haze`; once the haze is mended, that goes.
- Wide open sea is greyish at noon under broken cloud, and the sun's glints on near waves are large patches rather than sparkles.

## People

- Faces close up, other than the lean woman: mouth corners end in a hook or look jagged wide open, the lower lid is a hard line, and faint dots show at the nose root in shade.
- The lean woman's hair close up: angular curls with the ear poking through, fronts in bands, tufts at combed-back temples, grey streaks on very dark hair, no flyaways.
- Her face close up: lashes pale and sparse from the front, eyes and lids a little glassy, ear pores hardly visible. The East Asian likeness needs work on lids, brows, cheeks and skin.
- Her files are large (body `.shapes` 15 MB, hair 68 MB), so levels with her take longer.
- Long locks part at the shoulder blades when stoop, rounded back and forward shoulders are all at their limits.
- The buzz cut goes with high ties only. Crossing locks of the crew cut look woven.
- Seated with very short arms on a long torso, only fingers reach the thighs; palms are up to 7 cm off. With very short legs, thighs slope down.
- On the cart, hands of other builds are up to 17 cm off the clip's distance. Hands that keep to a thing need a `hold` of their own: `Sit` would lay them on the thighs, and a limb without `on` counts as a leg.
- Feet of changed bodies slide up to 3 mm more than the made ones, 7 mm in turns on the spot. The clips themselves slide 5–8 mm walking and 13–50 mm turning.
- Clothes, parked until the owner asks: ragged hems and collars, waistbands standing off, skirts and hoods that poke through, no looser cuts.
- A changed hair piece takes 1.2 s to show, and over 2 s the first time.
- Long hair in four pieces with a short beard has 27,000 triangles; a head with every hair and beard slot filled almost 50,000.

## Creator

- Dressing and baking 21 styles on one head takes 31 s.
- Previews read each changed `.shapes` file in 4–19 ms. All four V5 body cards read four 30 MB models.
- A shape or feeling change extracts the person's meshes anew. Body cards leave out shape weights.
- Scrolling all V5 hair, beard and ear cards in the browser leaves wasm memory at 755 MB.
- Separate painted areas of one mark move each round its own centre.
- Adjusted mark cards warp only on the first body material; on garments the mark is warped only in the figure.
- Hair tips and roots need skin weighted to a `Head` node; without it those layers keep the base colour.
- A hair colour reach cannot set `where` and `side` together.
- Preview cards shade hair plainly, and draw dense clothing in full.

## Editor

- Something new stands on what the middle of the view shows, so it may stand in another item.
- Rows of a scroll area that are out of sight still take clicks in `artery.ui`; the editor draws what lies round them later, so that it wins.
- `Check Project` checks levels against the kinds and whether their files are there. It does not read the models and pictures themselves.
- While a level opens, a frame may take 0.15 s, or 0.35 s on one core, and the browser has only one: whole images and parts of models are made at once so that it is ready sooner.
- The editor and its Play do not hand out a game's own `Game.pieces`.
- The script box has no search/highlighting, doesn't save edits back to the `.script.json` file, and doesn't auto-reload the file if it changes on disk.

## World and walkers

- Walkers on different floors, or on and under a bridge, dodge each other through the floor.
- A level larger than memory cannot be loaded in parts.
- Land views take 1.5–15 s to load.
- A plants rule names one prefab file, and copies do not open levels nested in them. Bushes are not solid.

## Effects, sound and animation

- Springs of hair, tails and flesh do not know the ground or other people, and never sleep. After more than a few frames without drawing they catch up only in part. `bounce` with `turn` false is not done.
- Talking moves the mouth by loudness alone, with five shapes.

## Browser and network

- Single steps of loading that remain on one core: shader and pipeline compilation (20–260 ms), one large PNG inflate (~90 ms for 8.4M texels), opening a model file (6.5 ms for 2 MB of glTF JSON, 52 ms when four bodies arrive at once), and reading a character file (~17 ms).
- `gltf/tangents.blood` cuts the work of `Part.add_tangents` in `model/` into steps, so the same algorithm is there twice; a test holds them equal.
- A browser's memory ends at 4 GB. Six different people take 1.7 GB, sixteen 1.9 GB, and every model and shapes file read stays, so a level with very many models may stop the page.
- A game in the browser always joins `127.0.0.1:8765`.
- Desktop and browser may differ by a few steps of 255 with water and effects.

## Coming from game2

- No counterpart for `core.soft_body`, `core.world_streaming`, or a random pool in one scatter rule.
- `core.prefab_instance` is a nested `level`, whose `changes` cannot add or remove items or parts.
- `core.bounce` overrides for one character, and an overall softness, are not read. `tissue` and `muscles` extras are ignored.
- `core.animator` has only `figure.rig` in its place.

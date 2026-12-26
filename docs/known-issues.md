# Known issues

What is wrong, weak or missing and known. Whoever finds something adds a line; whoever mends it takes the line out in the same commit. Worst first in each part. What needs a decision says so.

## Shaders and materials

- The lower lid rim and inner eye corner of the V5 heads other than the lean woman have one fixed pink. On dark skin they glow like a painted line until the models take the skin colour there.
- Hair cards are cut at half their alpha, so their edges are hard. Lashes and brows cast no shadow; the shade on the eyeball comes from the eye shader.
- Cloth weave uses the model’s UV scale. Coarse silhouettes still show through silk highlights.
- Unlit veils use display colour for alpha-over blending. Additive effects and canvases that store raw light stay in scene units.
- On models without a cornea, the wet shell follows the iris and pupil normals. Flat eye cards have no curvature of their own.
- Skin models without a bound roughness map, relative undertone map or `_DETAIL.yzw` masks keep even gloss and even colour (nothing is guessed by position); ear meshes without UVs skip UV-tiled pores and freckles.
- Own `.wgsl` shaders on models and figures leave out the material's occlusion map (occlusion stays 1) so four shader textures fit WebGPU's limit.
- The words of a shader fault differ between desktop and browser, as their compilers do.

## Light

- Automatic room lighting fits the first camera. Furniture can shorten its six rays, and a doorway can extend the grid into the next room. A changed fit needs fresh light. Use a fixed `light_grid` for large or connected rooms.
- A probe inside a person or another skinned figure is not cleared. It looks out through skin, which has one side, but two-sided clothes can darken it for a moment.
- Contact shadows see a margin 75% wider than the picture; a caster further past the edge still fades.
- Fog shafts are carried on the fog volume, so very narrow openings still blur through its cells, and low quality draws no fog volume.
- Extreme exposed cores (> 500×) still roll to warm white.
- The soft edge of a shadow is at most 24 texels of its map wide for a lamp and 20 for the sun, so a big close lamp casts a harder edge than it should.

## Drawing

- What cannot be seen behind something near is still drawn (no culling by depth).
- Lit and burning particles sort among themselves when given the camera. Ribbons, tails, glowing sprites and water still sort as whole draws, so a game must put particles after water that lies behind them, as `demos/water` does.
- Small fast drops, such as `splash`, look faint over bright water.
- Smoke takes the shadows of solid things but casts none, on the ground or on itself, and tails and trails take no light. Smoke is made of sprites: a camera inside it sees them fade out, not a thick cloud.
- See-through models cost a draw each. Widely different detail models can show a stipple in the transition before temporal smoothing settles or with it off.
- The finest detail of ground fades out about 100 m away, and is filtered at most as many times along the view as the quality's `anisotropy`, so that from very low down it still softens before that. Clouds use five samples through a shallow layer and can still look flat near the horizon.
- Leaves are flat cards. From a hand's breadth away their edges and the folds of a twig show, and close pine needles are coarse.
- Plants are 18 species with one shape each, turned, sized and tinted. Two oaks side by side with the same turn look alike.
- Rock faces close up show flat broken blocks of about half a metre, which look laid like paving where a cliff is smooth and even.
- Grass casts no shadow. Its gusts always blow the same way; only how hard follows the level's wind.
- The nets of light on a bed under water and the shafts seen from below are patterns, not traced waves. They know the direct sun but not the shadows of what stands in its way, so they also show on a bed in shade.
- Rivers know what stands in them only by what is in the picture, so the wake of a stone ends where the stone leaves the view. Rapids are drawn as slope, foam and rough water; the surface itself stays smooth.

## People

- Faces close up, on all but the lean woman: the corners of a closed mouth run on as a thin line with a small hook, those of a wide open one look jagged, and the line of the lower lid is hard. In shade faint dots show at the root of the nose.
- The lean woman close up: curly hair pieces are still angular/coarse (with a bit of ear poking through curly sides), curtain/framing fronts read as bands, combed-back hair has small temple tufts and grey streaks on very dark hair, and there are no loose flyaways. Lashes look pale and sparse from the front, the eye area and lid transitions still look a little glassy/synthetic, the pores of the ears hardly show, and the East Asian likeness still needs eyelid, brow, cheek and skin polish. Her files are larger (body `.shapes` 15 MB, hair 68 MB), and people with them take longer to appear in a level.
- Long locks can still part at the shoulder blades with stoop, rounded back and forward shoulders all at their limits.
- The buzz cut goes with high ties only, not with low ones, sides or backs. The crossing locks of the crew cut look woven up close.
- When seated with very short arms on a long torso, only the fingers reach the thighs: palms hover up to 7 cm or lie in the hip. With very short legs and feet flat on the ground, the thighs slope down in front of the seat.
- On the cart people of other builds hold their hands up to 17 cm wider apart or closer than the clip does. Nothing holds hands to the reins: a `Sit` track in the `DriveCart` clips would lay them on the thighs, which puts them further off still, and a held limb without `on` is taken for a leg. It needs a hold of its own for hands that keep to a thing.
- Feet of changed bodies slide up to 3 mm more than those of the made ones, and up to 7 mm in turns on the spot. The clips themselves slide 5–8 mm walking and 13–50 mm in those turns.
- Clothes (parked until the owner asks): ragged edges at hems and collars, waistbands standing off, skirts and hoods that poke through, looser cuts missing.
- A changed hairstyle or piece takes 1.2 s to show (about 1.0 s re-dressing the worn pieces and 0.1 s baking), more than 2 s the first time.
- Long hair in four pieces with a short beard has about 27,000 triangles, and a head with a part in every hair and beard slot almost 50,000.

## Creator

- Dressing and baking 21 styles on one head costs 31 s.
- Creator previews read every worn piece's `.shapes` sidecar through the shared packed reader and apply it per part, which costs 4–19 ms of reading per changed model and keeps at most 64 MB of sidecar files in the asset store. Changing a shape or feeling invalidates the person mesh cache and re-extracts the visible person's meshes until they settle; body choice cards stay neutral and skip shape weights, and showing all four V5 body cards reads four 30 MB body models. In the browser, scrolling through all V5 hair, beard and ear cards read 69 sidecars (about 21 MB) and left wasm memory at its 755 MB high-water mark.
- A mark whose picture paints separate rest-surface islands transforms each island around its own centre as its own decal. Adjusted mark preview cards warp against the first body material a mark reaches, so a mark reaching a worn garment warps only in the dressed figure.
- Measuring hair tips and roots from the scalp needs skin weighted to a `Head` node on the model; a model without that head skin has no scalp ellipsoid, so its tip and root layers stay at the base colour.
- A hair layer colour reach cannot set `where` and `side` together, and creator preview cards blend hair layers with the same thresholds under flat studio shading rather than the figure's full strand lighting.
- Creator previews do not simplify dense geometry; a full-person backdrop with several clothing pieces costs more triangles than a head-only one.

## World and walkers

- Walkers on different floors or on and under a bridge dodge each other through the floor.
- A level larger than memory cannot be loaded in parts yet.
- Land views take 1.5–15 s to load.
- A plants rule names one prefab file; several need a rule each. Copies do not open levels nested in them. Bushes are not solid.

## Effects, sound and animation

- Springs of hair and tails do not know the ground or other people.
- Mouth movement while talking comes from loudness alone, with five shapes.

## Browser and network

- A browser's memory ends at 4 GB. Six different people take 1.7 GB and sixteen 1.9 GB. Every model file that was read, and every shapes file of a person in a level, stays in memory, so a level with very many different models may still stop the page.
- Opening things while playing stops the browser for 0.2–1.1 s.
- A game in the browser always joins `127.0.0.1:8765`; no address can be typed.
- The view in the browser and on the desktop may differ by a few steps of 255 with water and effects.

## Coming from game2

- No counterpart yet for: `core.prefab_instance` with its own changes, `core.soft_body`, choosing at random from a pool in one scatter rule, all of `core.animator`.

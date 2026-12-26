# Known issues

What is wrong, weak or missing and known. Whoever finds something adds a line; whoever mends it takes the line out in the same commit. Worst first in each part. What needs a decision says so.

## Shaders and materials

- The lower lid rim and inner eye corner of the V5 heads other than the lean woman have one fixed pink. On dark skin they glow like a painted line until the models take the skin colour there.
- In toon, hair that turns away from the eye goes white where the rim is wide, as on a combed-back head seen from the front.
- The `under_eyes` mark has one violet pink, which looks painted on dark skin.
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
- Very bright emission behind semi-opaque smoke still desaturates where smoke covers the flame before film, and extreme exposed cores (> 500×) still roll to warm white.
- Wide soft lamp shadows on rigid surfaces (such as a studio backdrop) still rotate their disc with spatial dither and can show faint grain in still views.

## Drawing

- What cannot be seen behind something near is still drawn (no culling by depth).
- Soft sprites sort within their batch when given the camera. Ribbons and separate batches still sort as whole draws.
- See-through models cost a draw each. Widely different detail models can show a stipple in the transition before temporal smoothing settles or with it off.
- In low, fast views, ground detail softens at grazing angles. Clouds use five samples through a shallow layer and can still look flat near the horizon.
- Underwater light uses a wave approximation and direct sunlight. It does not trace the shadows of objects between the surface and the bed.

## People

- Faces close up, on all but the lean woman: the corners of a closed mouth run on as a thin line with a small hook, those of a wide open one look jagged, and the line of the lower lid is hard. In shade faint dots show at the root of the nose.
- The lean woman close up: curly hair pieces are still angular/coarse (with a bit of ear poking through curly sides), curtain/framing fronts read as bands, combed-back hair has small temple tufts and grey streaks on very dark hair, and there are no loose flyaways. The pores of the ears hardly show, and at extreme slider mixes brow hairs still dip into the skin because her brow model does not set `"sink": -0.004` yet (with it, her ~7 MB of brow correction shapes can likely go). Her files are larger (hair grew 37→68 MB), and people with them take longer to appear in a level.
- The lean woman's eyes: the background shows through small gaps at the outer corners, and at extreme brow and eye sliders the ball or a dark slit shows through the upper lid.
- Long locks can still part at the shoulder blades with stoop, rounded back and forward shoulders all at their limits.
- The buzz cut goes with high ties only, not with low ones, sides or backs. The crossing locks of the crew cut look woven up close.
- When seated with very short arms and a large belly, fingers can reach the lap while palms still hover or sink into the thighs. Seats of the most changed people are up to 25 mm too low or too high. The forearms of the very heaviest men still sink partly into the side of the belly, nearly half of their skin, the hands of the very heaviest women lie a little off the thighs, and on the cart these people hold their hands wide apart.
- Under a walker, a foot of a changed body still slides up to 9 mm while it stands, as long legs over an unchanged foot do not go back evenly. Figures with a rig set their own rates and do not count leg length. Soles sink up to 6 mm with short legs and 11 mm with very large feet.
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

- Trails are not kept in a snapshot, and particles cannot leave trails by themselves.
- Springs of hair and tails do not know the ground or other people.
- Mouth movement while talking comes from loudness alone, with five shapes.

## Browser and network

- A browser's memory ends at 4 GB. Six different people take 1.7 GB and sixteen 1.9 GB. Every model file that was read, and every shapes file of a person in a level, stays in memory, so a level with very many different models may still stop the page.
- Opening things while playing stops the browser for 0.2–1.1 s.
- A game in the browser always joins `127.0.0.1:8765`; no address can be typed.
- The view in the browser and on the desktop may differ by a few steps of 255 with water and effects.

## Coming from game2

- No counterpart yet for: `core.prefab_instance` with its own changes, `core.soft_body`, choosing at random from a pool in one scatter rule, all of `core.animator`.

# Known issues

What is wrong, weak or missing and known. Whoever finds something adds a line; whoever mends it takes the line out in the same commit. Worst first in each part. What needs a decision says so.

## Shaders and materials

- Cotton, knit and denim look nearly the same; silk and satin break into small patches of light on coarse folds.
- See-through `unlit` surfaces mix with the light behind them before exposure. Only solid and cut-out surfaces keep their exact display colour.
- Eyes without a `cornea` material have no bending front or catchlight.
- Skin wet and dry places follow the model's thickness, not a painted roughness map.
- Own `.wgsl` shaders on models and figures leave out the material's occlusion map (occlusion stays 1) so four shader textures fit WebGPU's limit.
- The words of a shader fault differ between desktop and browser, as their compilers do.

## Light

- Noon without a mood looks dull: sunlit ground is a middle grey. Only the mood `clear_noon` is bright, by an exposure of 2.85 and another film.
- Shade shortly before sunset has a green tinge.
- A probe inside a model or a figure is not known to be in a solid, by the picture or by Add Light Grid; those inside plain shapes are.
- Fog fades the sky into its light only where the fog volume is drawn; with no fog cells the horizon sky stays clear.
- Rooms without a `light_grid` stay flat: only the sky lights their shade.
- Contact shadows see a margin 75% wider than the picture; a caster further past the edge still fades.
- Fog shafts are carried on the fog volume, so very narrow openings still blur through its cells, and low quality draws no fog volume.

## Drawing

- What cannot be seen behind something near is still drawn (no culling by depth).
- Soft sprites of effects are not sorted by depth among each other.
- See-through models cost a draw each. Detail levels switch without a fade.
- Water: rivers and the light patterns under water are simple.

## People

- Faces close up: the corners of a closed mouth run on as a thin line with a small hook, those of a wide open one look jagged, and the line of the lower lid is hard. In shade faint dots show at the root of the nose.
- On very stooped people the ends of long hair fan out over the shoulders and stand a little off the back.
- The buzz cut goes with high ties only, not with low ones, sides or backs. The crossing locks of the crew cut look woven up close.
- Sitting: very short arms do not reach over a big belly; the hands then lie up to 50 mm in or 40 mm above the thighs. Seats of the most changed people are up to 25 mm too low or too high. The forearms of the very heaviest men still sink partly into the side of the belly, nearly half of their skin, the hands of the very heaviest women lie a little off the thighs, and on the cart these people hold their hands wide apart.
- Under a walker, a foot of a changed body still slides up to 9 mm while it stands, as long legs over an unchanged foot do not go back evenly. Figures with a rig set their own rates and do not count leg length. Soles sink up to 6 mm with short legs and 11 mm with very large feet.
- Clothes (parked until the owner asks): ragged edges at hems and collars, waistbands standing off, skirts and hoods that poke through, looser cuts missing.
- A changed hairstyle or piece takes 1.2 s to show (about 1.0 s re-dressing the worn pieces and 0.1 s baking), more than 2 s the first time.
- Long hair in four pieces with a short beard has about 27,000 triangles, and a head with a part in every hair and beard slot almost 50,000.

## Creator

- Dressing and baking 21 styles on one head costs 31 s.
- Creator previews read every worn piece's `.shapes` sidecar through the shared packed reader and apply it per part, which costs 4–19 ms of reading per changed model and keeps at most 64 MB of sidecar files in the asset store. Changing a shape or feeling invalidates the person mesh cache and re-extracts the visible person's meshes until they settle; body choice cards stay neutral and skip shape weights, and showing all four V5 body cards reads four 30 MB body models. In the browser, scrolling through all V5 hair, beard and ear cards read 69 sidecars (about 21 MB) and left wasm memory at its 755 MB high-water mark.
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

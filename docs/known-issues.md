# Known issues

What is wrong, weak or missing and known. Whoever finds something adds a line; whoever mends it takes the line out in the same commit. Worst first in each part. What needs a decision says so.

## Shaders and materials

- Light from behind hardly shows in hair and ears: their own shadow stops it.
- Skin in open shade turns blue under a blue sky.
- Beards and curls show small grey dashes in the sun.
- Cloth uses the ordinary surface: no fabric kinds yet.
- `unlit` colours come out far too dark in daylight, as the exposure of the picture still counts for them.
- A highlight stretched by `stretch` bends into a hook on balls.
- Eyes without a `cornea` material have no bending front or catchlight.
- Skin wet and dry places follow the model's thickness, not a painted roughness map.
- Own `.wgsl` shaders on models and figures leave out the material's occlusion map (occlusion stays 1) so four shader textures fit WebGPU's limit.
- The words of a shader fault differ between desktop and browser, as their compilers do.

## Light

- The first pictures are too dark until the exposure settles.
- Contact shadows leave a stipple on cloth and hair.
- Half-smooth metal (roughness near 0.3) mirrors its surroundings with coarse grain at the lower edge.
- Screen mirrors only work together with temporal smoothing; there are no sharp shafts of light.

## Drawing

- What cannot be seen behind something near is still drawn (no culling by depth).
- Soft sprites of effects are not sorted by depth among each other.
- See-through models cost a draw each. Detail levels switch without a fade.
- Water: rivers and the light patterns under water are simple.

## People

- With extreme mixes of head size, weight or posture and long hair, tips can sink up to 13 mm into neck or shoulders.
- Heavy men with several strong jaw shapes look like caricatures. A control has one random range for all bodies, so soft and strong faces cannot lean by body.
- A blink during full `Surprised` leaves a slit. Fear and disgust have no shape of their own.
- The length and wave sliders of short beards do nothing because `BeardLong`, `BeardShort` and `BeardWave` in `beard_base_short.shapes` are zero-delta shapes; they are hidden.
- Long locks beside a bun are thin. Spikes are only acceptable. The buzz cut does not go with tied hair, sides or backs.
- Sitting: hands sink 26–54 mm into fuller thighs, long legs sit some 40 mm too high, soles are off the floor by 5–13 mm.
- Feet slide with long or short legs, as walkers do not count leg length yet. Soles sink up to 6 mm with short legs and 11 mm with very large feet.
- Very muscular women show a hard edge between shoulder and chest and small holes at the back of the top. Very heavy running men show a small tear in the shorts.
- Clothes (parked until the owner asks): ragged edges at hems and collars, waistbands standing off, skirts and hoods that poke through, looser cuts missing.
- A changed hairstyle or piece takes 1.2 s to show (about 1.0 s re-dressing the worn pieces and 0.1 s baking), more than 2 s the first time.
- The heaviest hair with a full beard has about 27,000 triangles; hair base shape files are 9–13 MB each.

## Creator

- Hair style buttons have no preview thumbnails; dressing and baking 21 styles on one head costs 31 s.

## World and walkers

- Walkers on different floors or on and under a bridge dodge each other through the floor.
- A level larger than memory cannot be loaded in parts yet.
- Land views take 1.5–15 s to load.
- A played level draws pink boxes for a person whose file is wrong, without saying why.
- A plants rule names one prefab file; several need a rule each. Copies do not open levels nested in them. Bushes are not solid.

## Effects, sound and animation

- Trails are not kept in a snapshot, and particles cannot leave trails by themselves.
- Springs of hair and tails do not know the ground or other people.
- Mouth movement while talking comes from loudness alone, with five shapes.

## Browser and network

- Opening things while playing stops the browser for 0.2–1.1 s.
- A game in the browser always joins `127.0.0.1:8765`; no address can be typed.
- The view in the browser and on the desktop may differ by a few steps of 255 with water and effects.

## Coming from game2

- No counterpart yet for: `core.prefab_instance` with its own changes, `core.soft_body`, choosing at random from a pool in one scatter rule, all of `core.animator`.

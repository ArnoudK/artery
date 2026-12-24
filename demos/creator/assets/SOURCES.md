# Creator demo assets

Everything here belongs to this demo and is our own work, released under CC0 1.0 except the
fonts.

- `models/creator_body.glb`, `creator_clothes.glb`, `creator_hat.glb` and their `.shapes`
  files are a small low-poly toy adventurer made for this demo with Blender 5.3 and the
  scripts in `../tools/`. The body carries simple skin, face and creator shapes
  (`Smile`, `Broad`, `Slim`), the clothes are a tunic, trousers and boots, and the optional
  hat is a cap. The armature has `Idle` and `Walk` clips.
- `models/creator_hair_*.glb` and their `.shapes` files are small stand-in hair bases and
  region pieces (short and buzz bases, fringe and swept fronts, quiff and top bun, side locks
  and braids, bob and long backs, ponytail and twintails) grown by `../tools/make_doll.py`
  and `../tools/make_shapes.py` until the real V5 hair pieces replace them. They carry the
  shapes the stand-in asks and sliders use (`CombUp`, `TuckBangs`, `GatherBack`, lengths and
  volumes).
- `creator.character.json` describes that one body, its outfit, optional cap and modular hair
  slots, the `Smile` and `Build` controls, the hair sliders, ready-made hairstyle presets and
  colour palettes, with random people rolling a hairstyle most of the time.
- `level.json` is the little stage the demo opens: a round pedestal under a wooden arch,
  warm sun, cool fill and rim lamps, and Pip standing on the pedestal.
- `fonts/` copies the Alegreya Sans and Barlow Condensed fonts under their SIL Open Font
  License files (`.OFL.txt`).

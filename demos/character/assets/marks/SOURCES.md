# Character mark textures

These thirteen 2048 × 2048 RGBA mark masks were generated for this project from the V5
body skin UV atlas with a fixed seed. They are our own work, released under CC0 1.0.

Each mask was evaluated on the current V5 body's 3D skin surface in rest pose (the calm
faces with the new mouth, lids and brows) and rasterised into the shared V5 skin UV
layout (all skin mesh islands), so it lies across UV seams without stretching. Edges are
soft; the RGB is white and only alpha carries the mark shape, so a character file's mark
colour, opacity and material reaches choose the final appearance.

| File | What it draws |
| --- | --- |
| `freckles.png` | Many small varied soft freckles over the nose bridge and cheeks |
| `moles.png` | Scattered small moles on the face, neck and body |
| `blush.png` | Soft cheek and nose-bridge blush, weaker than a full flush |
| `stubble.png` | Short hair strokes densest on chin, moustache, jaw and sideburns, off the lips |
| `eye_shadow.png` | Soft shadow over the upper lids up to the brows and at the outer corners |
| `lipstick.png` | Clean-edged tint following the modelled lip shape |
| `scar_face.png` | Thin broken diagonal one-sided scar through a brow and cheek |
| `scar_arm.png` | Two short tapered one-sided scars on the front of the forearm and upper arm |
| `face_paint.png` | Two cheek stripes per side, a forehead diamond and a nose dot |
| `tattoo_arm_band.png` | Ring, wave and dot upper-arm band |
| `tattoo_forearm.png` | Ring, chevron and dot forearm band |
| `tattoo_back.png` | Sunburst mandala with outer dot ring between the shoulder blades |
| `vitiligo.png` | Soft bilateral patches around eyes/cheeks, backs of hands, forearms and torso sides |

Seed `20261224` produced this set. They are also copied beside the V5 character file
under its `marks/` folder, where `v5.character.json` names them.

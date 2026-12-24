# Character mark textures

These thirteen 1024 × 1024 RGBA mark masks were generated for this project from the V5
body skin UV atlas with a fixed seed. They are our own work, released under CC0 1.0.

Each mask was evaluated on the body's 3D skin surface in rest pose and rasterised into
the shared V5 skin UV layout (both skin mesh islands), so it lies across UV seams without
stretching. Edges are soft; the RGB is white and only alpha carries the mark shape, so a
character file's mark colour, opacity and material reaches choose the final appearance.

| File | What it draws |
| --- | --- |
| `freckles.png` | Soft warm dots over the nose bridge and cheeks |
| `moles.png` | Scattered small moles on the face, neck and body |
| `blush.png` | Soft cheek and nose-bridge blush |
| `stubble.png` | Soft follicle grain over moustache, chin, jaw and sideburns |
| `eye_shadow.png` | Soft shadow over the upper lids and outer corners |
| `lipstick.png` | Lip-shaped tint following the modelled lips |
| `scar_face.png` | Thin broken diagonal scar through a brow and cheek |
| `scar_arm.png` | Two short thin forearm and upper-arm scars |
| `face_paint.png` | Two cheek stripes per side, a forehead diamond and a nose dot |
| `tattoo_arm_band.png` | Ring, wave and dot upper-arm band |
| `tattoo_forearm.png` | Ring, chevron and dot forearm band |
| `tattoo_back.png` | Sunburst mandala with outer dot ring between the shoulder blades |
| `vitiligo.png` | Irregular soft-edged depigmented patches on cheek, neck, arms and back |

The marks are also copied beside the V5 character file under its `marks/` folder, where
`v5.character.json` names them. Seed `20261224` produced this set.

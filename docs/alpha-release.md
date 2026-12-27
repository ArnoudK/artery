# Alpha release

What the alpha is, what was checked for it, and what is still to be decided. Checked on 27 December 2026 with Blood 0.0.25 on Linux x86-64.

## What it is

- The engine, and the studio editor over it, for Linux on x86-64 and for browsers with WebGPU. Both run the same engine code.
- The level format, the packages and the commands may still change without a way to bring old files along.
- What is known to be wrong or missing stands in [known-issues.md](known-issues.md).

## What was checked

| Check | Result |
| --- | --- |
| `blood check` | clean |
| `blood lint` | no warnings; style advice remains |
| `blood test` | all 849 pass, run in four parts |
| Studio, desktop: `blood build studio_demo.main --release -o build/studio` | builds, starts, draws |
| Studio, browser: `blood build studio_web --release --emit cdylib --target wasm32-unknown-unknown -o build/studio_web/program.wasm` | builds, starts, draws in Chromium |
| `level.json` in the editor, 1280 by 720, desktop beside Chromium | the same but for one pixel, by one step of 255 |

Not checked: the other demos as release builds, Firefox and Safari, other graphics cards than the one of this machine, and the editor by hand in a window.

## What changed for it

- `--help` and `-h` list every option. A wrong command line gives its reason and points there, and a folder that is missing or is a file is told apart.
- The page says what to do when it is opened straight from a disk or when one of its scripts is missing; it stayed at `Loading` before. It also says when the program has ended.
- The page's title stays `Artery`. Only `?shot=` turns it into `done` or `failed`.
- The licence of the fox's rig is named rightly in the `reload` demo.

## Changes for the README

These are for the owner, as `README.md` has local edits.

1. Under Prerequisites, `Blood 0.0.23` becomes `Blood 0.0.25`.
2. Under Prerequisites, `any static file server that sends .wasm as application/wasm` becomes `any static file server`. The page no longer depends on that type.
3. In the table under Options, a first row:

   ```md
   | `--help` | | lists the options |
   ```

4. In the table under How it fits together, after the row of `terrain`:

   ```md
   | `sdf`, `props` | Shapes given by distance and closed meshes of them; weathered things for villages and roads, from a kind, a seed and an age |
   ```

5. Below the title, a line such as: `This is an alpha: formats and packages still change.`

## To decide before publishing

- [ ] **Licence.** There is no `LICENSE` at the top, so nobody else may use or copy the engine yet. Only `sdf` has one: MIT, from Bloodshot, which must stay with it. Fonts are under the Open Font License, and some sample models under CC BY 4.0, which asks for the credits in each `SOURCES.md`. `desktop/pads_known.h` carries its zlib notice.
- [ ] **Programs or source only.** Built programs contain wgpu-native, and must then carry its licence and the notices above.
- [ ] **Version and tag.** No version is named anywhere, and there is no release tag. `v0.1.0-alpha.1` would do.
- [ ] **V5 people.** The models are not in the repository: 966 MB in the working folder. Leave them out, or publish them apart with a licence and a checksum.
- [ ] **`demos/peek`.** It paints terrain tiles to a picture, but is no member of the workspace, so nothing checks it. Add it or remove it.

## To publish

- [ ] Merge, then run `blood check`, `blood lint` and `blood test` once more on the merged tree.
- [ ] Apply the README changes and add the licence.
- [ ] Follow the README from a fresh clone, on a machine without Blood or wgpu-native.
- [ ] Tag and push.

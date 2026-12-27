# The editor

`artery.editor` is a studio editor for any `artery.engine.Game` that is `std.Storable`. `demos/studio` runs it over a small valley game; the [README](../README.md#the-editor) says how to build it and lists the keys.

## Projects

`FOLDER` (or `--assets FOLDER`) names the project folder: `project.json`, levels, models, pictures and sounds, and the interface fonts `AlegreyaSans-Regular.ttf`, `AlegreyaSans-Bold.ttf` and `BarlowCondensed-SemiBold.ttf` under `fonts/`. Without arguments, `studio` opens `demos/studio/assets` with editing enabled; pass `--read-only` to disallow file changes. A project opened later may leave the fonts out; those of the first folder are then used.

```json
{"version": 1, "name": "Valley", "start": "level.json", "levels": ["level.json", "portrait.level.json"]}
```

- **Levels** are files called `level.json`, in any folder, or ending in `.level.json`. `File › Levels…`, or a click on the level's name in the top bar, lists them: click one to open it, `Open first` chooses the project's start, and `Unlist` takes one off the list but keeps its file. Levels that are not listed show below, with `Add`. A double click in the Files panel opens one too.
- `File › New Level…` asks for a path, writes an empty level and lists it. Each level keeps its own view while the editor runs, and unsaved changes are asked about first.
- **`File › Open Project…`** shows the computer's folders on the desktop, and needs `--edit`. A folder without a `project.json` can be made into a project. One that cannot be read is reported and never replaced unasked.
- **In the browser** a project lives in the page's private store, first filled from `assets/project.zip`. The Files panel shows the mode and can export a zip. With the File System Access API, `Open Project…` and the panel's `Folder` button open a real folder, and the editor starts anew on it.

## The window

- **Top bar**: menus (`File`, `Edit`, `Add`, `View`, `Tools`, `Play`, `Help`), the file's name with a `*` when unsaved (at every width), snapping, local axes, grid, `Level light`, the four tools, and Play, Pause, Step and Stop.
- **`Level light`** (`Light` on a narrow window) is off by default: a calm neutral light for work. On, the level has its own `surroundings`, `sun` and `camera` or `follow` view, as in play. Off returns to the same working camera.
- **Left**: the tree over the project files. **Right**: `Parts`, `History` and `Creator`. Drag dividers to resize, fold panels with their arrows; the layout is remembered.
- **Status bar**: selection count, camera, last message and faults. Click the fault count for a list that jumps to the item. `Ready` means that nothing is still loading. While a level or Play opens, images and models are made on all cores, and single frames may take long; after that, new files come in bit by bit.

## The view

- **Select** (`Q`): click, drag a box round several, or click empty space to clear. `Shift` adds and `Ctrl` toggles.
- **Fly**: hold the right mouse button and move; `W` `A` `S` `D` fly, `Q` and `E` go down and up, `Shift` goes faster, the wheel changes the speed.
- **Orbit**: drag with the middle button, or `Alt` and the left one; with `Shift` it pans. The wheel zooms toward the pointer.
- **Handles**: drag an axis, a ring or the centre. `Ctrl` ignores snapping for that drag, and `Esc` puts everything back. While dragging, the view and status bar show the delta (metres, degrees or factor) and snap step. A drag is one undo step.
- **Cameras**: `0` looks through the selected camera (or the level's only one), `Ctrl+Shift+F` aligns the selected camera to the current view, and `Home` returns to the opening view.

## Tree

- `+` and the `Add` menu insert ready-made templates (Empty, Block, Prop, Lamp, Spot Lamp, Sun, Sky and Air, Camera, Model, Figure, Character, Terrain, Water, Effect, Sound, Light Grid — only kinds the game has) at the middle of the view and select them; the same entries are in `Ctrl+Shift+P`.
- Something new never stands in another item. If there is no room at the middle of the view, it goes to the nearest place that leaves half a metre free to every other, by their sizes: a click on Cottage again and again makes a row of cottages, each an undo step of its own. With snapping, places are whole snap steps.
  - On top of something wider it stays on top, such as a crate on a floor. On its like or something smaller it goes beside that.
  - Things in the way are only those as high up as itself, so a lamp may hang over a low crate. A prop's size is known before it is made; a model counts as a metre wide until its file has been loaded once.
  - Flat grounds, terrain, water, plants, light grids, suns, skies, cameras, items without parts and a room that the eye is in leave room for other things. A new `Camera`, `Terrain` or `Water` always goes to its own place.
- `Prop` opens a list beside the menu with every kind the game's [`prop`](levels.md) part offers, such as Stone Bridge, Barrel or Cottage. Each is one item, solid, on the ground. In the search, `prop` lists them all.
- Right-click an item for its menu (Rename, Duplicate, Frame, Drop to Ground, Group, Hide, Lock, Copy ID, Copy Item JSON, Delete). Drag a row onto another item to reparent it while keeping its world place. `Shift` and `Ctrl` clicks extend and toggle the selection.
- The eye (`H`) hides an item from view and picking; the lock (`Shift+L`) keeps it from being moved or edited. Search finds by name, kind or id.

## Parts and history

- The pose comes first: `Place`, `Turn` in degrees and `Scale`, each with a `Reset` button. Drag a number to scrub it, or type one and press `Enter`.
- Each part header collapses/expands on click, has `Copy` and `×` to remove it, and turns red with inline fault text when invalid. `Add part…` searches the game's kinds.
- A value that is not in a list shows as it is, with `(missing)`. Colour channels go above 1 for HDR light. Edits reach every selected item.
- `History` lists every step by name, summary (`Move Pillar (+0.5, 0, 0)`), and action/item counts; hover shows the full line. Click any row to jump to that step; undone steps stay dim until new edits happen; a green dot marks the saved step.

## Creator

Select one item with an `appearance` part. The panel is [`artery.creator`](characters.md#the-creator), which any game can draw.

- Search covers every group, or choose one. A group shows presets, then slots as preview cards, controls as sliders, colours as swatches and marks as switches. Hair lists the base, then front, top, sides, back and tied pieces; only sliders that act on the worn pieces show.
- A pinned choice has a dot, and a `×` to release it. `Dice` rolls one group and pins everything outside it, `Dice all` rolls what is unpinned, and `Reset` clears pins, body, height and seed.
- `Save look` and `Load look` use a project file; `Copy look` and `Paste look` carry a look to another character.
- `Face`, `Body`, `Hands` and `Feet` frame those parts. Every change is one undo step.

## Models, figures and lights

- Drag a `.glb` or `.gltf` from the files into the view. A rigged one offers `Model` or `Figure`. `Real size` asks for a height in metres and sets an even scale.
- A figure has a clip list, morph sliders with a search field, and a bar to preview clips: `Play` or `Pause`, a time slider, and `Bones`. A preview never changes the level.
- A selected lamp or sun shows its shape, reach or direction as lines. A sun follows its hour, day and latitude while `by_time` is on; editing those turns it on, and editing its direction or light turns it off.
- `Add › Light Grid` fits light probes round the selection, or solid things near the view.
- `demos/studio/assets/portrait.level.json` is a portrait set to place in a level: backdrop, floor, key, fill and rim lamps, and a camera.

## Files

- Search filters by name or path, and pictures and models have thumbnails. Drag a model, picture, sound or `.level.json` into the view to place it; a level becomes a nested one.
- `Rename` and `Move` ask before replacing, and offer to update the levels and character files that use the file. `Remove` asks, and warns which of them would miss it. `project.json`, the open level and the one that opens first cannot be removed.
- Drop files onto the desktop window, or use `Import` in the browser: a zip is unpacked, whole files go to the project root.

## Play

`Play` starts your `Game` from the level as it is being edited, on its own stage with its own camera and sound. `Stop` gives back level, selection and camera untouched. A `Problems` panel lists what is wrong with the level or its files.

## Saving, and working with another program

- A save writes a whole new file and renames it into place. Undoing every step gives back the first text bit for bit.
- Unsaved changes, of the level and of the text in the script box with its path, are copied to the host's store every ten seconds. The next start offers `Recover unsaved edits`, with `Restore` or `Discard`. What is restored is still unsaved, and a script's file is compared with what it was. The copy goes once all is saved.
- The editor watches the open level and its models and rigs. **To change a level from a script or agent, write the file atomically.** Without unsaved edits it reloads at once as one undoable step (`External edit: <path>`) keeping camera and surviving selection; with unsaved edits it asks `Keep mine` or `Take theirs`. A faulty file leaves the last good level in place and lists its faults until mended (and a broken first level opens once fixed). A save over a file that changed since it was read is refused, with an offer to overwrite. Ids are 16 hex digits and never 0; see [levels.md](levels.md#the-file).
- **For agents and scripts**: `Tools › Copy Camera` copies `EX EY EZ TX TY TZ FOV` for `--camera` (`Copy Camera for Browser` copies `camera=...`); `Copy Scene Summary` copies path, camera, item tree and faults; `Edit › Copy ID` and `Copy Item JSON` copy the selection; `Tools › Copy Part Schema` copies `Kinds.schema_json()`; `Tools › Check Project` checks every level in the project and lists faults in Problems.
- **Scripts (`Ctrl+E`)**: `Tools › Run Script…` (also double-click/right-click a `.script.json` in Files, or `Tools › Copy Script Example`) lets you preview (`Dry Run`) or atomically apply (`Apply` / `Ctrl+Enter`) a JSON action script as one undoable step, with a copyable JSON report (`Copy Report`). Locked items are refused. See [levels.md](levels.md#scripts-of-actions).
  - The text and its file stay while the dialog is shut, until the editor closes. A `*` marks unsaved changes.
  - `Save` (`Ctrl+S` in the dialog) writes the open file, or asks for a path when there is none, such as `scripts/yard.script.json`. `Save As…` always asks. The folder is made if needed.
  - A save that fails says why in the report and keeps the text. A file that another program changed, or that is already there, is written over only when you say so.
  - `Ctrl+F` finds in the script: a bar over the text counts the places (`2 / 7`) and marks them. `Enter` or `↓` goes to the next, `Shift+Enter` or `↑` to the one before, round at the ends. Big and small letters are the same. `Esc` shuts the bar and gives the keys back to the text, where the place found stays chosen.
  - `Ctrl+H` replaces: a second bar takes the words to put in. `Replace`, or `Enter` in that box, replaces the place that is chosen and goes on to the next; `Replace All` does all at once. `Ctrl+Z` takes back each `Replace`, or a whole `Replace All`, from the boxes too.
  - When another program changes the open file, a notice over the text says so, and that there are unsaved changes if there are. Nothing is replaced until you press `Reload`, and `Ctrl+Z` then brings back your text. The file is looked at when the host tells of a change, when the dialog opens and when the window gets the keys back; the last two are what notices a change in a folder picked in the browser. A file that went is told of too.
  - Another script, the example, `Quit` and `Open Project…` ask first about unsaved changes. `Ctrl+Z` also leads back past a change of file, to the earlier text with its own path.
- A changed model reloads in place and keeps the preview's clip, time, morphs, bones and camera.

## Pictures without a window

`--shot` alone runs the demo's scripted tour. With a level, camera or item it saves the editor's picture of that:

```sh
build/studio \
  --shot build/level.png 3 1280 720 \
  --level level.json --camera 6 4.4 8 0 0.5 0 0.75 --frame Pillar
```

The same picture in the browser:

```text
index.html?shot=3&width=1280&height=720&level=level.json&frame=Pillar&camera=6,4.4,8,0,0.5,0,0.75
```

- `--level PATH` is below the assets folder.
- `--camera EX EY EZ TX TY TZ [FOV]` is eye, target and field of view in radians, between 0 and pi, 0.75 if left out.
- `--frame ITEM` selects and fits an item, by name or id. Without `--camera` it keeps the direction of the view.
- `--level-light`, or `level_light=1`, draws with the level's own light and film, and its own camera unless `--camera` is given.
- A missing or faulty level, an unknown `--frame` item (the error lists available item names), or a wrong camera ends the shot with a reason: a nonzero code on the desktop, words in the page in the browser.

## Scripts without a window

`--script` runs a [script of actions](levels.md#scripts-of-actions) on a level and saves it, without a window or a graphics card:

```sh
build/studio my_project --level level.json --script changes.script.json --dry-run
build/studio my_project --level level.json --script changes.script.json
```

- `--level PATH` is below the project folder. Without it the script runs on the level that `start` names in `project.json`.
- `FILE` is looked for from the working folder and then in the project folder.
- The report goes to the standard output as JSON, also that of a script that fails. Reasons go to the standard error.
- The code is 0 when the script did all it says, and 1 otherwise. A script that fails changes no file.
- `--dry-run` tells what would happen and saves nothing. With `--read-only` a script runs only so.
- The save is a whole new file renamed into place. It is refused when the level changed since it was read. A script that changes nothing leaves the file alone.
- An open editor on the same level sees the save as an edit from outside.
- A script that only asks changes nothing, so it serves to look into a level, with or without `--dry-run`. What it asks comes in `queries` of the report:

```json
{"actions": [
{"do": "query", "where": {"part": "lamp"}, "as": "lamps"},
{"do": "query", "where": {"name": "Post*"}, "part": "paint", "field": "color"},
{"do": "inspect", "target": "Pillar"},
{"do": "inspect", "where": {"under": "Yard"}, "as": "yard"}
]}
```

  `query` lists items in short: `id`, `name`, `parent`, `at`, `world` and the kinds of their `parts`, with the `value` of one part or field if asked. `inspect` takes `target` or `where`, and `as?`, and tells items whole: each as the level's file has it, with `turn`, `scale` and every field of every part, and `world` (its place in the world), `children` (ids right below it) and `faults`. `"where": {}` is every item. Both see what the actions before them did.
- It does not go with `--shot`, `--record`, `--replay` or `--sound`. The browser has no command line; `Ctrl+E` runs scripts there.

## Your own game

Write a `Game` and make the program `Editor<YourGame>`:

```blood
namespace my_studio

pub fn main() -> u8 needs {
    std.sys.Clock, std.sys.Dns, std.sys.Env, std.sys.Fs, std.sys.Net, std.sys.Poll, std.sys.Random, std.sys.Stdio, std.sys.TlsRoots
} {
    provide { artery.desktop.Player } { artery.desktop.run<artery.editor.Editor<my_game.Game>>("My Studio") }
}
```

- The web exports are the four calls in `demos/studio/web/exports.blood`.
- The editor opens the level that `start` names in your `project.json`.
- Return an `artery.level.Kinds` with your part kinds added, and the inspector builds their fields. See [Levels](design.md#levels).

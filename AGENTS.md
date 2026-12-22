# Artery

A game engine in Blood for the desktop and the browser. The README says how it fits together.

- Desktop and browser are equal. A feature is done when it works on both, and both draw the same picture.
- Keep engine code pure Blood. C and JavaScript only play streams and pass on input.
- Assume one thread in the browser.
- Decide by what modern engines do well, not by how Bevy does it.
- Do not build tools around `blood build`.
- Fail with a reason on missing or wrong data. Never put a default in its place.
- Draw nothing by a stream that `artery.gpu.Checker` refuses. When a command changes, teach it to the checker.
- Test with seeds, on inputs nobody would think of. Look at a picture after every change to drawing.
- Remove what is replaced. Keep no old versions.

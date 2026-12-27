# Notes on Blood 0.0.25

What the compiler expects, beyond `blood guide`.

## Toolchain

- Run one `blood` command at a time in a checkout; a second makes the first fail with "superseded". Give each its own `--slot NAME` to run several side by side, such as tests of different folders.
- `workspace.blood` names the compiler version, and each checkout uses its own. `blood toolchain install 0.0.25` adds one beside the others.
- After the compiler changed, run `blood check` before `blood test`: tests from a half-built cache end with thousands "refused".
- Build caches live in `~/.cache/blood/v1/ws`, one folder for each checkout, and stay when it goes.
- `blood map --sig 'math.Vec3.*'` lists signatures. The source, with every package and its tests as examples, is at `github.com/anomalyco/blood`.

## Language

- There is no `use`: write full names. One package can span files.
- Give literals a type where nothing else does: `0u64`, `0.0f32`, `[0u32, 1]`. Convert with `.to_f32()`; there is no `as`.
- `let` inside functions is mutable, and there is no local `const`. Shadowing works.
- Closures are passed as arguments and never stored. Write a named `fn` instead of a local helper.
- A closure cannot read a structure whose field the call changes. Take the field out with `std.mem.take(mut x.list)`, and put it back.
- `if x is .Some(g)` gives a copy that cannot be changed. Make a local of it, and put it back with `x = .Some(move g)`.
- What a loop hands out is borrowed. To keep a part of it, clone the part, or loop over what you own with `for x in move list`.
- `a ?? b` of a borrowed `a` is borrowed too, even when `b` is made on the spot. Take `a` with `move`, or use `if a is .Some(x)`.
- Strings interpolate `$name` and `${expression}`. WGSL goes in raw strings, `r"..."`. No file can be embedded.
- Integers trap on overflow. Hashes need `@overflow(wrap)` on the function.
- A field default is a constant: no tuples, no calls that need or fail. A structure over 64 bytes should not be `Copy`.
- `requires` may call only total functions; use `assert` in the body for the rest. `ensures` cannot name the result.
- Trait calls on a type parameter are `Trait.method<T>(...)`. Values kept in a box need `T: std.Storable`.

## Slices and vectors

- Slices have `.len`, `Vec` has `.len()`. Reading `v[i]` of something that is not `Copy` gives a view. A changing slice must be a named place.
- Hand `v.view_of()` to a generic that wants `[T]` when `v` is a view of a `Vec`.
- Take a part of a `str` inside each branch of `if`, `match` or `??`, not of what comes out.
- `Vec.pop`, `Vec.swap_remove` and the like fail with `std.NotFound`. `x?` on an `Option` works only in a function that returns one.

## Tests and the browser

- A seeded test is `test "..."(seed: u64) { ... }`. `blood test --seeds 100` runs those alone.
- There are no threads in the browser. `std.simd` works in both.

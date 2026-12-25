# Notes on Blood 0.0.23

What the compiler expects, beyond `blood guide`.

- Set `PATH="$HOME/.blood/bin:$PATH"`. Run one `blood` command at a time in a checkout; a second one makes the first fail with "superseded".
- `blood map --sig 'math.Vec3.*'` lists signatures. Blood's source, with every package and its tests as examples, is worth reading: clone `github.com/anomalyco/blood`.
- There is no `use`: write full names. One package can span files.
- Give literals a type where nothing else does: `0u64`, `0.0f32`, `[0u32, 1]`. Convert with `.to_f32()`; there is no `as`.
- `let` inside functions is mutable, and there is no local `const`. Shadowing works.
- Closures are passed as arguments and never stored. Write a named `fn` instead of a local helper.
- `if x is .Some(g)` gives `g` as a copy, so what changes in it is lost. Put it back with `x = .Some(move g)`.
- `workspace.blood` names the compiler version, and each checkout uses its own. `blood toolchain install 0.0.23` adds one beside the others.
- Build caches live in `~/.cache/blood/v1/ws`, one folder for each checkout, and stay when a checkout goes. `.blood` inside a checkout is no longer read.
- A closure cannot read a structure whose field the call changes. Take the field out with `std.mem.take(mut x.list)`, work on it, and put it back.
- Strings interpolate with `$name` and `${expression}`. Raw strings are `r"..."`, and WGSL goes in those. No file can be embedded.
- Hand `v.view_of()` to a generic that wants `[T]` when `v` is a view of a `Vec`. Take a part of a `str` inside each branch of `if`, `match` or `??`, not of what comes out.
- After the compiler changed, run `blood check` before `blood test`: tests from a half-built cache end with thousands "refused".
- Slices have `.len`, and `Vec` has `.len()`. Reading `v[i]` of something that is not `Copy` gives a view. A changing slice must be a named place.
- Integers trap on overflow. Hashes need `@overflow(wrap)` on the function.
- `Vec.pop`, `Vec.swap_remove` and the like fail with `std.NotFound`. `x?` on an `Option` works only in a function that returns one.
- A field default is a constant: no tuples, no calls that need or fail. A structure over 64 bytes should not be `Copy`.
- `requires` may call only total functions. Use `assert` in the body for the rest. `ensures` cannot name the result.
- Trait calls on a type parameter are `Trait.method<T>(...)`. Values kept in a box need `T: std.Storable`.
- A seeded test is `test "..."(seed: u64) { ... }`. `blood test --seeds 100` runs those alone.
- In WebAssembly, a loop that converts `u32` to `f32` can crash LLVM (`CONVERT_LOW_U`). Convert through the bits: `from_bits(x | 0x4B000000) - 8388608.0` holds below 2^23.
- There are no threads in the browser. `std.simd` works in both.

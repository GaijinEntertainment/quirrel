---
title: Performance
group: Guides
order: 93
summary: The performance goals of Quirrel, and benchmarks against Lua, LuaJIT, Luau, QuickJS and Squirrel 3.
---
## Goals

No language is the fastest for all work. Each language below has its strong
points, and it pays for them with a cost.

- **Daslang** is the best choice when performance comes first: heavy
  computation, and much work with native code. It has AOT and JIT
  compilation, static type safety, and macros for DSLs, which make it the best
  choice for game logic and physics at runtime. Its costs: it is slower with
  dynamic data and dictionaries, it is harder to learn, and its runtime uses
  more memory. [Its site](https://daslang.io/#performance) has benchmarks like
  the ones below.
- **Lua** (Lua 5.5, LuaJIT, Luau) is very easy to learn for people who are not
  programmers. LuaJIT and Luau are very fast, and LuaJIT calls native code
  through a fast FFI. Luau also has type checking and good debug tools. Its
  costs: programmers who know C-like languages find it harder, and it has many
  well-known pitfalls. Arrays start at index 1, a `nil` value removes a slot, a
  name that is not declared is a global, and there are more. A programmer can
  learn them, but it stays hard to change from Lua to other languages and back.
- **JavaScript** is well known. Plain JavaScript has its pitfalls, and its
  tooling and frameworks are hard to learn. Before QuickJS, it was also heavy to
  embed.
- **Squirrel** was made as "Lua for C++ programmers": dynamic, with a type
  system that is closer to the machine and to native code, and with the aim to
  be as fast as Lua. Its cost: it is slower than Lua on most workloads below.
- **Quirrel** started from Squirrel. Its focus now is safety, expressiveness and
  performance in dynamic embedded systems that are light but very large, such
  as the daRg UIs of Dagor games. Its path is like that of Dart and Flutter, but
  Quirrel is much lighter, much more dynamic and easier to learn. It is safer
  than Lua and JavaScript. Its cost: today it is slower than Luau and the
  LuaJIT interpreter on most workloads below.

Quirrel has three performance goals.

- In general, its speed is comparable with Lua.
- On UI-like code (tables, function calls, class instances), it is as fast
  as Luau at its default `-O1` and the LuaJIT interpreter.
- It keeps more expressiveness and safety than both.

These goals give three rules for VM and compiler changes.

- Treat a measurable slowdown in table creation, table reads, script function
  calls or native function calls as a regression, even when the change makes
  numeric code faster.
- Judge gains on darg-ui-benchmark (`darg`) and dictionary (`dict`). For a
  working-tree change, run `python vmperf.py compare --bench darg,dict,method_calls,native_calls,closure_storm`.
  Add a control as shown in `bench/vmperf/README.md`, which also covers committed revisions.
  Gains limited to numeric or array workloads, such as n-bodies-arrays,
  cannot justify more VM code or code that is harder to read.
- Simple code has a value too. A change that adds code must give a measured
  gain on UI-like workloads. A change that removes code is good when it makes
  nothing measurably slower.

## Method

The suite compares eight runtime modes on Windows x64.
Each port uses the same algorithm and workload size.
Quirrel and QuickJS use class instances for n-bodies. The other ports use
tables. Quirrel and Squirrel use class instances for particles-kinematics.
The other ports use tables or object literals.

Each value gives the fastest valid timed batch from at least five processes.
A timed batch lasts at least 0.2 seconds. Interpreter startup, script
compilation and output are outside the timed interval. Each process times
five batches, or ten for the particles and n-bodies workloads. The raw samples and process results are committed
in `doc/content/_bench.json`.

Compare values from runs with the same batch sizes. The queen row reports
seconds for 250 boards. Earlier results reported seconds per board.
See `bench/README.md` for the changed batch sizes and commands to repeat the run.

The harness compares results across modes, with a relative tolerance of 0.1%
for Quirrel and Squirrel float results. The full fibonacci-loop exceeds the
numeric range, and float2string depends on the default float format. For these
two workloads the harness checks results within each mode. Each fibonacci-loop
port also checks Fib(31) before timing.

The three Luau modes use `-O0`, `-O1` (the default) and `-O2`.

LuaJIT is measured with the JIT off. Quirrel, Lua and QuickJS are built for
platforms where generating code at runtime is not allowed, such as consoles and
phones, so a comparison against a JIT would not be useful.

## Benchmarks

Shorter bars are better.

{{benchmarks}}

## What was built, and how

Everything is built for Windows 64-bit with clang-cl where the source allows it.
The Quirrel rows measure the release build of `csq`, the console interpreter of
the Dagor engine tree, which is the shipped runtime configuration: clang with
whole program optimization, and mimalloc. A build on the CRT heap, such as a plain cmake `sq.exe`, is up to twice
as slow on table-sweep workloads, so it would not measure shipped performance.
`csq` runs with closure hoisting on, as the game runtime does.

The third-party interpreters are committed next to their workloads. Each is a
release console exe that imports KERNEL32 only. Two of them need a change to get
their jump-table interpreter loop, because both gate it on `__GNUC__`, which
clang-cl does not define. Lua takes `-DLUA_USE_JUMPTABLE=1`. In QuickJS the line
`#if defined(EMSCRIPTEN) || defined(_MSC_VER)` becomes
`#if defined(EMSCRIPTEN) || (defined(_MSC_VER) && !defined(__clang__))`. Without
the QuickJS change the primes workload takes twice as long, which measures the
MSVC command line and not QuickJS.

LuaJIT uses a source change that makes `os.clock()` read the performance
counter. The CRT `clock()` ticks once per millisecond.

## Sources

Every workload, harness and prebuilt interpreter is in `bench/` next to `doc/`
in the [Dagor engine](https://github.com/GaijinEntertainment/DagorEngine) tree,
under `prog/1stPartyLibs/quirrel/quirrel`, one folder per language:
`bench/quirrel`, `bench/squirrel`, `bench/lua`, `bench/luajit`, `bench/luau`,
`bench/js`.

- `bench/benchmarks.py` - the cross-language suite above. It writes
  `doc/content/_bench.json`, which this page renders.
- `bench/vmperf/vmperf.py` - measures one change to the VM or the compiler.
  Code layout alone moves the VM speed by up to 17% on some CPUs, so it builds
  each version in four code layouts and compares the means.

`benchmarks.py` needs the Windows interpreters, so the
numbers are refreshed by hand and committed. The site itself builds anywhere. `bench/README.md` says how to run
them and how each committed binary was built.

# purview-lang

purview-lang is a language in development for reasoning about authenticated
key-value data. Suppose a client requests keys from `a` through `c`.
The first page proves the answers only through `ab`. Which old values
can the client delete? The [design](design/DESIGN.md) lets the client
replace that certified prefix and keep the remaining keys until the
next page arrives.

**S12 local tools.** Try the [four lessons](SKILL.md). The
[tool guide](docs/AGENT-TOOLS.md) covers checking, formatting and a
local MCP client that checks exactly the prefix above. See the
[fixed arithmetic comparison](docs/TOKEN-COMPARISON.md) for source
and repair token counts. Run `make check-agent` to repeat the
[source and page checks](docs/VALIDATION.md#s12-local-tools).

**S10 offline EVM bytecode.** The third target checks scalar entries,
SHA-256, Keccak-256, `collectItems` and `checkEnvelope` on Cancun.
[Try the price example](docs/EVM-TARGETS.md#try-a-scalar) to inspect
the image, bind it to source and run it with an explicit gas grant.
The other row and page selectors remain disabled on this target.

**S9 JS ES modules.** [Build and check a self-contained module](docs/JS-TARGETS.md)
for a scalar, row or page entry. Wasm is the first target. Both
targets use the same checked IR and answer bytes. The JS launcher
checks the exact file, input and allowances and compares a private
Node result with the IR before admitting delivery.

**S8 verified pages and completed commands.** [Check a finite witness](docs/VERIFICATION.md)
against a trusted mode and root. The range check returns the inclusive
prefix you can install. A change check can succeed without the starting
revision. [The command model](docs/COMMANDS.md) shows exactly when
rebasing keeps that agreement and gives an example where it fails.
Run `make check-s8` for the paths, negative cases and [bounded comparisons](docs/PAGE-TARGETS.md)
on the evaluator, IR and Wasm. Binding for the compared states is a
premise. The wire codec and storage layer remain abstract.

**S7 publication, roots and differences.** [The library](docs/ROOTS.md)
checks that forgetting a publication recovers the logical state,
under explicit codec and validity hypotheses. It proves which edits
survive a rebase and how to install complete pages. In the example
above, an omitted key through `ab` is deleted. A later key stays.
An omitted change leaves the old value in place. [Byte entries](docs/BYTE-TARGETS.md)
compute bounded SHA-256, Keccak-256 and the two modes' operations
in the evaluator, IR and checked Wasm. The caller still has to establish
which range the page proves.

**S6 checked Wasm.** [Build and run a scalar entry](docs/TARGETS.md)
from freshly checked source. The compiler binds a first-order program
and its input and answer layouts to the entry. It checks bounds for
steps, frames, stack slots and live bytes in both the IR and Wasm.
The launcher validates the whole Wasm file, reserves one page and a
fixed stack, and calls the export. Overflow in checked addition returns
`none`. A stale file or malformed input is refused before entry.

**S5 cells and histories.** [The proofs](docs/CELLS.md) identify
batches that act alike on every starting map and move the action from
history classes to patches. This works for general inhabited sets
and for the [two logical modes](docs/CELLS.md#histories-for-each-mode).
A client that watches presence at one key
needs two states and three edits. The finite quotient requires actual
representatives and checks what each observation can distinguish.
The library also checks a free cell monad and its productive dual.

**S4 views and patches.** [The library](docs/VIEWS.md) checks how an
ordered view determines its lookups and how a batch changes any starting
map. It includes separate MerkleDB and Ethereum key, value and payload
types. In [the example](test/s4/abc.lang), deleting prefix `a` and then
putting `ab` keeps `ab` and `b`. Reversing the operations keeps only `b`.

**S3 checked program database.** `build/langc` stores resolved
definitions, inferred types and checking evidence in one portable
database. An edit either publishes one checked generation or leaves
the previous generation visible. Use `query` to inspect types, callers,
proof obligations and dependencies. The `s8-v6` kernel refuses older
stores with `DB_VERSION`. Keep the original store and recheck source
into a fresh path.

The TinyCC-built compiler includes the S2 Purview
cubical kernel (`src/kernel/`), supporting dimension-preserving
directed twisted cubes, separate Dedekind equality paths, `hcomp`,
`transp`, `Glue`, checked univalence at `Type 0` and `Type 1`, fixed
higher inductive types (`Coeq`, `Trunc`, `SetTrunc`) and a bounded
scalar evaluator with R1 refusals.
The S1 Wasm kit remains available separately via `make kit`
as a comparison baseline. Authenticated publication and physical
traversal remain future work. S11 tests a [proof of checked addition](docs/EXECUTION-ARGUMENT.md)
with a private operand. It has no production entry or established
post-quantum security level.

The goal is to reject every program that could cause a run-time error.
The [plan](docs/PLAN.md) calls for a Wasm executable first, then a
JS ES module and EVM bytecode.
Executions must support post-quantum zero-knowledge proofs without
lattice assumptions.

## When to use purview-lang

| Task | Use | Example |
|---|---|---|
| Repair a source file | `build/langc check --json FILE` | Check `examples/skill/squares.lang`. Look for seven typed declarations and one discharged law. |
| Review canonical source | `build/langc fmt FILE` | Print to stdout and review before saving. Input comments are discarded. Use `fmt --check FILE` for a silent check. |
| Inspect in-memory definitions or a supplied finite page | `build/langc mcp` | Use [stdio](docs/AGENT-TOOLS.md#local-mcp-session) for a check, type and direct links, or exact certified coverage. Raw proofs are refused. |
| Check cubical proofs, directed maps, HITs or total scalar entries | This checkout (`build/langc`) | Check `test/kernel/action.lang` or run `eval` on `test/kernel/entries.lang`. |
| Edit checked definitions together | `build/langc --db PATH` | Update a price and replay every proof and index conversion that depends on it. |
| Check view and patch laws | `make check-views` | Check both directions of commutation, prefix deletion and the equivalence of a normalized batch and the direct interpreter. |
| Check cells, bounded observations or history equality | `make check-cells` | Compare keep and delete on a blank map, then after a preceding put. |
| Compare scalar entries across the evaluator, IR and Wasm | `make check-target` | Check all inputs of `invert` and `presenceEntry` and all byte pairs for `byteEq` and `byteLe`. |
| Compare JS with the evaluator, IR and Wasm | `make check-js` | Check the same 59 entries, host limits, byte encodings and failures. |
| Compare EVM with those targets | `make check-evm` | Check Cancun stack, memory, gas and creation bounds. Compare complete replies with the local geth engine. |
| Replay the addition experiment | `make check-execution` | Check [two public vectors](docs/EXECUTION.md#replay-the-public-vectors), one returning 42 and one overflowing. |
| Compare against the S1 Wasm sample kit | `make kit` | Run the unchanged S1 differential suite under `build/kit/`. |
| Check the independent finite models | [S1 probes](probe/CAPABILITY.md) | Compare directed graphs, Dedekind forms, histories and update replays. |
| Compute roots, rebase or replace a complete range | `make check-s7` | Replace a prefix through `ab` and keep `b`. |
| Authenticate a page | [Finite verification](docs/VERIFICATION.md) | Establish which keys a proof covers before installing them. |
| Rebase a verified proposal | [Completed commands](docs/COMMANDS.md) | Check stability on covered keys the proposal left unchanged. |
| Automate files, processes or HTTP | errand-lang | Run a check and summarize its diagnostics. |

## Try purview-lang

Run these commands from the repository root. See [PIN](PIN) for the
tested versions and [AGENTS.md](AGENTS.md) for the full command list.

```text
make build
make build/history.lang
build/langc check build/history.lang
build/langc eval build/history.lang presenceEntry 1 0 1
make check-views
build/langc eval build/views.lang byteEq 0 255
build/langc check test/kernel/action.lang
build/langc certify test/kernel/entries.lang plus
build/langc eval test/kernel/entries.lang plus 19 23
build/langc eval test/kernel/entries.lang plus 18446744073709551615 1
build/langc evidence test/kernel/support.lang tagged
build/langc abi build/history.lang presenceEntry
build/langc build build/history.lang presenceEntry -o build/presence.wasm
build/langc run-wasm build/history.lang presenceEntry build/presence.wasm 0x010001
build/langc js build/history.lang presenceEntry -o build/presence.mjs
build/langc check-js build/history.lang presenceEntry build/presence.mjs
build/langc run-js build/history.lang presenceEntry build/presence.mjs 0x010001
make build/roots.lang build/s7/radix.lang
build/langc check build/roots.lang
build/langc check build/s7/radix.lang
build/langc abi lib/d4/entries.lang rootRows
make check
```

`plus 19 23` prints `ok some 42`, and `plus 18446744073709551615 1`
prints `ok none` without trapping. `byteEq 0 255` prints `ok 0`.
`presenceEntry 1 0 1` deletes a present value and prints `ok 0`.
The Wasm and JS examples return `0x0000`, a successful false flag. Choose a
fresh output file each time. `-o` never overwrites a file.

Building `langc` also builds and digest-checks both fixed Wasm modules
(`build/bytes.wasm` and `build/pages.wasm`) for the byte and page
operations. Use the pinned Clang and `wasm-ld` in [PIN](PIN).
For `make check-target`, `make check-s7`, `make check-s8`, `make check-js`, `make check-evm`, `make check`
and the sanitizer gate, provide `wasm-validate` from WABT and the
Wasmtime C API. Set `WASMTIME_PREFIX` if its `include` and `lib`
directories are outside `/opt/homebrew`. The checked Wasm launcher
uses the built-in interpreter. `run-js` and the JS checks require
Node `v23.10.0` on a trusted search path. See the
[host contract](docs/JS-TARGETS.md#host-boundary-and-admission).
The EVM comparisons and sanitizer gate also use the pinned local
`/opt/homebrew/bin/evm`. The compiler and checked `run-evm` command
use the built-in machine. They need no network or external engine.
`make check` runs Clang warning checks,
the S2 kernel suite (210 CLI cases), the S3, S7 and S8 database CLI
tests, the S4 library tests (58 CLI cases), the S5 tests, six database
bundles, the three Wasm suites (`check-target`, `check-s7` and
`check-s8`), `check-js`, `check-evm`, the isolated S1 kit, `check-execution`,
the dash check and `check-agent`. Allow time for the database to check the edited
sources again in independent stores. The eight extra program checks,
the S11 pinned engine comparison and the extended byte replay have
[separate commands](docs/VALIDATION.md#s11-trial-gates).

### Try a checked update

Start with fresh paths in `build/`. The third command should fail.

```text
build/langc --db build/demo.db --tx base add test/db/start.lang --test priceTest --contract priceLimit --proof law
build/langc --db build/demo.db query callers price
build/langc --db build/demo.db update test/db/changed.lang
build/langc --db build/demo.db query evidence law
build/langc --db build/demo.db --tx equal update test/db/equivalent.lang
build/langc --db build/demo.db rename price charge
build/langc --db build/demo.db query references ordinary
build/langc --db build/demo.db export build/demo-copy.db
build/langc --db build/demo-copy.db verify
```

Changing `19` to `20` breaks `law`. The evidence query still sees
generation 1. Replacing `19` by `natAdd 10 9 fits` succeeds with one
ordinary check and four rebindings. The rename keeps the definition
hashes and changes the displayed reference to `charge`. Use `export`
to move the database, then verify the copy at its destination.

## Files

- [AGENTS.md](AGENTS.md) separates current commands from planned ones.
- [Views and patches](docs/VIEWS.md) explains the checked laws, byte assumptions and mode boundaries.
- [Cells and histories](docs/CELLS.md) explains the free trees, productive duals and finite observers.
- [Publication, roots and differences](docs/ROOTS.md) covers the mathematical operations, data formats, hypotheses and limits.
- [Byte entries](docs/BYTE-TARGETS.md) gives the checked target format, resource charges and host contract.
- [Transactions](docs/TRANSACTIONS.md) explains the record format, replay argument and portability limits.
- [The plan](docs/PLAN.md) lists requirements, slices and S1 decisions.
- [The design](design/DESIGN.md) defines the core types and operations.
- [SPEC.md](SPEC.md) maps requirements to decisions, checks and slices.
- [Interval and kernel rules](docs/INTERVALS.md) give the directed graph proof, computation rules and S2 acceptance evidence.
- [The probe report](probe/CAPABILITY.md) gives S1 host and model measurements.
  [Source comparisons](probe/SOURCES.md) identify reusable parts and gaps.
- [Type formers](formers/FORMERS.md) and [TinyCC realization](formers/tcc-wasm.md)
  describe the S2 kernel and S1 kit baseline.
- [Status](docs/STATUS.md) and [validation](docs/VALIDATION.md) describe
  what runs and what remains open.

## License

[MIT](LICENSE-MIT) OR [Apache-2.0](LICENSE-APACHE).

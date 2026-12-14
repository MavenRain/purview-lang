# purview-lang

purview-lang is a language in development for reasoning about authenticated
key-value data. Suppose a client requests keys from `a` through `c`.
The first page proves the answers only through `ab`. Which old values
can the client delete? The [design](design/DESIGN.md) lets the client
replace that certified prefix and keep the remaining keys until the
next page arrives.

**S3 checked program database.** `build/langc` now stores resolved
definitions, inferred types and checking evidence in one portable
database. An edit either publishes one checked generation or leaves
the previous generation visible. Use `query` to inspect types, callers,
proof obligations and dependencies.

The TinyCC-built compiler includes the S2 Purview
cubical kernel (`src/kernel/`), supporting dimension-preserving
directed twisted cubes, separate Dedekind equality paths, `hcomp`,
`transp`, `Glue`, checked univalence at `Type 0` and `Type 1`, fixed
higher inductive types (`Coeq`, `Trunc`, `SetTrunc`) and a bounded
scalar evaluator with R1 refusals.
Target code emission (`build`, `js`, `evm`) is refused until S6, S9
and S10. The S1 Wasm kit remains available separately via `make kit`
as a comparison baseline. Authenticated views and execution proofs
remain future work.

The goal is to reject every program that could cause a run-time error.
The [plan](docs/PLAN.md) calls for a Wasm executable first, then a
JS ES module and EVM bytecode.
Executions must support post-quantum zero-knowledge proofs without
lattice assumptions.

## When to use purview-lang

| Task | Use | Example |
|---|---|---|
| Check cubical proofs, directed maps, HITs or total scalar entries | This checkout (`build/langc`) | Check `test/kernel/action.lang` or run `eval` on `test/kernel/entries.lang`. |
| Edit checked definitions together | `build/langc --db PATH` | Update a price and replay every proof and index conversion that depends on it. |
| Compare against the S1 Wasm sample kit | `make kit` | Run the unchanged S1 differential suite under `build/kit/`. |
| Check the independent finite models | [S1 probes](probe/CAPABILITY.md) | Compare directed graphs, Dedekind forms, histories and update replays. |
| Reason about full authenticated views | The design today, purview-lang once S4 to S8 ship | Check whether a verified page still holds after rebase. |
| Automate files, processes or HTTP | errand-lang | Run a check and summarize its diagnostics. |

## Try purview-lang

Run these commands from the repository root. See [PIN](PIN) for the
tested versions and [AGENTS.md](AGENTS.md) for the full command list.

```text
make build
build/langc check test/kernel/action.lang
build/langc certify test/kernel/entries.lang plus
build/langc eval test/kernel/entries.lang plus 19 23
build/langc eval test/kernel/entries.lang plus 18446744073709551615 1
build/langc evidence test/kernel/support.lang tagged
make check
```

`plus 19 23` prints `ok some 42`, and `plus 18446744073709551615 1`
prints `ok none` without trapping. `make check` runs Clang warning
checks, the S2 kernel suite (`maps`, `machine`, `evidence` and 199 CLI
cases), the S3 database tests and the isolated S1 comparison kit
(`make kit`).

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

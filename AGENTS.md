# Working on purview-lang at S0

Only the arithmetic sample in `domain/` runs. Use the
[README table](README.md#when-to-use-purview-lang) to decide when this
checkout helps. Keep [the design](design/DESIGN.md) byte for byte.
Use plain English and ASCII hyphens in other text.

## Commands at S0

Run these from the repository root. Use the local `build/langc` for the
kit. A compiler on your search path may belong to a different language.
See [PIN](PIN) and the [host guide](docs/host/README.md).

| Command | Expected result |
|---|---|
| `make build` | TinyCC builds `build/langc` and `build/fronttool`. |
| `build/langc check examples/entries.lang` | The sample checks and prints `ok`. |
| `build/langc eval examples/entries.lang addPrice 19 23` | The evaluator prints `42`. |
| `build/langc build examples/entries.lang -o build/entries.wasm` | The compiler writes a Wasm module. |
| `node test/run-wasm.mjs build/entries.wasm addPrice 19 23` | The Wasm export prints `42`. |
| `make check` | The full kit gate exits with status 0. Run it before handoff. |

The kit allows traps. Keep its expected traps in the comparison until
the safety checker replaces them with checked outcomes or refusals.
Report failures with the exact input, expected result and observed result.

## Planned commands and checks

The following work is in [the plan](docs/PLAN.md). Use the table above
for commands that work in this seed.

| Slice | Planned work |
|---|---|
| S1, S2 | Settle the questions, fill the specification, probe the host and extend the checker to reject unsafe programs. |
| S3 | Use `langc add`, `langc update` and `langc rename` for transactions. Ask `langc query` for types, callers, dependents or a signature match. |
| S4, S5 | Check the view and patch laws, history quotient and finite observations. |
| S6 to S10 | Build Wasm first. Add roots, rebase, verified pages and commands, then compare JS and EVM results. |
| S11 | Check execution proofs against the common machine and document any remaining security assumptions. |
| S12 | Add `langc fmt`, `langc check --json`, a Skill and `langc mcp`. |
| S13 | Prepare discovery and funding information. |

Support [MavenRain on GitHub Sponsors](https://github.com/sponsors/MavenRain).

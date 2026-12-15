# Working on purview-lang at S5

`build/langc` combines the S2 kernel and scalar evaluator with the
S3 checked program database. [S4](docs/VIEWS.md) lives in `lib/*.lang`.
[S5](docs/CELLS.md) adds `lib/cells`, `lib/finite` and `lib/d3`.
TinyCC builds the compiler from `src/kernel/`,
`src/db/` and `kernel/prelude.lang`. The S1 sample kit
remains isolated under `build/kit/build/langc` (`make kit`). Use the
[README table](README.md#when-to-use-purview-lang) to decide when this
checkout helps. Keep [the design](design/DESIGN.md) byte for byte.
Use plain English and ASCII hyphens in other text.

## Current commands

Run these from the repository root. Use the local `build/langc`. A
compiler on your search path may belong to a different language. See
[PIN](PIN), [the kernel notes](docs/INTERVALS.md) and [validation](docs/VALIDATION.md).

| Command | Expected result |
|---|---|
| `make build` | Check the pinned SQLite sources with `gzip` and `shasum`, embed the prelude and build `build/langc`. |
| `build/langc check test/kernel/action.lang` | The checker verifies D3 `actionComputes` and `d3Computes` and prints `ok`. |
| `build/langc evidence test/kernel/support.lang tagged` | Prints the in-memory S3 conversion dependency summary for `tagged`. |
| `build/langc certify test/kernel/entries.lang plus` | Prints the `scalar-v1` step, frame and byte certificate for `plus`. |
| `build/langc eval test/kernel/entries.lang plus 19 23` | Validates inputs and prints `ok some 42` (`18446744073709551615 1` prints `ok none`). |
| `build/langc eval-hex test/kernel/entries.lang plus 0x00000000000000130000000000000017` | Validates canonical hex bytes and prints `0x0001000000000000002a`. |
| `make check-kernel` | Runs `maps`, `machine`, `evidence` and all 210 CLI cases (69 accepted, 141 refused). |
| `make check-db` | Runs wire vectors, replay, store, transactions, integrity, rename, isolation, the S2 corpus and database CLI cases. |
| `make build/views.lang` | Joins the library in dependency order. Check it with `build/langc check build/views.lang`. |
| `make check-views` | Checks the S4 laws and examples, including 23 accepted cases and 35 exact refusals. |
| `make check-views-db` | Compares proof reuse with an independent submission after two refused edits. |
| `make build/cells.lang build/history.lang build/indexed.lang` | Joins the three S5 bundles in dependency order. Check each file separately. |
| `build/langc evidence build/history.lang actionComputes` | Shows conversion evidence for the moving action on the full history quotient. |
| `build/langc evidence build/indexed.lang actionComputes_h` | Checks the mode-indexed moving action and shows its evidence. |
| `build/langc eval build/history.lang presenceEntry 1 0 1` | Applies a deletion to a present cell and prints `ok 0`. |
| `make check-cells` | Checks signatures, free trees, productive duals, finite observations and D3 (51 accepts, 133 exact refusals). |
| `make check-cells-db` | Checks the S5 database CLI (10 accepts, 2 exact refusals) and compares replay with fresh checks for all three bundles. |
| `make check-sanitize SAN_DIR=PATH` | Runs the kernel, library and database suites under Clang ASan and UBSan, including SQLite. Choose a fresh temporary directory outside the repo. |
| `make kit` | Runs the unchanged S1 kit gate under `build/kit/` (813 differential cases). |
| `make check` | Runs `check-clang`, `check-kernel`, `check-db`, `check-views`, `check-views-db`, `check-cells`, `check-cells-db`, `kit` and `check-dashes`. Run before handoff. |

`build/langc` enforces R1 refusals and refuses target emission
(`build`, `js`, `evm`, `ir`, `abi` exit 1 with `REFUSE_TARGET`) until
S6, S9 and S10. The isolated S1 kit (`make kit`) still permits traps
and compares matching traps as a baseline only. Report failures with
the exact input, expected result and observed result.

## Program database

The `s5-v4` rules profile adds `Free`, `leaf`, `fork` and `freeInd`
after S4's `caseInd`. Older databases fail with `DB_VERSION`. Keep
an old database intact and recheck its sources into a new path.
Use a fresh database per library bundle. They share definitions and
the 512 slots include the prelude. Program transactions implement
R7 and R8. They do not model authenticated view transitions.

Use `build/langc [--db PATH] [--tx ID] COMMAND`. The default file is
`purview.db`. A writer accepts a unique transaction ID of 1 to 64 ASCII
letters, digits, underscores, periods or hyphens. Choose one before
submitting if a process could lose its reply. With no ID the compiler
generates one. Reads and exports take no `--tx`.

| Command | Effect |
|---|---|
| `add FILE` | Create or extend a store with fresh checked definitions. |
| `update FILE` | Replace existing definitions in dependency order. Include the whole affected closure when a result type changes. |
| `rename OLD NEW` | Change an active program name. References follow its slot. |
| `query details NAME` | Return definition and type hashes, obligation flags and checked status. |
| `query type NAME` | Show the resolved result type. Displayed locals use fresh numbers. |
| `query evidence NAME` | Show the stored body, type, source location, premise counts, rules and face masks. |
| `query references NAME` | List direct references. `support` includes premises and `unfolds` lists the dynamic subset. |
| `query callers NAME` | List direct callers. `dependents` follows all dependency edges transitively. |
| `query signature 'Nat -> Flag'` | Match a canonical type in this snapshot, including prelude definitions. |
| `query transaction ID` | Resolve a committed ID to its generation and root before retrying. |
| `verify` | Check the store, history links, active proofs and obligations. |
| `export NEW_PATH` | Verify and write one settled, portable file. The destination must be new. |

In a name query, an unambiguous active 64-digit lowercase hash also
works. For `add` and `update` append any number of `--test NAME`,
`--contract NAME` or `--proof NAME` pairs for submitted definitions.
Bits 1 and 2 require a closed `Flag` evaluating to `flagYes`. Bit 4
requires a path or arithmetic proof. Flags persist across edits.
Proof checking applies to every declaration, including unflagged ones.
Use `export` to move a live store. Keep the WAL and shared memory with
the working file. See [transactions](docs/TRANSACTIONS.md) for trust,
resource and concurrency limits.

## Evidence

Read [the specification](SPEC.md), [S1 decisions](docs/PLAN.md#12-s1-decisions),
[the interval rules](docs/INTERVALS.md), [validation](docs/VALIDATION.md)
and [the S1 probes](probe/CAPABILITY.md) before changing the kernel.
Keep probe and sanitizer outputs in fresh temporary directories outside
this tree. Inspect the guard verdict as well as the command exit.
Follow [the slice rules](docs/PLAN.md#10-rules-for-each-slice).

## Planned commands and checks

The following work belongs to later slices in [the plan](docs/PLAN.md).

| Slice | Planned work |
|---|---|
| S6 to S10 | Common IR, checked Wasm launcher and export, roots, rebase, finite-map verifier, completed commands, then JS ES module and EVM bytecode comparisons. |
| S11 | Post-quantum STARK/FRI execution proofs against the common machine and separate soundness and privacy arguments. |
| S12 | `langc fmt`, `langc check --json`, a Skill, `langc mcp` and token comparisons. |
| S13 | Discovery, funding metadata and synthetic USD 0.01 page-check fixtures. |

Support [MavenRain on GitHub Sponsors](https://github.com/sponsors/MavenRain).

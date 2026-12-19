# Working on purview-lang at S12

Start with the [Skill](SKILL.md) and the [local tool guide](docs/AGENT-TOOLS.md).
Use this language for checked definitions, laws and bounded entries.
Use errand-lang for file and process automation. Start a behavior change
with a failing law or refusal. Record the input, expected result and
observed failure. Implement it and rerun the same checks.
See [S12 validation](docs/VALIDATION.md#s12-local-tools) for the
separate suites, comparison method and limits.

The [execution experiment](docs/EXECUTION.md) uses test entry points
only. Keep the prover separate from the standalone reader. Run
`make check-execution` and the pinned `make check-execution-engine`
when changing the relation or its framing.

`build/langc` combines the S2 kernel and scalar evaluator with the
S3 checked program database. [S4](docs/VIEWS.md) lives in `lib/*.lang`.
[S5](docs/CELLS.md) adds `lib/cells`, `lib/finite` and `lib/d3`.
[S6](docs/TARGETS.md) adds the first-order IR, Wasm and the checked
launcher in `src/target/`. [S7](docs/ROOTS.md) adds `lib/d4`, `lib/d5`
and [byte operations](docs/BYTE-TARGETS.md). S8 adds [verification](docs/VERIFICATION.md)
in `lib/d6`, [commands and correspondence](docs/COMMANDS.md) in
`lib/d7` and `lib/d8`, and [page entries](docs/PAGE-TARGETS.md).
S9 adds [checked JS ES modules](docs/JS-TARGETS.md) for the same
entries. S10 adds [offline EVM bytecode](docs/EVM-TARGETS.md) for
scalars, both hashes, the collector and the envelope. Keep Wasm
first, JS second and EVM third.
TinyCC builds the compiler
with `src/kernel/`, `src/bytes/`, `src/db/`, `src/agent/` and `kernel/prelude.lang`.
Both byte modules need the pinned Wasm tools in [PIN](PIN). The S1 sample kit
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
| `build/langc check --json FILE` | One purview-check-v1 record on stdout. Read parsed, typed, laws_discharged and the first diagnostic even on refusal. |
| `build/langc fmt FILE` | Checked canonical source on stdout. Input comments are dropped. Review a separate file before replacing the original. |
| `build/langc fmt --check FILE` | Silent success or FMT_DIFF for checked but noncanonical source. |
| `build/langc mcp` | Bounded stdio session for check, inspect and page. Supply a trusted mode, root, request, receiver and finite S8 witness. No raw proofs. |
| `make check-agent` | Check JSON, formatting, all four lessons and the local MCP client. Run the [offline token comparison](docs/TOKEN-COMPARISON.md) separately. |
| `make build` | Check the pinned SQLite sources with `gzip` and `shasum`, build and digest-check `build/bytes.wasm` and `build/pages.wasm` with pinned Clang and `wasm-ld`, embed the prelude and byte libraries, and build `build/langc`. |
| `build/langc check test/kernel/action.lang` | The checker verifies D3 `actionComputes` and `d3Computes` and prints `ok`. |
| `build/langc evidence test/kernel/support.lang tagged` | Prints the in-memory S3 conversion dependency summary for `tagged`. |
| `build/langc certify test/kernel/entries.lang plus` | Prints the `scalar-v1` step, frame and byte certificate for `plus`. |
| `build/langc eval test/kernel/entries.lang plus 19 23` | Validates inputs and prints `ok some 42` (`18446744073709551615 1` prints `ok none`). |
| `build/langc eval-hex test/kernel/entries.lang plus 0x00000000000000130000000000000017` | Validates canonical hex bytes and prints `0x0001000000000000002a`. |
| `make check-kernel` | Runs `maps`, `machine`, `evidence` and all 210 CLI cases (74 accepted, 136 refused). |
| `make check-db` | Runs wire vectors, replay, store, transactions, integrity, rename, isolation, the S2 corpus and database CLI cases. |
| `make build/views.lang` | Joins the library in dependency order. Check it with `build/langc check build/views.lang`. |
| `make check-views` | Checks the S4 laws and examples, including 23 accepted cases and 35 exact refusals. |
| `make check-views-db` | Compares proof reuse with an independent submission after two refused edits. |
| `make build/cells.lang build/history.lang build/indexed.lang` | Joins the three S5 bundles in dependency order. Check each file separately. |
| `build/langc evidence build/history.lang actionComputes` | Shows conversion evidence for the moving action on the full history quotient. |
| `build/langc evidence build/indexed.lang actionComputes_h` | Checks the mode-indexed moving action and shows its evidence. |
| `build/langc eval build/history.lang presenceEntry 1 0 1` | Applies a deletion to a present cell and prints `ok 0`. |
| `make check-cells` | Checks signatures, free trees, productive duals, finite observations and D3 (56 accepts, 128 exact refusals). |
| `make check-cells-db` | Checks the S5 database CLI (10 accepts, 2 exact refusals) and compares replay with fresh checks for all three bundles. |
| `build/langc ir FILE ENTRY [-o NEW]` | Describe the checked program or write its canonical IR. |
| `build/langc abi FILE ENTRY` | Describe the input, result, Wasm entry and target budget. |
| `build/langc build FILE ENTRY [-o NEW]` | Print module hex or create a binary file at a fresh path. |
| `build/langc check-wasm FILE ENTRY MODULE` | Validate and bind the whole module to the selected entry. |
| `build/langc run-ir FILE ENTRY IR 0xHEX` or `build/langc run-wasm FILE ENTRY MODULE 0xHEX` | Check reservations and print the encoded answer. Optionally append `--limits STEPS FRAMES STACK BYTES`. |
| `make check-target` | Run body, resource, CLI, WABT and Wasmtime comparisons. |
| `make build/roots.lang build/s7/radix.lang` | Assemble the D4 and D5 laws and the separate trie, encoding and digest checks. Check the files separately. |
| `build/langc abi lib/d4/entries.lang rootRows` | Show the bounded byte ABI and Wasm budget for rows. |
| `make check-hash-reference` | Run the SHA-256 and Keccak-256 reference comparison without linking the production code. |
| `make check-s7` | Check laws, refusals, independent models, byte IR, Wasm and exact reservation boundaries. |
| `make check-s7-db-cli check-roots-db` | Exercise byte records and the database CLI, then compare edits in two fresh stores with fresh submissions. |
| `make build/s8/verified.lang build/s8/changes.lang build/s8/boundaries.lang build/s8/collection.lang` | Assemble the four D6 bundles. Check each separately with `build/langc check`. |
| `make check-s8-programs` | Run the separate [database checks](docs/VALIDATION.md#program-database-checks-for-s8) on eight S8 bundles, including refused edits and comparison with a fresh load. |
| `make build/s8/stability.lang build/s8/commands.lang build/s8/children.lang build/s8/correspondence.lang` | Assemble the D7 and D8 bundles. Keep each under the same limit of 512 slots including the prelude. |
| `build/langc abi lib/d6/entries.lang checkChanges` | Show the checked page entry and its separate Wasm reservation. |
| `make check-s8 check-s8-db-cli` | Check D6 to D8, finite models, refusals, all page targets and database CLI updates. |
| `build/langc js FILE ENTRY [-o NEW]` | Describe a checked JS entry or create a self-contained `.mjs` file. |
| `build/langc check-js FILE ENTRY MODULE` | Bind every byte to a fresh lowering of the selected entry. |
| `build/langc run-js FILE ENTRY MODULE 0xHEX` | Check and deliver the framed JS answer. The same optional `--limits` syntax applies. |
| `make check-js` | Run the JS boundary, file and target comparisons on Node `v23.10.0`. |
| `build/langc evm FILE ENTRY [-o NEW]` | Inspect a Cancun certificate or write a new offline creation image. |
| `build/langc check-evm FILE ENTRY IMAGE` | Rebuild and verify the entire image and the embedded IR. |
| `build/langc run-evm FILE ENTRY IMAGE 0xHEX --gas G` | Check the grant and deliver the complete framed result. Optional `--limits` follows the gas. |
| `make check-evm` | Run the bounds, CLI and cross-engine checks using the local pinned geth binary. |
| `make check-execution` | Check the fixed addition relation, replay the public vectors, test the ideal model and compare the C and Cancun readers. |
| `make check-execution-engine` | Check creation and six calls with the pinned local engine. Run separately. |
| `make check-execution-bytes` | Run the separate extended replay with one bit changed at each proof byte in turn. |
| `make check-sanitize SAN_DIR=PATH` | Run the kernel, library, database and target suites under Clang ASan and UBSan, including SQLite. Choose a fresh temporary directory outside the repo. |
| `make kit` | Runs the unchanged S1 kit gate under `build/kit/` (813 differential cases). |
| `make check` | Runs `check-clang`, `check-kernel`, `check-db`, `check-s7-db-cli`, `check-s8-db-cli`, `check-views`, `check-views-db`, `check-cells`, `check-cells-db`, `check-target`, `check-s7`, `check-s8`, `check-js`, `check-evm`, `check-roots-db`, `kit`, `check-execution`, `check-dashes` and `check-agent`. Run before handoff. |

Use [the S6 caller contract](docs/TARGETS.md#certificate-and-caller-obligations),
[S7 byte contract](docs/BYTE-TARGETS.md) and [S8 page contract](docs/PAGE-TARGETS.md)
for target changes.
Use the [JS host contract](docs/JS-TARGETS.md#host-boundary-and-admission)
for S9 and the [offline Cancun contract](docs/EVM-TARGETS.md) for S10.
Keep uncertified EVM selectors at `REFUSE_TARGET`. Use the local engine
from [PIN](PIN) for comparisons. No deployment is needed.
Tests need WABT and the Wasmtime C API. Set
`WASMTIME_PREFIX`, or `WASMTIME_CFLAGS` and `WASMTIME_LIBS` for a
nonstandard installation. The isolated S1 kit (`make kit`) still permits traps
and compares matching traps as a baseline only. Report failures with
the exact input, expected result and observed result.

## Program database

The active `s8-v6` rules add `pageRun` after S7's `byteRun`.
Older databases fail with `DB_VERSION`. Keep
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
| S11 open | Quantum soundness and privacy of the concrete execution protocol. |
| S13 | Discovery, funding metadata and synthetic USD 0.01 page-check fixtures. |

Support [MavenRain on GitHub Sponsors](https://github.com/sponsors/MavenRain).

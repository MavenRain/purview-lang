# purview-lang status

Wasm is the first target. S9 adds [JS ES modules](JS-TARGETS.md) for
the same checked entries. S10 adds [EVM bytecode](EVM-TARGETS.md)
for stateless entries on Cancun.
S8 checks [finite verification](VERIFICATION.md), [completed commands
and correspondence](COMMANDS.md) and [page entries](PAGE-TARGETS.md).
S7 checks [publication, roots and differences](ROOTS.md) and runs
[bounded byte entries](BYTE-TARGETS.md). It builds on the S2 kernel,
[S3 program database](TRANSACTIONS.md), [S4 views and patches](VIEWS.md),
[S5 cells, histories and finite observations](CELLS.md) and
[S6 scalar IR and checked Wasm](TARGETS.md). The checked prelude
(`kernel/prelude.lang`) has 11 definitions. Load the library explicitly.
For example, run `make build build/history.lang` followed by
`build/langc check build/history.lang`. Use separate fresh databases
for `views`, `cells`, `history`, `indexed`, `roots` and `trie`.
The last two load `build/roots.lang` and `build/s7/radix.lang`.
The S1 sample kit remains available unchanged under `build/kit/build/langc`
(`make kit`) as a separate comparison baseline. Start with the
[current commands](../README.md#try-purview-lang).

## What works

- **S12 local tools.** [Check and format](AGENT-TOOLS.md) source,
  inspect a definition and its direct links, or check a supplied
  range or change page on stdio. The [Skill](../SKILL.md) has four
  lessons in `make check-agent`. The [comparison](TOKEN-COMPARISON.md)
  uses one fixed input and repairs an incorrect expected answer.
  The page fixture assumes binding and correct reconstruction. It
  refuses raw proofs and makes no production admission decision.
  See [the S12 checks](VALIDATION.md#s12-local-tools) for the separate
  source, client and program counts.
- **S11 offline experiment.** [Checked addition](EXECUTION.md) has a
  reference prover and a bounded reader for two public test vectors.
  The comparison uses the same checked entry on Wasm, JS and EVM.
  A separate Cancun test reads a proof. The compiler admits no proof
  command. No result establishes who ran a program or authenticates a
  page. See the [trial and limits](VALIDATION.md#s11-trial-gates).

- **S10 offline EVM.** `evm` describes or writes one creation image.
  `check-evm` binds it to the checked entry. `run-evm` requires
  `--gas G` and meters private execution before delivering an answer.
  The 31 scalar entries, two digests and two page operations match
  on 144358 ordinary answers, including 511 absent results, and
  113 refused inputs. The independent integer and digest sweeps
  are separate. See [the scope and checks](EVM-TARGETS.md).

- **S9 JS ES modules.** `js` writes a self-contained module.
  `check-js` checks it against fresh source. `run-js` checks the
  budget and input, compares a private Node result with the IR and
  delivers the exact bytes. `make check-js` exercises 59 modules and
  193,465 answers. The [JS contract](JS-TARGETS.md) distinguishes
  the raw export, preflight and the admitted copy. The kernel,
  `s8-v6` rules, program store and common IR formats are unchanged.

- **Verified pages.** Check a point, a complete range or a change
  against a caller's mode and commitment. Keep an absent endpoint,
  a returned inclusive bound and a continuation separate. For changes,
  keep the frozen witness and local base through finish. Authenticate
  a fork with the target exterior, including storage, and install only
  the certified prefix. Structure alone cannot certify agreement.
- **Completed calls.** Track revision and proposal identity, pinned
  contents, registration and rights. Check return, bind, error
  successors, ordinary and rebasing decisions, cleanup, stale update
  and page stability. Model partial reads, worker state, visibility
  and successful reopen separately. D8 relates a finite delayed log
  to normalized updates and pairs published rows with the public root
  in one path. Its completed transitions match results and successors.
- **Page entries.** `make check-s8` checks eight separate law bundles,
  eleven `pageRun` selectors, explicit witnesses, collector and envelope
  limits, traces and independent target comparisons. The finite tests
  use at most 16 rows per map and 64 commands per trace. The general
  laws have no such bounds.

- **Publication.** Logical Ethereum accounts omit their storage root.
  The executable validates canonical RLP, derives the missing field
  from slot suffixes and computes account and MerkleDB commitments.
  The library checks forgetting, idempotence and root congruence
  under [explicit hypotheses](ROOTS.md#logical-cells-and-rows).
- **Differences.** Both modes have pointwise reconstruction, minimality,
  rebase and complete range replacement. The laws distinguish a
  redundant put from a real change and a missing change from a
  missing pair. Page convergence assumes agreement with one target.
- **Byte entries.** `make check-s7` exercises all 17 selectors, including
  SHA-256, Keccak-256 and the row computations. The TinyCC compiler
  binds the fixed-selector operation to one byte instruction and a
  pinned, decoded Wasm program. The checked launcher preflights that
  program on the exact input and compares the entire reply.

- **Checked Wasm (`src/target/`).** `ir` and `abi` show the checked
  identity, layout and budget at the two stages. `build` emits one
  import-free Wasm module. `check-wasm` validates it against fresh
  source. `run-ir` and `run-wasm` check resources and return the same
  canonical answers as `eval-hex`. `make check-target` includes
  independent validation and execution with WABT and Wasmtime.

- **Cells and duals.** The kernel checks `Free`, `leaf`, `fork`
  and `freeInd`. The library checks dependent signatures with
  coherent arity transport, monad laws, duals on finite words, both
  counits, coextension and interaction with requests. A checked
  reader bounds observation depth, including composed demands.
- **Finite observations.** A first-class projection, a suite of tests
  and finite image evidence give a local set quotient. The free and
  dual instances also require the corresponding operation laws.
  Two-sided contexts act in time order with the opposite product on
  the right. The tests include bounded observations of the dual.
- **D3 histories.** Equality of action on every starting state
  is equivalent to equality of normal patches for inhabited values.
  Setness and a covering enumeration with byte premises give the
  equivalence of history classes and patches. The action computes
  along the whole type path. The [indexed proofs](CELLS.md#histories-for-each-mode)
  construct witnesses per key and cover account and slot keys as
  well as MerkleDB keys. They check the logical batches, both
  inverse laws, the moving action and observation throughout the
  interval. Watches preserve both option layers, composition, application
  and agreement after common successful edits. Injections of both
  class tables into tuples give the [product bounds](CELLS.md#bounds-and-exact-sizes).
  Repeating one presence watch still gives two states and three edits. With
  byte-list setness, one key suffices to prove that no certified
  finite observer on full byte histories can reflect equality.
- **S4 library (`lib/`).** Check view extensionality, lookup after
  enumeration, strict order, slices, both units, associativity, last
  write, idempotence, both commutation directions, append, action,
  fusion and partitioned execution. The proofs use arbitrary values,
  operations and starting states. Key reflection and mathematical
  enumeration have [explicit byte premises](VIEWS.md#proof-boundary).
- **Mode-indexed observations.** MerkleDB permits empty values.
  Ethereum distinguishes account keys from address-plus-slot keys.
  Parsing a typed key's bytes recovers it. Account observations erase
  the supplied root. Slot observations retain their payload.
- **Dependent cases.** `caseInd` checks dependent branches for
  `Flag`, `Option` and `Sum`. The current `s8-v6` rules refuse all
  earlier stores with `DB_VERSION`. Keep the originals intact and
  recheck source in a fresh store.

- **Checked programs (`src/db/`).** `add` and `update` publish immutable
  Poseidon2 records, resolved types, names, evidence and dependency
  indexes atomically. A same-type edit rebinds unchanged dependents
  and replays conversion, tests, contracts and proofs. A result type
  change requires updated and checked callers throughout the closure.
  `rename` leaves records, evidence and caller links unchanged.
- **Inspection and transfer.** `query` reads one generation. Inspect
  callers, dependents, references, unfolded names, signatures, types,
  evidence or a transaction receipt. `export` produces one settled
  database file. `verify` checks it and replays active obligations.
  [Historical S3 validation](VALIDATION.md) covers ARM64 and x86-64 macOS builds
  and a Linux ARM64 VM, including transfer in both directions.
- **S2 Purview kernel (`src/kernel/`, `build/langc`).** Parses and checks
  annotated and uniquely inferred `def` declarations over two noncumulative
  guest universes (`Type 0`, `Type 1`) plus internal top and external
  dimension classifiers. Implements dimension-preserving directed twisted
  cube maps (`D 0` through `D 6`, `dmap`, `vertex`, `dtable`), separate
  Dedekind equality paths (`I`, `/\`, `\/`, `@`, `Path`, `PathP`, `refl`),
  mixed faces and overlap-checked systems, `hcomp`/`hcompBack`,
  `transp`/`transpBack`, `Equiv`/`Glue`/`via`/`glue`/`unglue`, checked
  `ua`/`along`/`uaBeta` at levels 0 and 1, fixed higher inductive types
  (`Coeq`, `Trunc`, `SetTrunc`), lists with `listInd`, and bounded total
  word arithmetic (`Fin`, `AddFits`, `MulFits`, `fits`, `natAdd`, `natMul`,
  `natSub`, `natEq`, `natLe`, `checkedAdd`, `checkedMul`, `checkedDiv`,
  `checkedMod`).
- **R1 scalar certification and evaluation (`src/kernel/profile.c`,
  `src/kernel/machine.c`).** `build/langc certify`, `eval` and `eval-hex`
  translate checked straight-line scalar entries (up to 8 inputs, 256
  instructions, 1 frame, scalar `Nat`/`Flag`/`Unit`/`Fin N` inputs and
  optional `Option Nat` output), run an independent range and plan check,
  validate canonical encodings before entry, and refuse uncertified
  constructs and arithmetic that could trap.
- **S3 conversion evidence (`src/kernel/evidence.c`).** Captures in-memory
  elaborated trees, raw unreduced conversion premises, local scopes, face
  restrictions, unfolded references with old values, speculative fallbacks
  and erased fit proofs. `build/langc evidence FILE NAME` prints a summary
  projection. `test/kernel/evidence.c` audits the raw trace directly.
- **Preserved S1 kit (`make kit`) and independent models (`probe/models`).**
  The S1 kit still passes its unchanged 813 differential comparisons and
  domain/review gates in isolation under `build/kit/`. The standalone C
  models and S1 probes remain unchanged for cross-checking.

## Limits and next steps

- **Program storage.** Start from a trusted checked store. Local integrity
  checks do not authenticate arbitrary imports. Use one thread per
  process with the pinned SQLite build. A live file can have journals.
  Use `export` before copying it. [Limits and the replay argument](TRANSACTIONS.md)
  describe bounded refusal, the hand proof and its assumptions.
- **Target limits.** Each Wasm executable uses one fixed page. Read the
  [scalar obligations](TARGETS.md#certificate-and-caller-obligations)
  and the [row](BYTE-TARGETS.md#native-stack-and-host-contract)
  and [page](PAGE-TARGETS.md#stack-and-storage) obligations.
  The scalar body is straight-line. Both byte programs admit bounded
  loops and a checked acyclic graph of direct calls.
  JS requires the [separate host contract](JS-TARGETS.md#host-boundary-and-admission).
  The [EVM caller](EVM-TARGETS.md#caller-guarantee) must guarantee
  the whole allowance. Fifteen row and nine page selectors still
  return `REFUSE_TARGET`. No remote execution or deployment is needed.
  `src/wasm.c` belongs only to the S1 kit,
  which still allows arithmetic traps.
- **Scalar evaluator scope.** The S2 evaluator covers straight-line scalar
  entries only. Compound entry layouts, runtime loops/folds, closures and
  residual Kan, HIT or free induction expressions are refused before
  execution. A word budget alone does not bound the work of an
  arbitrary label function. `invert` and `presenceEntry` have scalar
  certificates and checked Wasm implementations. `oneAdvance` gets
  `REFUSE_DEMAND`.
- **Loader vs caller preconditions.** In C (`machine_run`), the caller
  must supply valid, disjoint, aligned buffers matching the reported byte
  capacity, step budget and frame count. In the CLI (`eval`, `eval-hex`),
  the binary allocates `Frame` internally and rejects malformed decimal or
  hex input, bad tags and out-of-range `Fin` indices before execution.
- **Model limits.** The mathematical traversal is too large to run.
  S4 gives no physical traversal or storage correspondence proof.
  Account decoding is a parameter in the proofs. S7 includes a
  concrete decoder and finite comparisons. It assumes a complete
  state when computing a full root. Equivalence of the bounded code
  and mathematical folds remains a hand argument with finite checks.
  S8 assumes binding for each pair, reflection of the supplied tests
  and validity of the finite inputs. It supplies no general proof of
  collision resistance, C or Rust correspondence, concrete wire
  decoding, crash recovery or durable storage. The command relation
  describes completed calls and carries no fairness guarantee.
- **Open slices and proof gaps.** S5 covers the stated container scheme.
  There is no arbitrary recursive HIT declaration or general
  productivity inference. Full `Hist` can be infinite. Finite views
  cannot justify a new key, root, rebase or commit decision.
  S11 tests [STARK/FRI for addition](EXECUTION-ARGUMENT.md). R6 is
  open for the concrete protocol. Discovery and funding fixtures
  remain for S13. Mechanized
  metatheory for global subject reduction, confluence and presheaf model
  soundness remains open. See [SPEC section 9](../SPEC.md#9-decisions-and-remaining-limits)
  and [validation](VALIDATION.md).

# purview-lang plan

S1 specified the language and recorded the [decisions](#12-s1-decisions).
S2 ported the mixed cubical kernel, fixed higher inductive types,
in-memory S3 conversion evidence and bounded scalar R1 refusals into
`src/kernel/` (`build/langc`), keeping the S1 kit isolated under
`make kit`. S3 adds immutable program records, conversion replay and
checked publication in `src/db/`. S4 checks [views and patches](VIEWS.md).
S5 checks [cell signatures, duals and finite observers](CELLS.md)
including D3 histories and the moving action.
S6 implements [the scalar IR, checked Wasm launcher and export](TARGETS.md).
S7 checks [D4 and D5](ROOTS.md) and adds [byte entries](BYTE-TARGETS.md).
S8 checks [verified pages](VERIFICATION.md) and [completed commands
and finite correspondence](COMMANDS.md) for D6 to D8.
S9 adds [checked JS ES modules](JS-TARGETS.md) for the three
existing IR profiles.
The [specification](../SPEC.md) distinguishes required
behavior from proposed implementation details, and
[validation](VALIDATION.md) records the measured evidence.

Read `p then q` in time order. The earlier edit is on the left.

## 1. Requirements and fixed choices

| Id | Requirement | Mark |
|---|---|---|
| R1 | No program that can cause a run-time error compiles. | USER |
| R2 | The host language is TinyCC. | USER |
| R3 | Type constructors are first-class finite observational quotients of cell monads and their duals. The architecture is univalent and cubical. It keeps Glue, computational paths and local truncation. Its computational representation is a Dedekind cubical type theory. The computational intervals are twisted intervals. Twisted finite monoids give bidirectional observation. | USER |
| R4 | Base types and operations are the minimum that represents the design "An algebra of authenticated views" (`design/DESIGN.md`). | USER |
| R5 | The first compilation target is a Wasm executable. The additional targets are a JS ES module and EVM bytecode. | USER |
| R6 | Executions are zero-knowledge provable. The proof system is post-quantum and uses no lattice assumption. | USER |
| R7 | Store checked definitions in one portable database file. Hash the resolved syntax tree with hashed references and store all inferred types. Definitions are immutable. A rename costs constant time in the number of callers. Text is input. | USER |
| R8 | Update definitions and their dependents in one checked transaction. Preserve the same-type fast path, check all affected obligations and give precise diagnostics and queries. Readers see only checked states. | USER |
| R9 | Make the language easy for agents to choose and use for suitable scripts. Include tools, examples, discovery, measurement and funding as described in section 9. | USER |

The selected name is purview-lang. S0 published one signed-off root
commit on `main` at `MavenRain/purview-lang`. The repository is public.
The additional target choices exclude native C99 and RISC-V RV32IM.

## 2. Readings of the R3 terms

### 2.1 Dedekind interval for equality

Use the free bounded distributive lattice on path names. Its terms
use `0`, `1`, meet and join. Compare their monotone Boolean functions by
normalizing to antichains of finite sets of names. The empty antichain
denotes zero. The singleton containing the empty set denotes one.
Join merges alternatives. Meet takes unions of pairs of alternatives.
Remove duplicates and strict supersets after each step. If normalization
exceeds its budget, refuse the term with a diagnostic.

### 2.2 Directed twisted cubes

Use dimension-preserving graph maps between reflexive twisted cubes.
Compose by functions on vertices. A directed term is part of a valid
map for the whole context. There is no arbitrary exchange, reversal or
diagonal. Use endpoint faces, finite intersections and unions with
agreement on each overlap. Pull back along actual oriented inclusions.
Equality uses section 2.1 separately. There is no automatic conversion
from edges to paths.

See [the source checks](INTERVALS.md) for the identity counterexample
in the printed ternary composition, the pair alternative, the opaque
rules of theorem 65 and the separate strict models. S2 must justify
the mixed context and reductions before relying on them.

### 2.3 Twisted finite monoids and bidirectional observation

Let `M` be a finite monoid. Use `Tw M = M x M^op`, with multiplication
`(a,b) * (c,d) = (a*c,d*b)`. Swapping the factors reverses products.
The left action `(a,b) . m = a*m*b` tests an earlier context and a later
context. For an observation `o`, compare `m` and `n` by asking whether
`o(a*m*b) = o(a*n*b)` for every `a,b`. This relation respects composition
on both sides. Taking the identity on both sides recovers the original
observation. Require a homomorphism from histories into the finite
monoid, or a separate proof that the resulting quotient is finite.

For the observer in design section 3, restrict a patch to the watched
keys and classify its values. Show that projection preserves composition
and that observing the result of an edit agrees with acting on the
observed state. With `n` watched keys and `d` value classes there are at
most `(1+d)^n` observed states and `(2+d)^n` observed patches. At one key,
presence alone gives two states and three edits. Deleting and keeping
agree on an absent key. A preceding put distinguishes them.

Apply the two-sided test to every admitted finite observation of the
productive dual as well. Prove a demand bound for execution. The
design's stability under common future edits alone cannot establish
this law. Rebase depends on captured endpoints. A small observer can
lose information needed for a new key, a root or a commit right.

### 2.4 Cell monads, duals, quotients and local truncation

Start with a free monad on a cell signature. Try a cofree comonad on
the dual signature. Require productive observations of a dual and a
finite bound on the observations in any executable call.

Make the finite quotient available as a type constructor. Pass its
signature, observer and evidence together. Check that the operations
respect the relation, the observations factor through it and the image
has a finite presentation. Require the corresponding laws for the
dual's observations. A finite signature alone gives no bound on states.

A candidate set quotient has `pack` for representatives, `glue` for
related representatives and `trunc` for equality of parallel paths.
Eliminators must respect each constructor. Use local set truncation
here and local propositional truncation to hide command witnesses.
Keep the rest of the type theory univalent.

For the full `Hist` of design section 3, equality ranges over **every**
starting map. Use `preserve` and `reflect` to connect it to patch equality.
Prove `section` and `roundtrip` before forming the equivalence between
`Hist` and `Patch`. For a smaller observer, a map back from the finite
image needs a representative for each reachable class and its own
inverse laws. Repeated watches and unused classes can make the image
smaller than the bound. Unbounded byte values can make the full
`Hist` infinite even with finitely many keys. Keep this general set
quotient separate. Admit `key` and `classify` as value parameters
of the [finite former](../SPEC.md#finite-former). Require evidence
of reachable classes for the actual parameters. [S5](CELLS.md)
uses dependent containers with shape paths, duals on finite request
words and exact images of projections. The library checks the
operations and inverse laws for these signatures. Its depth bounds
still need separate execution certificates for residual computations.

## 3. No run-time errors (R1)

The kit sample can trap on integer overflow. R1 is a requirement for
the language. A successful sample build gives no evidence for R1.

The checker may admit an executable only when it can establish
all of the following for every allowed input.

1. Each function terminates. Check structural recursion or a decreasing
   bounded measure. Bound the demand on productive data.
2. Every primitive is total. Use a nonzero divisor, a bounded index,
   or a checked operation returning `Option` or `Result`. Define arithmetic
   at the limits. Validate input lengths and tags before use.
3. No path can trap, throw, run out of stack, access invalid memory,
   fail an allocation or exhaust its execution budget. Include all
   callees, encoders, decoders and imports in this argument.
4. Each entry has finite bounds for steps, live memory and stack. State
   input limits at the boundary of an executable. A theorem about all
   byte lists must keep its generality. Refuse a compilation if its
   bounds are unknown or if computing the bounds overflows.
5. All required paths and contracts check. A limit in the compiler
   itself gives a refusal and a source location.

A completed call can return a value such as `ok none`,
`error RevisionNotFound`, `error ParentNotLatest` or a proof error.
These outcomes have distinct meanings. Preserve the world that results
from a failed command. Model a blocked worker by a relation on completed
calls. Never implement it as an unbounded wait in a checked entry.

Section 7 lists target obligations. Allow pre-entry refusal. Require
the caller's gas guarantee on the selected EVM fork. Return modeled
errors as data and rule out deliberate reverts. Disable any target
without an enforceable contract. See the [refusal table](../probe/CAPABILITY.md#r1-refusal-table).

## 4. Kernel and type formers (R3)

Start with the TinyCC front end. [Kernel ancestry](../probe/SOURCES.md#kernel-ancestry)
resolves the errand-lang references to notary and its earlier sources.
Keep the three regression cases. Replace the free De Morgan algebra
and adapt conversion and boundary checks to both sorts.

| Part | Evidence required before accepting it |
|---|---|
| Dimension terms and faces | Compare directed maps with the graph definition and Dedekind forms with independent truth tables. Check face pullbacks, endpoint agreement and mixed substitution. |
| Paths, `PathP`, `hcomp`, `transp` | Check boundaries and overlapping faces. Refuse inconsistent tubes. Reduce `ext` and `at` on a concrete view. |
| Glue and univalence | Check `unglue`, transport along `ua`, both ends of `along` and the computation of `actionPath` on a moving argument. Check whether `action-computes` reduces by reflexivity as in the companion. |
| Cells and cocells | Check positivity, formation, induction, productive observation and the laws for each allowed signature. |
| Quotients | Check the relation and each eliminator. Refuse a missing finiteness witness, a false factorization or a constructor that distinguishes equivalent inputs. |

Use a failing example for each refusal. An accepted example must also
compute where the rule promises computation.

## 5. Base signature (R4)

Use [the design](../design/DESIGN.md) as the sole source of domain
types and operations. Define a concept from smaller parts whenever
possible. Listing a concept here does not make it a primitive.

| Design section | Minimum vocabulary | Laws or cases to keep |
|---|---|---|
| 1. Lookup | `Fin`, bytes, lists, dependent pairs and functions, products, `Option`, `Cell`, `State`, `empty`, `entries`, `slice` | A proper prefix sorts first. The empty key is legal. Writes use at most 1,024 bytes per key. Query bounds can be longer. Check lookup after enumeration and view extensionality. |
| 2. Batches | `Edit`, `Patch`, `keep`, `set`, `Put`, `Delete`, `DeleteRange`, `act`, identity, composition, `apply`, `atom`, `norm`, `run` | Check append, action, fusion, both units, associativity, last write and exact commutation by `Compatible`. Deleting the empty prefix clears the map. |
| 3. Histories | `Batch`, `Hist`, `normal`, `realize`, `equiv`, `ua`, `view`, `project` | Keep the hypotheses on inhabited values and setness. Check both directions of equality, the paths in section 4 and the two observer laws in section 2.3. |
| 4. Commitments | Mode and instance, mode-indexed keys, logical values and payloads, `Digest` (32 bytes), optional roots, publish, forget, canonical tree, MerkleDB fold and Ethereum trie | Check `erase-publish`, idempotent canonicalization and `root-cong`. Test the two empty roots, empty bytes versus absence, nibble paths, the 32-byte thresholds and a slot change that changes an account's published bytes. |
| 5. Differences | Decidable cell equality, `delta`, `rebase`, `cut`, `mask`, `Agree` | Check reconstruct, minimality, unchanged, changed, inside, outside, cover and from-source. Rebase a redundant put over a concurrent write. |
| 6. Proofs | `Result Error A`, trusted mode and digest, `Wire`, point, range and change claims, `PrefixOf`, `InRange`, `Sound` | Use only certified coverage. Check `checked-page` and `verified-cut` with their premises. Keep the frozen witness and base through structure, candidate and finish. Check deletion at the last key and continuation after verification. |
| 7. Commands | `Parent`, `Revision`, `Proposal`, `World`, finite partial maps and sets, nonempty lists, sums, `hProp`, `Cmd`, return and bind | Check the child equations, lookup order, commit table, handle consumption, `update`, both directions of `Stable`, a lost agreement and the conditions for successful close and reopen. |
| 8. Implementation | `Rep`, `RepWorld` | State `construct-law`, the paired rows and root in `observe-law`, and the matching transition for each completed command. Prove each against a concrete implementation before claiming correspondence. |

Keep these distinctions in examples and proofs.

- A missing change inherits a cell. A missing pair inside a complete
  certified range deletes the cell. For a request from `a` through `c`
  certified only through `ab`, preserve the receiver's `b` and `c`.
- For Ethereum, work with logical account fields and slots when rebasing.
  Derive the storage root when publishing. Authenticate a page with the
  target exterior and keep the local exterior in the proposal.
- Root equality alone gives no path between maps. State binding for the
  relevant commitments as a premise and prove reconstruction separately.
  A proposal off revision `i` can go stale after a change and its undo,
  even when the contents return to their old value.
- S4 introduces the mode-indexed families alongside the general proofs
  in [the guest library](VIEWS.md). Keep the byte equality and alphabet
  premises explicit. Account decoding is a parameter here.
  S7 supplies bounded SHA-256 and Keccak-256 primitives, independent
  reference code and shared vectors. Check the codec law when
  instantiating a mathematical model. The executable validates
  accounts and requires complete slot sets for a full root.
- Keep visibility, completed writes, held snapshots and commit rights
  separate. S8 covers the model and an executable verifier on finite
  maps. Keep the wire format and persistence abstract. Preserve the
  conditional results of [SPEC section 6](../SPEC.md#6-core-operations).

## 6. Codebase database and transactions (R7, R8)

This database stores programs. The worlds in design section 7 model
the data those programs describe. They have separate commit rules.

1. Parse and check a text submission once. Resolve each reference to
   its target hash. Store the canonical resolved tree and full type,
   including inferred parts, in one portable file. Hash a versioned
   canonical record with Poseidon2. If a hash already exists, compare
   the complete record before reuse. Never mutate an existing definition.
2. Store names in a separate namespace. A rename moves a binding with
   constant work in the number of callers. It leaves callers and
   definition hashes unchanged. Editing a body creates a new record.
3. Build a candidate root privately. Walk reverse dependencies through
   the whole affected graph in dependency order. If the resolved type
   stays the same, substitute the new hashes and rehash dependents
   without repeating their type checks. Before commit, run every
   affected test and check every affected contract and proof.
4. In dependent types a proof may use the old body's reduction even
   when its type is unchanged. Record such conversion obligations and
   replay them on the candidate. Reuse a typing derivation only under
   the [record and replay rules](TRANSACTIONS.md). Missing or failed
   evidence blocks publication.
   Include the case where a value changes and an old reflexivity
   proof ceases to hold.
5. If a type changes, including an inferred result type, require every
   affected dependent to be updated and checked. Apply this rule at
   each step where a dependent's own type changes. Recheck the affected
   tests, contracts and proofs before publishing.
6. Publish the namespace, records and query indexes atomically against
   the original root. On conflict or failure, leave the old checked
   state visible. Test with concurrent readers, two writers, a failed
   law, interruption and reopen. A reader must see one complete version.

S3 implements `langc add`, `langc update`, `langc rename`, `langc query`,
`langc verify` and `langc export`. Report the failing definition, contract or constraint
with its location. Let an agent request details, callers, dependents,
types or matches for a signature without reading the source again.
Use the [source review](../probe/SOURCES.md#program-database-and-tooling)
and the [publication experiment](../probe/CAPABILITY.md#publication-experiment).
Test mixed file modes and interruption on each supported platform.

## 7. Targets (R5)

S6 implements T1 for the straight-line scalar fragment. `build/langc`
rechecks source and binds the IR to the existing definition and type
hashes and rules profile. The launcher checks the exact module, its
decoded function, the complete input, the allowance and buffer sizes.
The host supplies the [resource guarantees](TARGETS.md).
`make check-target` exercises all scalar opcodes, checked failures,
the two S5 entries, limits and invalid files with independent Wasm
validation and execution. A bound on reader depth alone gives no work
certificate.

S7 extends T1 with an exact byte operation, a pinned Wasm implementation
and a distinct certificate. `make check-s7` includes independent byte
and state models and comparisons across source, IR and both Wasm engines.
See [the launch and memory rules](BYTE-TARGETS.md#decoder-and-launch).

S8 adds [page and command entries](PAGE-TARGETS.md) with eleven
fixed selectors and a separate pinned module. `make check-s8`
compares source, IR, checked Wasm and independent execution against
finite models. It checks both successful calls and preflight refusal
when the checked machine cannot reserve enough steps. `make check-s8-db-cli`
exercises conversion replay separately from the D7 transition model.

S9 implements [T2](JS-TARGETS.md) from the same checked IR. A
canonical file binds the entry, hashes, layout, target charges and
fixed runtime. The TinyCC launcher checks every result from a private
Node process before admitting a bounded copy. `make check-js`
compares all three profiles on the same inputs as Wasm and checks
the JS host boundary separately.

S10 implements [T3](EVM-TARGETS.md) for the scalar profile and
four fixed selectors. `make check-evm` reuses the checked inputs and
answers, adds local geth and checks the caller and creation
arithmetic separately. Each other selector still gives `REFUSE_TARGET`.
Reusing the fixed-width instruction tables exceeds the runtime size
limit. A different lowering must check its own sizes and all paths.

Lower checked definitions to a common first-order intermediate
representation (IR). Preserve any path or transport that affects a
result. Erase evidence only after proving that the remaining program
computes the same answer. Check bounds again after lowering, including
the extra work of each target.

| Order | Artifact | Proposed checks |
|---|---|---|
| T1 | Wasm executable | Check the complete module and input before narrowing. Reserve one page, fixed locals and stack. Run the single function export without imports or growth. The scalar profile has no calls. The byte profile checks all direct calls and excludes recursion. |
| T2 | JS ES module | Export functions from a self-contained `.mjs`. Bound buffers and indices, avoid recursion on the host stack and check conversions and exceptions at the input boundary. |
| T3 | EVM bytecode | Specify the fork, deployment and call inputs. Check code size, valid stack use, memory expansion, all exits and gas for deployment and execution. State how callers can enforce the bound. |

Use the evaluator as a reference. Compare outputs and error values on
the same inputs for all targets, including the largest admitted inputs.
Test the first rejected size and a missing resource bound. Check the
SHA-256 and Keccak-256 implementations against shared vectors. Review
the `tcc-wasm`, `tcc-js`, `tcc-evm` and `tcc-evm-contract` host kits
for reusable code. The seed includes only the Wasm kit.

## 8. Proof of execution (R6)

S11 tests [one checked addition](EXECUTION-ARGUMENT.md). The concrete
commitment and transcript still need a quantum soundness argument and
a privacy proof under composition. Keep production admission closed.

A proof of an execution and a proof about a page in design section 6
answer different questions. For an execution, bind a checked definition
hash, the IR semantics and program, the public input and output, and
the declared bounds. Prove the existence of private input and a valid
trace from the initial state to the stated result. Bind any external
observations used by the computation. Include error values in the result
encoding. A proof about the IR needs a separate argument that each
emitted program implements that IR.

Investigate a transparent small-field STARK with hash commitments and
[FRI](https://doi.org/10.4230/LIPIcs.ICALP.2018.14) for low-degree
testing. Encode the initial state, transitions, memory consistency,
halt, padding and output as algebraic constraints. A static step bound
gives a maximum length. Use a public padded length when the actual
length would reveal a secret.

R6 excludes lattice assumptions and requires both post-quantum security
and zero knowledge. Before making either claim, specify the field,
commitments, transcript, challenge sampling, masking, randomness source
and parameters. Account for every opened value and for the information
in the public statement. Provide soundness and simulation arguments
against the intended quantum adversary, including any Fiat-Shamir
transform. Random rows and salted leaves alone leave those arguments
open. See [A note on adding zero-knowledge to STARKs](https://eprint.iacr.org/2024/1037.pdf).

Start with an independent off-chain verifier. Reject altered program
hashes, inputs, outputs, steps, memory records and padding in tests.
Study the feasibility of an EVM verifier under the same proof profile
and R1. See the [separate arguments and checks](EXECUTION.md). S1
ships no prover or verifier.

## 9. Agent surface and adoption (R9)

The [README table](../README.md#when-to-use-purview-lang) and
[agent guide](../AGENTS.md) describe what runs. S12 exercises the
first four rows locally with [checked examples](../SKILL.md),
[bounded stdio calls](AGENT-TOOLS.md) and a [token comparison](TOKEN-COMPARISON.md).
The remaining rows belong to S13 or require separate authorization.

| Need | Deliverable and check |
|---|---|
| Write and repair | One canonical form per operation. `langc fmt` is idempotent and preserves meaning. `langc check --json` gives locations, fix hints and counts for `parsed`, `typed` and `laws_discharged`, including on refusal. |
| Learn | Publish a `SKILL.md` with name and description in frontmatter, when to use the language and three to five graded examples. Run each example in the gate. |
| Query and verify | Write `langc mcp` in C compiled by TinyCC. Expose focused queries. Design the first paid tool around a supplied page and its certified coverage. |
| Compare | Use the same task, input, result, checks and tokenizer for purview-lang, Python and Rust. Publish programs, versions, counts and the cost of a failed check and repair. |
| Discover | Prepare a public MCP registry entry, an OpenAPI description, x402 discovery material and short usage examples. Explain which verification work is available. |
| Fund | Add `.github/FUNDING.yml` and `funding.json`. For a project site prepare `llms.txt` and, where useful, `.well-known/ai-donate.json`. Explain where funds go and whether agent payments are welcome. |
| Charge per use | Model a price of USD 0.01 per page and coverage call in the HTTP 402 fixture. Check the price and receipt with synthetic data only. |

The S12 page tool implements the finite part of this contract.
See [the validation results](VALIDATION.md#s12-local-tools).
Accept a trusted mode and root, claim, request bounds, proof data
and a finite receiver.
Validate the size profile and supported verification interface first.
Return either a typed refusal or the exact certified interval, checked
rows, continuation and receiver after replacing **only** that interval.
State the trust assumptions. If a wire decoder or authenticator is
missing, refuse a raw proof. A model fixture must say what was assumed.
Publish example limits on bytes, rows, work and output before charging
could be considered. Test an idempotent retry with a mock receipt
binding the request digest, profile, price and outcome. Reject a
changed request or stale receipt. No deployment, listing or payment
is authorized here.

Keep human support such as GitHub Sponsors primary. Measure use,
verification cost, success, repeat traffic and payments before a
larger campaign. For a larger formalization, describe a milestone
with escrow, a checkable deliverable and a way for contributors to
review or vote on it on AgentFund or a similar service. Deployment,
paid listings and fundraising campaigns are separate decisions.

## 10. Rules for each slice

- Start with the law or refusal the change must satisfy. Record the
  failure, implement the change and rerun the check. Preserve each
  assertion. Group related observations under one outer `Path` when
  they have the same assumptions and quantifiers.
- Use errand-lang for new scripts. For errand-lang or payoff-lang,
  run that language's `build/langc check --json` before and after the
  implementation. Keep the kit's existing test drivers. Write new
  tests in the language of the code under test.
- Run the full gate before handoff. Keep passing examples, expected
  refusals and target comparisons separate in the report.
- Preserve the design verbatim. Use plain English and ASCII hyphens
  in new text. Stage only the current slice. Commit or push only on
  separate authorization. Use `git commit -s` without co-author or
  generated-by trailers for an authorized commit.

## 11. Slices

| Slice | Work and exit check |
|---|---|
| S0 | Scaffold with `tcc-wasm`, preserve the design, publish this plan and the two guides, and pass the sample gate. |
| S1 | Record the twelve decisions, specification, host results, model checks and open obligations. |
| S2 | Ported the kernel (`src/kernel/`, `kernel/prelude.lang`, `build/langc`) with directed graph maps, Dedekind paths, mixed substitution, Glue, checked `ua`/univalence, `hcomp`, `transp`, fixed HITs (`Coeq`, `Trunc`, `SetTrunc`), S3 evidence hooks and bounded scalar R1 refusals. S2 refused target emission. See [INTERVALS.md](INTERVALS.md) and [VALIDATION.md](VALIDATION.md). |
| S3 | Implemented [portable program records and transactions](TRANSACTIONS.md), replay without ordinary dependent checks, closure checks for changed types, queries, rename, rollback, recovery, verification and export. See [validation](VALIDATION.md). |
| S4 | Implemented [views and patches](VIEWS.md) for design sections 1 and 2, including general proofs, sparse traversal conditions, mode-indexed Ethereum observations and S3 replay against a fresh check. See [validation](VALIDATION.md). |
| S5 | Implemented [cells, duals and the finite former](CELLS.md). Checked design section 3 over general values and in both modes, including the moving action and observation. Checked the two-sided context action and exact finite classes. See [validation](VALIDATION.md). |
| S6 | Implemented [common IR v1 and Wasm v1](TARGETS.md) for bounded scalar entries. Compared the checked launcher and export with source reduction, the evaluator and Wasmtime. See [validation](VALIDATION.md). |
| S7 | Implemented [publication, roots, differences, rebase and complete range replacement](ROOTS.md) for both modes. Checked [bounded byte entries](BYTE-TARGETS.md) on the evaluator, IR and Wasm. |
| S8 | Implemented [verification](VERIFICATION.md), [completed transitions, page stability and finite correspondence](COMMANDS.md) and [page targets](PAGE-TARGETS.md). Actual wire, storage and Rust correspondence remain open. |
| S9 | Implemented [JS ES modules](JS-TARGETS.md) for the scalar, row and page profiles. Compared the checked files and raw exports with the evaluator, IR and Wasm. |
| S10 | [Compare stateless EVM bytecode](EVM-TARGETS.md) with the same cases. Check creation, gas, stack and caller bounds. Refuse unsupported selectors. |
| S11 | Tested a [small-field STARK with FRI](EXECUTION.md) for one checked addition, an off-chain reader and a separate Cancun reader. The [soundness and privacy arguments](EXECUTION-ARGUMENT.md) leave concrete R6 open. |
| S12 | Tested [formatting, JSON and the TinyCC MCP server](AGENT-TOOLS.md), four Skill lessons and the [offline comparison](TOKEN-COMPARISON.md). |
| S13 | Validate discovery and funding metadata, prepare listings and define how to measure use. |

## 12. S1 decisions

The user settled all twelve questions on 2026-12-13 Pacific time.
These decisions govern [the specification](../SPEC.md#9-decisions-and-remaining-limits).
Detailed algorithms and concrete profiles still need their slice checks.

| Question | Ruling and consequence |
|---|---|
| Q-S1-1. Which twist, terms and faces? | Use dimension-preserving graph maps for directed twisted cubes. Use endpoint faces, unions, intersections and overlap checks. Keep Dedekind equality paths separate. Prove the interaction in S2. |
| Q-S1-2. Which observations? | Use the two-sided action of `M x M^op` for both. Bound executable observations of the productive dual. |
| Q-S1-3. Future designs? | Recommend the choice for review. Change only Purview here. |
| Q-S1-4. Which observer parameters and classes? | Admit value parameters. Require a checked reachable image, witnesses and inverse laws for a map back. Keep full Hist over all inputs separate from finite observation. |
| Q-S1-5. How does R1 treat resources and errors? | Allow pre-entry refusal. Require the caller's gas bound. Return errors as data. Exclude deliberate reverts. |
| Q-S1-6. Which hashes? | Supply bounded, checked SHA-256 and Keccak-256 primitives. Hash immutable definition records with Poseidon2. |
| Q-S1-7. How far do D6 to D8 go? | Model them and implement a finite-map verifier. Keep wire decoding and persistence abstract. |
| Q-S1-8. Which proof route? | Study a transparent small-field STARK with FRI, off-chain verification and EVM verifier feasibility. Require separate quantum soundness and privacy arguments. |
| Q-S1-9. Include Agda? | Keep both companions external in later slices. |
| Q-S1-10. Which Wasm entry? | Use a checked launcher and an export. |
| Q-S1-11. When do mode families enter? | Start in S4 alongside the shared proofs over general values. |
| Q-S1-12. Which first tool and price? | Design a paid page and coverage check at USD 0.01 per call. No operational action. |

## 13. Sources

- [An algebra of authenticated views](../design/DESIGN.md) gives the
  domain model. Its section 8 names the external companions
  `Firewood.agda` and `FirewoodExamples.agda` and describes the scope
  of their checks. They remain external.
- [Pinyo and Kraus](https://arxiv.org/abs/1902.10820) and
  [Pinyo's thesis](https://arxiv.org/abs/2307.01327) give the directed
  graphs. Compare [Cavallo and Sattler](https://doi.org/10.4230/LIPIcs.LICS.2026.27)
  on the product alternative. See [the precise claims](INTERVALS.md).
  The monoid action is a separate project decision.
- The seed uses `lang-template` at `5265a2aad2a258bb0819714ec7e71cebdb663e59`.
  See [the kit guide](host/README.md) and [tool versions](../PIN).
- [Source comparisons](../probe/SOURCES.md) pin the kernel,
  database and tooling candidates and distinguish the docket-lang
  experiment from [S11 evidence](EXECUTION.md).

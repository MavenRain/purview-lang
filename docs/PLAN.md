# purview-lang plan

At S0 only the TinyCC kit sample runs. The language, the safety checks
and the proof system are planned work. See [the sample commands](../AGENTS.md)
and [the design](../design/DESIGN.md).

Section 1 records the request and the decisions of 2026-12-13. The rest
of this plan proposes how to meet them. Section 12 collects the questions
for S1. A source gives a starting point for a proposal. Each port needs
its own checks.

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

The selected name is purview-lang. Publish the seed as one signed-off
root commit on `main` at `MavenRain/purview-lang`. The repository is public.
The additional target choices exclude native C99 and RISC-V RV32IM.

## 2. Readings of the R3 terms

### 2.1 Dedekind interval

Use the free bounded distributive lattice on dimension names. Its terms
use `0`, `1`, meet and join. Compare their monotone Boolean functions by
normalizing to antichains of finite sets of names. The empty antichain
denotes zero. The singleton containing the empty set denotes one.
Join merges alternatives. Meet takes unions of pairs of alternatives.
Remove duplicates and strict supersets after each step. If normalization
exceeds its budget, refuse the term with a diagnostic.

### 2.2 Twisted interval

[Cavallo and Sattler](https://arxiv.org/pdf/2605.15080) take an interval
and its dual together. Theorem 65 concerns opaque rules. Section 7 gives
models with strict rules. The computation rules in this kernel still
need a separate justification.

Try two independent Dedekind coordinates for a twisted dimension. For
pairs over these coordinates, use the following equations.

```text
zero                   = (0, 1)
one                    = (1, 0)
rev (p, n)             = (n, p)
meet (p, n) (q, m)     = (meet p q, join n m)
join (p, n) (q, m)     = (join p q, meet n m)
```

Substitute both coordinates together. Reversal exchanges the endpoints,
is its own inverse and exchanges meet and join. Keep the two coordinates
independent even when a term appears beside its reversal. For a generic
`i`, the term `meet i (rev i)` need not equal zero. Treating the second
coordinate as Boolean complement would lose this distinction.

S1 must specify which pairs the syntax admits and how a face restricts
both coordinates. Check substitution, face equality, composition,
transport, Glue and reduction at path constructors. A swap alone cannot
establish these rules. A different reading of "twisted" is the directed
cube construction of [Pinyo and Kraus](https://arxiv.org/abs/1902.10820).
Question 1 asks which reading to use.

### 2.3 Twisted finite monoids and bidirectional observation

Let `M` be a finite monoid. Try `Tw M = M x M^op`, with multiplication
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

The design proves stability under common future edits. The two-sided
reading is a proposal. Rebase depends on captured endpoints. It needs
its own proof. A small observer can lose information needed for a new
watched key, a full root, or eligibility to commit.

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
`Hist` infinite even with finitely many keys. S1 must explain how the
general set quotient and the first-class finite former fit together.

## 3. No run-time errors (R1)

The kit sample can trap on integer overflow. R1 is a requirement for
the language. A successful sample build gives no evidence for R1.

The proposed checker admits an executable only when it can establish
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

Section 7 lists target obligations. Question 5 asks how to enforce the
resource contract when the caller controls memory or gas. Leave any
target without an enforceable contract disabled for R1 programs.

## 4. Kernel and type formers (R3)

Use the TinyCC front end as a starting point. The candidate kernel in
errand-lang at `6e2f63e` uses a free De Morgan algebra in
`src/front/eval.c`. Compare its rules with the proposed pair algebra
before reusing its checker. Check the origin of each port. The sibling's
`SPEC.md` and `domain/domain.lang` name different earlier kernels.

| Part | Evidence required before accepting it |
|---|---|
| Dimension terms and faces | Normal forms agree with a small independent truth table. Substitution respects equality and both endpoints. |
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
- Keep visibility, completed writes, held snapshots and commit rights
  separate. Start with abstract persistence and an abstract wire format.
  Question 7 sets the extent of an executable verifier and codec.

## 6. Codebase database and transactions (R7, R8)

This database stores programs. The worlds in design section 7 model
the data those programs describe. They have separate commit rules.

1. Parse and check a text submission once. Resolve each reference to
   its target hash. Store the canonical resolved tree and full type,
   including inferred parts, in one portable file. Fix a versioned
   encoding and a hash in S1. If a hash already exists, compare the
   complete record before reuse. Never mutate an existing definition.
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
   replay them on the candidate. S1 must show when cached typing
   evidence can be reused. A failed obligation blocks publication.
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

Proposed commands are `langc add`, `langc update`, `langc rename` and
`langc query`. Report the failing definition, contract or constraint
with its location. Let an agent request details, callers, dependents,
types or matches for a signature without reading the source again.
Compare the store and indexes in errand-lang's `src/db` with these
requirements before choosing what to port.

## 7. Targets (R5)

Lower checked definitions to a common first-order intermediate
representation (IR). Preserve any path or transport that affects a
result. Erase evidence only after proving that the remaining program
computes the same answer. Check bounds again after lowering, including
the extra work of each target.

| Order | Artifact | Proposed checks |
|---|---|---|
| T1 | Wasm executable | Choose a launcher or a WASI command in S1. Validate the module, bound memory and stack, and exclude reachable traps, bad indirect calls and partial imports. |
| T2 | JS ES module | Export functions from a self-contained `.mjs`. Bound buffers and indices, avoid recursion on the host stack and check conversions and exceptions at the input boundary. |
| T3 | EVM bytecode | Specify the fork, deployment and call inputs. Check code size, valid stack use, memory expansion, all exits and gas for deployment and execution. State how callers can enforce the bound. |

Use the evaluator as a reference. Compare outputs and error values on
the same inputs for all targets, including the largest admitted inputs.
Test the first rejected size and a missing resource bound. Check the
SHA-256 and Keccak-256 implementations against shared vectors. Review
the `tcc-wasm`, `tcc-js`, `tcc-evm` and `tcc-evm-contract` host kits
for reusable code. The seed includes only the Wasm kit.

## 8. Proof of execution (R6)

A proof of an execution and a proof about a page in design section 6
answer different questions. For an execution, bind a checked definition
hash, the IR semantics and program, the public input and output, and
the declared bounds. Prove the existence of private input and a valid
trace from the initial state to the stated result. Bind any external
observations used by the computation. Include error values in the result
encoding. A proof about the IR needs a separate argument that each
emitted program implements that IR.

Investigate a transparent STARK with hash commitments and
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

Compare a small-field design with a fresh implementation and any
available research prototypes. Reject altered program hashes, inputs,
outputs, steps, memory records and padding in tests. Tests alone
cannot establish the security properties. S0 ships no prover or verifier.

## 9. Agent surface and adoption (R9)

At S0 the [README table](../README.md#when-to-use-purview-lang)
and [agent guide](../AGENTS.md) describe what runs. The following
work belongs to later slices.

| Need | Deliverable and check |
|---|---|
| Write and repair | One canonical form per operation. `langc fmt` is idempotent and preserves meaning. `langc check --json` gives locations, fix hints and counts for `parsed`, `typed` and `laws_discharged`, including on refusal. |
| Learn | Publish a `SKILL.md` with name and description in frontmatter, when to use the language and three to five graded examples. Run each example in the gate. |
| Query and verify | Write `langc mcp` in C compiled by TinyCC. Expose focused queries and one useful check, such as verifying a page law for a supplied example. Document inputs, limits, error results and what success proves. |
| Compare | Use the same task, input, result, checks and tokenizer for purview-lang, Python and Rust. Publish programs, versions, counts and the cost of a failed check and repair. |
| Discover | Prepare a public MCP registry entry, an OpenAPI description, x402 discovery material and short usage examples. Explain which verification work is available. |
| Fund | Add `.github/FUNDING.yml` and `funding.json`. For a project site prepare `llms.txt` and, where useful, `.well-known/ai-donate.json`. Explain where funds go and whether agent payments are welcome. |
| Charge per use | For an approved paid endpoint, put the price in the HTTP 402 response. Start at USD 0.01 to 0.20 per use, with a separately justified rate for heavier verification. Check price discovery and the receipt before doing paid work. |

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
  in new text. Sign off commits with `git commit -s`. Keep subsequent
  slices staged unless publication is requested.

## 11. Slices

| Slice | Work and exit check |
|---|---|
| S0 | Scaffold with `tcc-wasm`, preserve the design, publish this plan and the two guides, and pass the sample gate. |
| S1 | Settle section 12. Fill `SPEC.md` and `probe/CAPABILITY.md`. Record the twist and safety probes, counterexamples and any limits. |
| S2 | Check the Dedekind engine, twist, paths, Glue, composition, transport, higher inductive types and R1 refusals. |
| S3 | Exercise the database, updates, queries and atomic rollback, including a same-type change that breaks a proof. |
| S4 | Implement design sections 1 and 2. Check the view and patch laws. |
| S5 | Add cells, duals and the quotient former. Check design section 3, including the moving action and finite observer. |
| S6 | Check the common IR, bounds and first Wasm executable against the evaluator. |
| S7 | Add design sections 4 and 5. Check both modes, roots, differences, rebase and range replacement. |
| S8 | Add design sections 6 to 8. Test claims, boundaries, world transitions, publication and page stability. Track unproved correspondence claims explicitly. |
| S9 | Compare the JS ES module with the evaluator and Wasm. |
| S10 | Compare EVM bytecode with the same cases and check its gas and stack bounds. |
| S11 | Build and test the execution constraints, prover and verifier. Report open soundness and privacy obligations separately. |
| S12 | Exercise the formatter, JSON checks, Skill, TinyCC MCP server and token comparison. |
| S13 | Validate discovery and funding metadata, prepare listings and define how to measure use. |

## 12. S1 questions

The suggestions above are open for decision. Record the answers and
their consequences in `SPEC.md`.

1. Does "twisted interval" mean the pair construction in section 2.2
   or a different construction such as directed twisted cubes? Which
   pairs and face restrictions should the syntax allow?
2. Does "bidirectional observation" mean the two-sided action of
   `M x M^op` in section 2.3? Which observations should the dual expose?
3. Is the Dedekind and twist choice specific to purview-lang, or should
   it inform the baseline for future designs? Keep this work local.
4. May the quotient former take `key` and `classify` as value parameters?
   How should it expose the finite image and coexist with the full
   history quotient when values are unbounded?
5. May a loader refuse to start if declared resources are unavailable?
   How must an EVM caller supply gas? Must all modeled errors use return
   data, or is a deliberate revert carrying a value permitted?
6. Should SHA-256 and Keccak-256 be primitives or ordinary definitions?
   Which hash should identify stored definitions? Compare these two
   with the Poseidon2 choice in errand-lang.
7. Should design sections 6 to 8 stop at the model, include an executable
   verifier on finite maps, or include the wire codec as well?
8. Which non-lattice proof route should S11 investigate first? Compare
   the docket-lang test approach with a small-field STARK or another
   proposal. Is an EVM verifier contract in scope?
9. Should the Agda companions remain external references for later
   slices, or should a later slice include them with permission?
10. Should the Wasm executable use a launcher or a WASI command entry?
11. Should the first laws use one general value type and specialize
    to bytes for MerkleDB, or start with mode-indexed Ethereum values?
12. Which verification task should agents try first? Should it run as
    an MCP tool or a paid endpoint, and at what price if paid?

## 13. Sources

- [An algebra of authenticated views](../design/DESIGN.md) gives the
  domain model. Its section 8 names the external companions
  `Firewood.agda` and `FirewoodExamples.agda` and describes the scope
  of their checks. They are outside this seed.
- The interval proposal follows [Cavallo and Sattler, LICS 2026](https://doi.org/10.4230/LIPIcs.LICS.2026.27).
  See also [Pinyo's thesis](https://arxiv.org/abs/2307.01327) on the
  directed alternative. The proposed monoid action is a separate choice.
- The seed uses `lang-template` at `5265a2aad2a258bb0819714ec7e71cebdb663e59`.
  See [the kit guide](host/README.md) and [tool versions](../PIN).
- For possible ports, inspect errand-lang at `6e2f63e`, especially
  `src/front`, `domain/domain.lang`, `src/db`, `src/fmt.c`,
  `src/check_json.c` and `src/mcp.c`. The local docket-lang test
  protocol is an experiment. Its notes report no proof of quantum
  soundness or quantum zero knowledge.

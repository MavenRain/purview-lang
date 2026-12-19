# purview-lang specification

S1, 2026-12-13 Pacific time. The decisions below define the language to
build. The [status page](docs/STATUS.md) and [measurements](probe/CAPABILITY.md)
describe the code that runs. D1 to D8 below mean sections 1 to 8 of
[An algebra of authenticated views](design/DESIGN.md). R1 to R9 and S0 to
S13 refer to the [plan](docs/PLAN.md).

## 1. Purpose

A program describes a computation on authenticated key-value views,
for example replacing exactly the keys certified by a page and checking
whether the claim survives a rebase. The only domain types and operations
come from D1 to D8. The type theory, codebase store and execution proof
machinery support that vocabulary.

The TinyCC-built compiler must refuse any program that can cause a
run-time error. A successful submission stores the checked definitions
and obligations. Target emission also requires an executable resource
contract and checked lowering. Emit a Wasm executable first, then a JS ES module
and EVM bytecode. Each execution must be provable in zero knowledge
under post-quantum, non-lattice assumptions.

The S2 kernel (`src/kernel/`, `build/langc`) checks the mixed cubical
core, fixed higher inductive types and bounded scalar R1 refusals.
The S1 seed kit
remains isolated under `make kit` (`build/kit/build/langc`), where
unchecked addition still traps. The S3 program database (`src/db/`)
stores checked definitions and replays obligations. S4 adds dependent
case analysis and [a checked guest library](docs/VIEWS.md) for D1, D2
and the two mode families. [S5](docs/CELLS.md) adds free trees and
checks the dual, finite observational quotients and D3 histories.
[S6](docs/TARGETS.md) lowers scalar entries through a common IR to
checked Wasm. [S7](docs/ROOTS.md) checks publication, roots, differences
and complete replacements and adds [bounded byte entries](docs/BYTE-TARGETS.md).
[S8](docs/VERIFICATION.md) checks verified prefixes, [completed
commands](docs/COMMANDS.md) and finite implementation laws, with
[bounded page and trace entries](docs/PAGE-TARGETS.md).
[S9](docs/JS-TARGETS.md) implements the JS ES module for those same
entries. [S10](docs/EVM-TARGETS.md) checks a stateless subset on
the EVM. [S11](docs/EXECUTION.md) tests a proof of one scalar operation.
General execution proofs and authenticated stores remain open.

## 2. Programs

Submit text in dependency order. The kit requires
`def name : TypeExpression := term`. Purview also admits
`def name := term` when inference uniquely determines the full type.
A missing constraint, ambiguous result or unresolved reference refuses
the submission. The canonical printer emits the resolved type. A script
needs no leading size parameter or mode constant. Its entry declares
the public input and result types, resource bounds and any private
inputs. Opening a data instance supplies its checked mode (D4).

The kit refuses program families (`REFUSE_DATA`), axioms
(`REFUSE_AXIOM`), `def rec`, self and forward references
(`REFUSE_REC`), duplicates and protected names (`REFUSE_NAME`).
Its old rule numbers are local to the kit. Keep these restrictions on
user declarations. Allow checked instantiation of signatures and
formers from section 3. No user postulates, arbitrary rewrite rules,
unchecked imports or unchecked target emission. Use structural eliminators or a
checked decreasing measure and prove a finite bound on executable
observations. Unknown evidence or a checker limit is a refusal.

### Checked definitions and updates

The authoritative program is one portable database of immutable
definitions, inferred types and checked evidence. A name is a binding.
A rename leaves records and callers untouched. Resolve each submission
once against a snapshot, replace references by hashes and build a
private candidate. Use [the record format and replay rules](docs/TRANSACTIONS.md).
A body edit creates a new identity. Walk the whole affected graph,
including type and proof dependencies.

- Unchanged resolved type permits rebinding and rehashing unchanged
  dependents without ordinary type checks. Replay their recorded
  conversion obligations against the new bodies.
- A changed type, including an inferred one, requires updates and
  checking throughout the affected dependent closure.
- In both cases check every affected test, contract and proof. Publish
  records, names, evidence and indexes together only against the same
  starting root. Roll back on failure. A reader pins one complete root.
  Report the failing definition, location, constraint and dependencies.
  Serve type, caller, dependent and signature queries from that snapshot.

These rules concern program publication. D7 commands describe a
different database and a failure there can change its world.

## 3. Type formers

The [kit matrix](formers/tcc-wasm.md) describes F1 to F15. Retain
products, sums, options, lists, functions, dependent pairs and checked
universes as foundations. The following changes need their own gates.

| Kit | Purview requirement | Open item |
|---|---|---|
| F5 to F8 support selected containers, bounded unfold and spine folds | Check positive cell signatures, free monads, productive duals and finite observational quotients. Bound folds and demand after lowering. | O2, O3 |
| F9 to F11 include dependent functions and Sigma eta, with residual closure limits | Preserve dependent computation. Refuse a residual value without a total representation. | O1, O3 |
| F12, F13 give `Eq`, transport and congruence | Use computing `Path` and `PathP`, composition, transport, Glue and univalence. Prove eliminator boundaries. | O1 |
| F14 has two noncumulative levels | Check universe levels for signatures, equivalences and their paths. Never assume a universe contains itself. | O1 |
| F15 permits domain declarations only | Support the checked families in sections 4 and 5, including mode-indexed keys and values. | O2, O4 |

Use dimension-preserving maps of directed twisted cubes for computation
and separate Dedekind dimensions for equality paths. No implicit
conversion from an edge to an equality. The [interval rules](docs/INTERVALS.md)
specify terms, restriction, substitution and the S2 proof obligations.
Use local set truncation for `Hist`, local propositional truncation
for command witnesses and no global truncation.

## 4. Structures

Use `map` on cells, edits, finite lists and results, `filter` on
lists for D1 slices and on optional entries as needed. Use
`pure/map/bind` on Option and Result for fallible work and on lists
for finite enumeration. D7 command return and bind are relational.
Fold lists for batches, finite structures for maps, and strictly
smaller subtrees for commitments. Use bounded unfold for enumeration
or a finite prefix of a productive observation. An unending wait is
outside a completed call.

### Finite former

A checked cell signature specifies constructors, arities, boundaries
and any equations. Check positivity, universe levels, boundary
coherence and the induction principle before admitting it. Use a free
cell monad with unit and substitution, and a productive dual with
counit and coextension. Require the unit and associative laws and the
dual laws. S5 admits the [strictly positive tree scheme](docs/INTERVALS.md#free-trees)
`Free C B X` with constructors `leaf` and `fork` and dependent
elimination by `freeInd`. The levels of the shape type, arity family
fibers and leaf type are at most 1. Their maximum is the level of
the tree. A small `CellSig` can present equations by shape paths
with coherent arity transport. Free substitution and dual coextension
are checked for every such signature. The dual answers finite words
of requests. Its depth bound covers advances. R1 also requires bounds
on the actual execution of the entry.

Make the observer, signature and evidence parameters of a first-class
type constructor. An observer may take `key : J -> K` and
`classify : V -> W` as values. Each instantiation must meet three conditions.

1. A relation with equivalence and congruence proofs, or the kernel
   of a checked projection. Require the monad operations, eliminators
   and all declared observations to factor through the relation.
   On the dual check observation, counit and coextension, with
   productivity and a bound on demand at each executable entry.
2. A finite presentation of the reachable classes, with decidable
   equality, coverage and no spurious indices. One implementation is
   a table without duplicate rows, a total class index and a
   representative at each index. Check that indexing a representative
   returns that index and representing an index computed from a value
   returns a related value. Elimination to a representative type
   needs these inverse laws and the appropriate respect proof.
3. A homomorphism into a finite observation monoid or an independent
   finiteness proof. For finite `M`, use `M x M^op` with
   `(a,b)*(c,d) = (a*c,d*b)` and `(a,b).m = a*m*b`. Multiplication
   reads left to right in time. The opposite factor makes the product
   act as the outer action after the inner one. Swapping factors reverses
   products. Compare every allowed `o(a*m*b)` for all earlier and later
   contexts, including each bounded observation of the dual. Identity
   contexts recover the original test. Closure under both contexts
   gives a two-sided congruence. Prove the finite summary suffices for
   the entire permitted observation family.

For D3, lift classification over both options, preserving absence,
deletion and keep. With `n = |J|` and `d = |W|` the upper bounds are
`(1+d)^n` states and `(2+d)^n` edits across the watches. The checked
[injections](lib/d3/bounds.lang) use one coordinate per watch index.
Duplicate watches share a value. Unused classes add no inhabitants. Two watches
of the same key and two classes with only one reachable give 2 states
and 3 patches, below 9 and 16. A preceding put separates keep from
deletion. Never infer a new watched value, full root, rebase outcome
or commit right from this summary.

Full `Hist` (D3) is a separate set quotient. Finite keys allow
enumeration for its inverse. One key with arbitrary byte strings
already allows infinitely many patches. The checked [escape from a
finite table](lib/d3/infinite.lang) proves this for patches and,
given byte-list setness, for histories and lossless observers.
Keep the general proofs
over an inhabited set `V` and add mode-indexed families alongside
them from S4. A family of values depending on a key needs the
corresponding witnesses per key when using reflection.

The [S5 library](docs/CELLS.md#the-finite-former) takes the projection
route. `Observed A o d` is the local set quotient by the projection
kernel with `d : Certified A o`. It needs an exact finite image even
when a finite monoid is available. `FiniteFree S a` also checks
requests and substitution. `FiniteDual S a` uses a carrier closed
under every advance. It requires agreement on replies and successors
and relates equal behaviors. A coextension must be realized in the
target carrier. A `Monitor` pairs exact images for a patch and a
state with proofs for both binary operations. No global truncation,
implicit representative elimination or extra conversion rule follows.

## 5. Core types

These are mathematical definitions and encodings to implement.
A section number in each row gives its design source. A pair of
rows with the same underlying bytes need not have the same mode.

| Source | Type | Meaning and representation |
|---|---|---|
| D1 | `Byte`, `Bytes`, `K` | `Fin 256`, `List Byte`, and a byte string paired with evidence of length at most 1024. Use lexicographic order with proper prefix first. The empty key is legal. Query bounds may be longer. |
| D1 | `Cell V`, `State` | `Option V`, `K -> Cell V`. Finite support follows from finite K. Sparse sorted entries suffice in storage. Absence differs from a read failure. |
| D2 | `Edit V`, `Patch` | `Option (Cell V)`, `K -> Edit V`. Outer absence means keep. An inner absence writes a deletion. |
| D2, D3 | `Op`, `Batch`, `Hist` | Sum of `Put K V`, `Delete K` and `DeleteRange prefix`, list of operations, then the set quotient by equal action on every input. |
| D3 | `J`, `W`, observed state and patch | Watch indices and value classes with finite presentations. Use the reachable images in `J -> Cell W` and `J -> Edit W`. |
| D4 | `Mode`, `Db h`, `Digest`, `Root h` | MerkleDB or Ethereum. Check persisted mode at open and return a dependent pair of mode and instance. Scope handles to an instance. Digest is 32 bytes, root an optional digest with its mode. |
| D4 | `K_h`, `V_h k`, `Payload_h k` | MerkleDB uses K and raw bytes, including the empty value. Ethereum keys are a 32-byte address hash or that hash followed by a 32-byte slot hash. Account values omit derived RLP field 2, counted from zero. Slots retain payloads. Well-formed payload bytes may carry a supplied account root. |
| D4 | `State_h`, `Rows_h`, canonical tree | Dependent functions on keys to optional logical values or optional payloads. Represent a nonempty tree by a common nibble prefix, optional value and ordered nonempty child groups with full paths available. |
| D5, D6 | `Region`, interval, `Agree R x y` | Key predicate, inclusive bounds with optional ends, and a path between the cells at each covered key. Pair lists are strictly ordered, unique and in range. Change lists describe point edits. |
| D6 | `Wire`, `Request_h`, `Answer q` | Abstract frozen witness with nodes, values and digests. A request includes mode and any base. The answer carries the certified bounds when applicable. A claim is a proposition about a target, distinct from witness bytes. |
| D6 | `Context decode h d I w`, `ProposalFrom h c w` | Structural evidence indexed by decoder, mode, digest, request interval and witness. Candidate tied to the same witness and immutable base. |
| D6, D7 | `Result Error A` | Sum of success and error values. Keep `ok none`, missing revision, malformed proof, invalid parent, iterator error and deferred storage failure distinct. |
| D1, D7 | `View`, `Handle`, `RevId`, `PropId` | An immutable view has contents and an instance. Pin it with a handle. Use distinct process-local identities for revisions and proposals. A digest cannot serve as either identity. |
| D7 | `Parent`, `Revision`, `Proposal` | Committed revision ID or pending proposal ID. Revision pairs ID and state. Proposal stores fresh ID, parent, captured base and proposed state. Parent links are acyclic. |
| D7 | `World_h`, `Persistence_h` | Head is last in a nonempty recent list. Keep separate finite maps of digest to revision, digest to archived state and held handle to state, ordered registered proposals and a set of unconsumed rights. Persistence tracks visible sequence, completed frontier, pending work and worker status. |
| D7 | `Cmd_h A` | `World_h -> Result Error A -> World_h -> hProp` on completed calls with set-valued results. |
| D8 | `Rep_h r m`, `RepWorld` | Representation relations. Include point and stream observations of canonical publication, plus identities, rights, availability and persistence for worlds. |

**Probe-forced.** The kit has no program family declarations or
computational paths. Build the dependent families and local truncations
in the checked core. A host `Nat` is a bounded word. Do not impose its
limit on the mathematical list or history laws.

## 6. Core operations

Use `=` for definitions and `~` for a path in the stated type.
Read `p then q` in time order. Use a path of paired observations for
related conclusions with the same inputs and assumptions.
For D1 to D3 fix K and an inhabited set V. Use key equality for
point edits and finite key coverage for realization. Keep the laws
independent of whether a particular full map can be stored. Apply
stream equations only to healthy immutable views at fixed mode with
canonical values and complete successful reads.

### D1 to D3. Lookups, edits and histories

S4 represents a successful Boolean test by a path to `flagYes`.
The bound consumes a list of 1024 bytes, one per input byte. Query
bounds need no such evidence. The library checks that two witnesses
for a successful test agree. It uses `caseInd` for dependent branches
on flags, options and sums. See [its type and computation rules](docs/INTERVALS.md#s4-dependent-case-analysis).

For the mathematical enumeration, `lookupEntries` takes reflexivity
and reflection of byte equality and coverage by the byte alphabet.
`entriesOrder` takes reflexivity and strict order of the alphabet.
`sparseLookup` needs only reflection and coverage of present keys.
The finite alphabet check and the hand argument from word semantics
are separate from these quantified paths. The patch proofs quantify
over arbitrary small value types. They need no chosen value or setness
witness. Reflection of action in D3 uses the inhabited-set model.

[Indexed D3](docs/CELLS.md#histories-for-each-mode) takes successful
logical batches of type `List (Op_h h)`. The probes supply one
logical value per key. Concrete covers and setness follow from
`ByteRefl`, `ByteReflect` and `AlphabetCovers alphabet`. Point
operations compare full keys. Prefixes can be shorter than those
keys. The classifier at a watch can depend on its key. In both
presentations the observed moving action agrees with the projected
patch throughout the interval.

| Source | Operation and type | Rule and required check |
|---|---|---|
| D1 | `empty : State`, `val : State -> K -> Cell V` | All absent, and function application. Use a fallible boundary for physical reads. |
| D1 | `entries : State -> List (K,V)`, `slice : Region -> State -> List (K,V)` | Enumerate increasing present entries, then filter. Complete successful `iter` gives entries, `iter_from l` gives the slice starting at l. Lookup after enumeration recovers the cell. |
| D1 | `ext : ((k : K) -> m k ~ n k) -> m ~ n`, `at` in reverse | Move the interval variable through function application. Check both endpoint reductions and pointwise recovery. |
| D2 | `act : Edit V -> Cell V -> Cell V`, `apply : Patch -> State -> State` | Keep passes through, set overwrites. Apply acts pointwise. |
| D2 | `epsilon : Patch`, `then : Patch -> Patch -> Patch` | Keep everywhere. Use the later edit unless it is keep. Both units, associativity and `(p then q) then p ~ q then p`. Commutation holds exactly when `Compatible` holds at every key, meaning either keeps or both set equal cells. |
| D2 | `atom : Op -> Patch`, `norm : Batch -> Patch`, `run : Batch -> State -> State` | Put and delete touch one key. DeleteRange deletes every key with the prefix, including equality. The empty prefix clears all. Fold edits in order. Check append, `apply (p then q) m ~ apply q (apply p m)` and `apply (norm xs) m ~ run xs m`. |
| D3 | `pack : Batch -> Hist`, `glue : (xs ys : Batch) -> xs approx ys -> pack xs ~ pack ys`, `trunc : (x y : Hist) -> (p q : x ~ y) -> p ~ q` | `xs approx ys` means equal runs on **all** maps. Prove `preserve` from equality of normal forms by fusion. Prove `reflect` back using all-absent and all-present maps with a chosen value. |
| D3 | `normal : Hist -> Patch`, `realize : Patch -> Hist` | Respect pack by norm, glue by reflect and trunc by patch setness. A covering key enumeration can repeat keys. Emit nothing, a delete or a put per edit. Prove section on patches and roundtrip on histories by quotient induction into propositions. |
| D3 | `equiv : Hist ≃ Patch`, `u = ua equiv`, `along z : PathP u z (normal z)` | Use Glue for the type path. `runHist z = apply (normal z)`. Require `actionPath : PathP (i => u i -> State -> State) runHist apply` and `actionPath i (along z i) ~ runHist z` at generic i. Test reflexivity separately. |
| D3 | `view : State -> (J -> Cell W)`, `project : Patch -> (J -> Edit W)` | Restrict and classify. Projection preserves then. Viewing after apply equals applying the projection to the viewed input. Deduce stability under common future successful edits. |

### D4. Publication and roots

- `publish_h : State_h -> Rows_h` and `forget_h : Rows_h -> State_h`
  preserve MerkleDB values byte for byte. For Ethereum puts and range
  pairs, erase the supplied account root. On publication compute
  `slots m a s = m (a ++ s)`, derive the storage root and restore
  field 2 of each present account. Missing accounts remain absent.
  A changed slot may also change published account bytes. A generic
  batch checks the key and prefix bound and rejects an empty Ethereum
  put. Full key and account validation remain necessary.
- For well-formed data, `forget (publish m) ~ m`, hence publishing after
  forgetting is idempotent. Queries outside the mode's key domain
  return absence. Byte-level point and iteration agreement assumes
  canonical stored accounts. A legacy model needs separate raw point
  reads and corrected rows. Partial slot sets can yield different roots.
- `canonical : NonEmptyEntries -> Tree` splits at the longest common
  nibble prefix, keeps a value there and recurses by next nibble.
  `foldMerkleDB : Tree -> Digest` hashes the ordered child count and
  index/hash pairs, value presence and length-delimited value digest,
  then full path bit length and packed path. Use raw values below 32
  bytes and SHA-256 at 32 and above. Use SHA-256 for node preimages.
- `storageRoot` and `MPTroot` map Ethereum slot and account entries to
  digests. Key a slot trie by suffix, use RLP, embed child encodings
  shorter than 32 bytes and use Keccak-256 otherwise. Restore the
  missing nibble of a lone storage child in a combined trie. Supply
  exterior subtree commitments for partial proofs.
- `root_h` maps a state in its domain to `Root h`. Use the MerkleDB
  fold for nonempty MerkleDB and the MPT over published accounts
  for complete nonempty Ethereum. The empty roots are `none` and
  `some (Keccak256 [0x80])` respectively. Keep the two bounded
  hash primitives distinct from the definition hash. Require reference
  definitions, byte vectors and target agreement.
  `root-cong` maps a view path to a root path
  wherever defined. No general inverse exists. Equal-hash shortcuts
  require binding for those commitments.

**S7 evidence.** [The checked laws](docs/ROOTS.md#logical-cells-and-rows)
`erasePublish`, `publishAgain`, `publishedLookup` and `rootCong`
quantify over the codec, storage function or folds they use. Require
the codec law on canonical accounts, well-formed logical fields and
complete enumeration. A root in the Ethereum domain also needs a
parent for every slot. A packet cannot establish that all slots were
supplied. The guest tree and encoding definitions expose the preimages.
Closed paths check examples against `byteRun`. Agreement of the general
definitions with the bounded implementation rests on hand arguments
and finite comparisons. S7 supplies no instance-opening command or
proof verifier.

### D5. Differences and complete replacements

Given decidable cell equality, `delta : State -> State -> Patch`
keeps where `b k ~ t k` and sets `t k` elsewhere. Require reconstruction
and minimality. For any `p` with `apply p b ~ t`, disagreement at k
forces `p k ~ set (t k)`. Use `rebase b t c = apply (delta b t) c`.
At equal endpoints inherit c. At unequal endpoints take t, including
a deletion. A redundant put must leave a concurrent change intact.
Compute Ethereum differences for rebase on logical fields and slots.
Change-proof generation uses published differences.

```text
cut  : Region -> State -> State -> State
mask : Region -> Patch -> Patch
cut R b t k = if R k then t k else b k
mask R p k  = if R k then p k else keep
```

Require inside and outside paths and
`cut S (cut R b t) t ~ cut (R union S) b t` for the same target.
From `Agree R c b` derive `apply (mask R (delta b t)) c ~ cut R c t`.
A complete in-range pair list treats omissions as absence. A change
list treats them as keep. Merging sorted, unique pairs does no
authentication. Cover implies convergence for finitely many certified
pages of one target covering the desired keys.

**S7 evidence.** [The difference laws](lib/d5/difference-laws.lang)
check reconstruction, pointwise minimality and both branches of rebase
for dependent cells. `delta_h` uses logical equality, `publishedDelta`
uses byte equality. `publishedPage` relates an interpreted published
change to its logical result at a matching key given well-formedness
and agreement. `keyInDomain` gives the needed length proof for
every typed key. `installChanges` lifts the result to a state path
with the same source-agreement condition. `insideCut`, `outsideCut`,
`cover` and `fromSource`
give the two paths, union and mask. `finiteCover`, `converge` and
`convergeAll` use a finite list of pages whose representatives agree
with the same target on their own regions. These laws have no packet
or row bound. The [row commands](docs/ROOTS.md#row-interface) take
the certified bounds as input. They cannot extend the caller's proof.

### D6. Finite-map verification

Use an executable verifier over finite maps and explicit witness
structures. Leave wire decoding and persistence abstract. For a
complete canonical target t write `T = publish_h t`. The caller supplies
trusted mode h and digest d. `PrefixOf I R` fixes the same lower bound
and an upper bound no greater than the requested one. `InRange p R`
means keep off R. Require the following claims.

```text
Point  t k x     = T k ~ x                         (Option Bytes)
Range  t I R xs  = PrefixOf I R x (slice R T ~ xs)
Change t I R c p = PrefixOf I R x InRange p R x Agree R (apply p c) t

verify h d q : Wire -> Result Error (Answer q)
Sound_h verify Claim =
  for all t d q w a,
    root_h t ~ some d -> BindingForThisCheck h t q w ->
    verify h d q w ~ ok a -> Claim t q a
```

Binding excludes relevant collisions and ambiguous encodings. Prove
validation, reconstruction and interpretation separately. Preserve
the following distinctions for the generation and verification operations.

- A point proof authenticates an optional value, including exclusion.
  Follow the search path through a diverging terminal when needed.
  Ordinary empty-trie generation returns `ProofError::Empty`.
  `eth_get_proof` is a separate Ethereum export of MPT-RLP nodes for
  hashed keys in supplied slot order. Absent accounts use zero scalars
  and empty hashes. Treat an empty trie as absence and reject other modes.
- For a range prove the bounded left edge even if absent. Anchor at the
  last pair if more remain, otherwise use the requested right bound
  when present. Reject reversed bounds. A nonempty trie can give an
  empty bounded page. Unbounded generation on empty gives
  `RangeProofOnEmptyTrie`. Check mode, order, bounds, both edges,
  values and reconstructed root. The wrapper checks its limit and
  invokes full verification. Replace only the returned inclusive
  `ProvenRange`. A later terminal may justify an open upper edge.
  For `[a,c]` certified through `ab`, preserve b and c.
- For changes resolve end before start. Generate ordered published puts
  and single deletes with target boundaries. Allow an end proof even
  for an unbounded request. Verification needs the current local base
  and end digest. It can proceed without the start revision.

```text
structure (w : Wire) : Result Error (Context h d I w)
candidate (w : Wire) (c : State_h) : Result Error (ProposalFrom c w)
finish (w : Wire) : Context h d I w -> (c : State_h) ->
                    ProposalFrom c w -> Result Error Unit

x = apply (mask R p) c
u = cut R t x
checked-page : Agree R x t -> x ~ cut R c t
Binds u t = (root_h u ~ root_h t -> u ~ t)
verified-cut : Binds u t -> computed ~ root_h u -> computed ~ root_h t ->
               x ~ cut R c t
```

Freeze w across all stages. Check mode, size, order, limits and boundary
consistency. Reject prefix deletes. Coverage may end at a last deletion
proved absent. Pin c when applying point edits. With no boundaries
compare the whole candidate root. Otherwise reconcile paths on a
temporary fork using the target exterior for authentication. The
proposal keeps its local exterior. Here c is the latest committed
base at candidate construction. Never substitute a different snapshot
when finishing the check. Account for external slots and
erase derived fields for logical agreement. Structure alone proves no
agreement, even for an empty list. `InRange` makes masking inert.
A successful check establishes agreement, without asserting minimality. For `verified-cut`, reverse
the reconstruction path and compose it with acceptance. Pair-specific
binding gives `u ~ t`. On R, the inside law identifies u with x, so
`checked-page` applies. An exterior commitment can represent t off R
without the verifier ever receiving the complete t.

Preserve the abstract collector contract. Take at most 65,536 items
and respect a smaller supplied limit. After the first item stop before
crossing 5 MiB encoded. Keep an oversized first item, allowing later
serialization failure. Model a 32-byte header, one zstd frame and a
6 MiB decoded-body cap. Continue at the last key plus byte 0 with the
original end, even if that query exceeds the write bound. An empty
list, missing end proof or reaching the end can indicate completion.
An extra page can establish an empty suffix. Trust change completion
only after root verification. A cursor never expands certified coverage.

**S8 evidence.** [The finite verifier](docs/VERIFICATION.md) checks
these three observations in Purview. Its indexed inputs carry the
mode and caller's commitment. A complete finite witness can supply
the point and range observations. The change check reconstructs on a
fork with an explicit exterior. Each `sound` law uses the binding for
the compared pair. Separate paths derive `PrefixOf`, `InRange`,
`checkedPage`, `verifiedCut` and installation. No term derives
binding from the digest or agreement from structural success alone.
`rangeAnswerLaw` and `changeAnswerLaw` each pair the verifier's
decision and the returned `PageReply` in one path. The reply fixes
the certified interval, the ordered rows or interpreted point edits
and the result of cutting the target into the pinned local map.
Equality reflection, codec laws and D4 domain conditions are premises.
The structure check fixes the decoder used to compare terminal claims.
If two edges name the same key, their reported bytes must agree there.
An edit at either edge key must match absence on delete or the decoded
logical value on put.
`collectionLaw` checks both the ordered split and the stopping rule
for an arbitrary item measure. `keepLarge` covers an oversized first
item with a count slot. `decodedLaw` checks the frame report and
`continuationLaw` preserves the caller's original end.
The [executable cases](docs/PAGE-TARGETS.md) include ordered slot
export, both endpoint lookups, absent edges, continuation, collector
and envelope checks. These are bounded comparisons. The actual wire
decoder, compression and persistence remain abstract.

### D7. Completed commands

`return a` succeeds with a and the same world. For
`bind : Cmd_h A -> (A -> Cmd_h B) -> Cmd_h B`, propositionally
truncate the sum of (1) a successful intermediate value and world
followed by the next command, or (2) the first command's error and
its resulting world propagated unchanged. A failed verification
may have built a proposal. A blocked writer need not have an outcome.

| Operation, with outputs in `Cmd_h` | Successful meaning or decision |
|---|---|
| `root_hash : Cmd_h (Root h)`, `revision : Digest -> Cmd_h View` | Current head root. Committed lookup tries memory index, synthesized Ethereum default empty view, then optional root store. Otherwise `RevisionNotFound`. MerkleDB empty supplies no digest. The dynamic committed adapter maps a miss to `ok none`. |
| `view : Digest -> Cmd_h View`, `p.view : Cmd_h View` | First registered match before committed lookup. A proposal view is a pinned read handle without a commit right. Retention, fresh lookup and held availability differ. |
| `propose : Batch -> Cmd_h Proposal`, `p.propose` of the same type | Capture head or pending parent contents. Allocate a fresh proposal and right without changing the head. |
| `reconstruct : View -> Batch -> Cmd_h View` | Consume an eligible committed or reconstructed base for linear read-only reconstruction. For eligible children, contents equal applying the normalized batch. Two children have the contents of one concatenated batch. No identity or rights follow from this equality. |
| Ordinary and rebasing `commit : Proposal -> Cmd_h Unit` in this model | Consume the handle. Unit observes success only. Read the revision in the successor world. With healthy worker, owned proposal, captured base b, proposed contents t and head (i,c), check parent identity first as below. |
| `update : Batch -> Cmd_h (Root h)` | Propose, read that proposal's root, commit and return the saved root. Can go stale before commit. |
| `close : Cmd_h Unit`, reopen in the same mode | Request latest persistence, join and check worker result. Subject to successful storage and reopening, recover closed contents. Identity may change. |

| Parent at serialized decision | Ordinary | With rebase |
|---|---|---|
| Pending | ParentNotLatest | ParentNotCommitted |
| Committed j different from i | ParentNotLatest | Fresh proposal on i with `rebase b t c` |
| Committed i | t | t |

Returning to the original contents after another revision leaves the
old parent stale. Only after eligibility compare internal optional node
roots. A match reuses the head and its identity. Using that shortcut
as evidence of equal contents requires binding for the compared
commitments. A genuine no-op keeps other proposals on i eligible.
On mismatch schedule persistence and install a fresh revision.
After releasing the head lock, successful cleanup removes the
committed candidate, drops unreferenced proposals and reparents
surviving direct children of that specific candidate even on reuse.
Do not transfer this conclusion to children of a stale original.
A dropped handle can leave a registry entry. Make no fairness promise.

For a verified proposal `cut R b t` and new head d, prove sufficiency
and necessity of stability for preserving the page.

```text
Stable R b t d = for every k, R k = true -> b k ~ t k -> d k ~ t k
Stable R b t d -> rebase b (cut R b t) d ~ cut R d t
Agree R (rebase b (cut R b t) d) t -> Stable R b t d
```

Re-establish agreement or verify again after rebase. A concurrent edit
to a covered key that the page left unchanged can break the claim.
Visibility advances on nontrivial success. Completed writes can skip
intermediate visible revisions. Track pending work, backpressure and
worker failure. Drop alone gives no close guarantee. Recovery after
crash or power loss needs its own assumptions. An iterator may return
a prefix then an error. Only complete successful reads satisfy D1.

**S8 evidence.** The [command model](docs/COMMANDS.md) implements
the truncated result relation, error successors and finite operations.
The world separates registration, rights, the parent token, held
contents and commitment lookup. Eligibility uses identity. Reuse
then compares `NodeRoot h`, including internal absence, with a
separate binding premise for logical equality. Decision and cleanup
are distinct steps, with a ticket for the actual candidate. Checked
paths cover two children, stale undo and update, preservation in
both directions under the stated hypotheses, a lost page, and
successful close and reopen. `restartLaw` checks the entire successor
world, including a fresh local index, cleared process-local state,
archive policy and completed frontier. `restartFailed` keeps the
faulted successor and returns no reopened world.
Tests exercise finite traces with
worker errors, retained handles, partial reads and no completed
outcome for a blocked writer. Freshness, valid histories and healthy
storage are explicit conditions where needed.

### D8. Correspondence

```text
construct-law : Rep_h r m -> valid_h xs -> construct r xs ~ ok r' ->
                Rep_h r' (apply (norm xs) m)
observe-law   : Rep_h r m -> readAll r ~ ok rows -> rootOf r ~ d ->
                Path (Prod (List (Prod Bytes Bytes)) (Root h))
                     (pair rows d) (pair (entries (publish_h m)) (root_h m))
```

For every completed concrete transition from a related world require
a matching result and related successor admitted by `Cmd_h`. A concrete
wire verifier also owes `Sound_h`. The external companions check
algebra under hypotheses. They supply no implementation correspondence.

**S8 evidence.** [D8](docs/COMMANDS.md#what-the-finite-implementation-proves)
represents a finite view by a base and a delayed edit log. Construction
extends the log. Observation has one outer path over the ordered
published rows and public root. The completed transition law relates
each completed finite call to its specification result and a related
successor, including failure worlds. It uses the checked equation
between sequential construction and the normalized patch. Other
world fields share their finite representation. This proves the
statement for that representation. Correspondence for the bounded
C implementation, actual wire proofs, storage and Rust remains open.

## 7. Target and instance encoding

An executable instance binds one checked entry hash, concrete parameter
and result layouts, a versioned first-order intermediate representation
(IR), admitted input lengths and a resource certificate. A mathematical
theorem need not be executable. Preserve paths and transports that
affect results. Erase a type, index, proof or witness only with an
argument that the remaining program has the same results and safety.
Reject leftover higher-order or Kan computations without a checked
lowering.

Use the following common value layout. It is
separate from the D4 commitment bytes, D6 wire and S3 record format.
The [S6 profile](docs/TARGETS.md) implements the scalar subset.
The [S7 profile](docs/BYTE-TARGETS.md) adds one bounded byte list
and an optional byte list result. The [S8 profile](docs/PAGE-TARGETS.md)
uses that layout with separate bounds. More general layouts remain open.

| Value | Canonical entry encoding |
|---|---|
| Finite word or byte | Unsigned big-endian at the declared width, checked against its range. Use 8 bytes for the bounded Nat profile. |
| Digest and bytes | Digest is exactly 32 bytes. Variable bytes have a checked 8-byte length. |
| Product, list and finite map | Fields in order. Prefix a sequence with its 8-byte count. Map keys are sorted and distinct. Validate every element and the total length. |
| Sum, mode, Option and Result | One byte per binary tag in declaration order. None and success use zero. Include the selected payload only. Use nested sums for error codes. |
| Finite class and dependent pair | Checked image index under the bound observer description. Encode the first component then the layout it selects, except erased evidence. |

Require one complete decoding, no surplus bytes, canonical tags,
an explicit result envelope and total rejection of malformed input.
For executable profiles reject out-of-budget data before entry or
return a checked error within the entry's bounds.

**Scalar IR v1.** Bind the current `s8-v6` rules digest, checked definition and type
hashes, entry name, layout, certificate and topologically ordered
instructions. Recompute the canonical artifact from checked source.
Accept at most eight fixed inputs and 256 instructions. `Nat` and
`Fin n` use eight bytes each, `Flag` uses one and `Unit` uses none.
Check the positive bound `n` and the actual index. An `Option Nat`
result uses one tag followed by a word only for some. With the
success byte this gives at most ten result bytes for at most 64
input bytes. [The format and resource formulas](docs/TARGETS.md#identity-and-binary-formats)
fix every field. Retain the S6 bytes under `s5-v4` as a refused vector.

**Scalar Wasm v1.** Require the exact module, including the IR and a
separately checked target budget. Export memory with a fixed single
page and `run(i32) -> i32`. Use input offset 0, output offset 64,
input length as argument and written length as result. Zero means
rejection before any store. Checked arithmetic failure is successful
data, never a zero length. Only a caller satisfying the
[host contract](docs/TARGETS.md#certificate-and-caller-obligations)
may enter. The two execution loops have no dynamic call graph.

**Byte IR v2 and byte Wasm v1.** Accept one direct, fixed-selector
`byteRun` entry. Charge the [whole operation](docs/BYTE-TARGETS.md#r1-charges-for-one-invocation),
including codecs, instruction work, frames, operands and live storage.
Require exact artifact bytes and a checked one-page program. Use
input and output offsets 45,056 and 53,264 with framed limits 8,200
and 9,226 bytes. Check memory, stack, calls and fuel on the supplied
input before admission. Compare the complete result with the native
answer. Run from the same initial state and immutable input. Refuse
any missing reservation. Successful `none` is a data result.

**Page IR v3 and page Wasm.** Admit a direct `pageRun` with one
fixed selector from eleven. Use wire tag 96, IR layout 2, a distinct
one-page implementation and the same outer offsets and lengths.
Charge the [page operation](docs/PAGE-TARGETS.md#r1-charges), both
checked passes, reference answer, comparisons and final copy.
Refuse if even one dynamic allowance is missing. Historical
`s7-v5` IR and modules fail current identity checks.

1. **Wasm.** A checked launcher validates the module and input,
   reserves memory and stack and calls an export with bounded input
   and output buffers. Check every offset, length, indirect call,
   import and exit. No dependence on successful in-call growth.
2. **JS ES module.** Export the same bounded operation from a
   self-contained module. Check representations and conversions,
   preallocate bounded buffers and avoid unbounded host recursion.
   Require enforceable host guarantees for allocation and exceptions.
   S9 [checks the full ES module](docs/JS-TARGETS.md) against the
   selected IR, including exact constants, resolved tables and target
   charges. The launcher runs a private engine during preflight and
   requires its complete answer to match the reference. Only the
   bounded delivery of those bytes is admitted. A raw export or a
   numeric allowance alone supplies no VM resource guarantee.
3. **EVM bytecode.** Start with stateless entries over explicit input
   and output, no ambient storage or uncontrolled external calls.
   Pin a fork and check dispatch, calldata, stack, memory expansion,
   code size, deployment, return data and all gas paths. Require the
   caller to guarantee the certified gas at entry, including forwarding
   costs where applicable. A check that can itself run out of gas is
   insufficient. No deliberate reverts for modeled failures. Keep an
   entry disabled if the caller contract cannot be enforced.
   [S10](docs/EVM-TARGETS.md) implements legacy Cancun bytecode for
   scalar IR v1, byte selectors 0 and 1 and page selectors 8 and 9.
   Bind the exact creation and runtime bytes, including the IR and
   versioned charges. The checked local launcher requires an explicit
   grant, meters the code from PC 0 and compares the complete private
   result with the IR before admitting delivery. Only SHA-256 may
   make a call, to precompile 2 with fixed gas and bounded spans.
   All other byte and page selectors stay at `REFUSE_TARGET`.

A loader may refuse before entry. Once admitted, no allowed execution
can trap, throw, diverge or exhaust a resource. The
[refusal table](probe/CAPABILITY.md#r1-refusal-table) applies at check,
lowering and certification. Prove that each emitted program implements
the IR. [Execution proofs](docs/EXECUTION.md) bind that machine and
its public statement independently of page authentication.

**S11 execution relation.** For the fixed [addition](test/execution/addition.lang)
bind the checked entry, its `Word` dependency, rules, IR, target digests,
charges, request, authority, epoch, observed word, private input commitment
and result. Require the trusted observation to match the public input.
A witness opens the second word and supplies a trace of the fixed plan.
The relation asks whether such an execution exists. Addition yields
`some` with a word or `none` on overflow. Both have success status.
Refusal before entry supplies no result. There is no completed error,
program edit or view transition in this profile.

The [experiment](docs/EXECUTION-ARGUMENT.md) has a fixed proof size
and verifier bounds. It makes no change to `s8-v6`, target admission
or program transactions. Keep the test reader separate from the
compiler. O6 still requires arguments for the concrete protocol.

## 8. Host and target

Use TinyCC and [PIN](PIN). The kit comes from lang-template
`5265a2aad2a258bb0819714ec7e71cebdb663e59`, with the S0 Purview
checkout at `a3988180d451502c5bbe33b0b31c6570b6569b86`. Run
`make check` and the [S1 probes](probe/CAPABILITY.md). The kit
checks, normalizes, lowers and builds one file. It refuses axioms
on input. It has no axiom-listing command. It checks Sigma eta
and indexed Lot, lacks `Path` and can refuse trees or closures
after type checking. The evaluator and Wasm both produce 42 for
`addPrice 19 23` and trap for the maximum word plus one.

For Purview, require complete proof and resource checks on the
resolved program, a check on the lowered IR and an independent
validation of the emitted artifact. Compare valid answers and typed
errors at edge inputs as well as ordinary cases. Gate successful
results separately from expected refusals. Refuse a compilation if
an obligation cannot be established. Matching traps never satisfy R1.
`make check-target` compares source reduction, scalar evaluation,
decoded IR, the TinyCC launcher and an independent Wasmtime instance.
WABT checks emitted files separately. The [hand argument](docs/TARGETS.md#correspondence-and-safety-argument)
and [finite comparisons](docs/VALIDATION.md) have distinct roles.

## 9. Decisions and remaining limits

All Q-S1 decisions were ruled by the user on 2026-12-13 Pacific time.
The [plan](docs/PLAN.md#12-s1-decisions) records the consequences.

| Ruling | Agreed choice |
|---|---|
| Q-S1-1 | Directed twisted cubes via dimension-preserving graph maps, endpoint faces and separate Dedekind equality paths. |
| Q-S1-2 | Two-sided observation via `M x M^op` for both sides, with bounded dual observations. |
| Q-S1-3 | Recommend this choice for future designs subject to review. This change is local. |
| Q-S1-4 | Value parameters and certified reachable classes. Separate full Hist. |
| Q-S1-5 | Allow pre-entry refusal, require caller gas and return errors as data. |
| Q-S1-6 | Checked SHA-256 and Keccak-256 primitives. Poseidon2 definition records. |
| Q-S1-7 | Model and executable finite-map verifier. Abstract wire and persistence. |
| Q-S1-8 | Small-field STARK with FRI, plus EVM verifier feasibility. |
| Q-S1-9 | Keep both Agda companions external. |
| Q-S1-10 | Checked Wasm launcher and export. |
| Q-S1-11 | Start mode-indexed Ethereum types in S4 alongside general proofs. |
| Q-S1-12 | First paid tool checks a page and its coverage for USD 0.01 per call. Design only. |

### Open implementation and proof obligations

- **O1, S2. Probe-forced.** The printed ternary identity counterexample
  rules out using that formula as conversion. S2 keeps vertex
  composition normative, supplies the all-dimensions graph, ternary
  bijection, exact principal face pullback and mixed commutation proof
  in [docs/INTERVALS.md](docs/INTERVALS.md), and checks `hcomp`,
  `transp`, Glue, universes, fixed HITs (`Coeq`, `Trunc`, `SetTrunc`)
  and `actionComputes`/`d3Computes` in `src/kernel/`. Global subject
  reduction, strong normalization, confluence and formal presheaf
  soundness for mixed Kan faces remain unmechanized.
- **O2, S4 and S5.** S4 checks mode-indexed keys, key round trips,
  logical and payload observations and patch laws. S5 checks
  [positive containers and their laws](docs/CELLS.md), productive
  observations, quotient elimination and finite image certificates.
  An instance needs the specified evidence for its actual observer.
  A finite signature alone is insufficient. General recursive
  equations and arbitrary inductive declarations are outside the scheme.
- **O3, S2, S6 to S10. Probe-forced.** Overflow traps only in the
  isolated S1 comparison kit (`make kit`). S2 `build/langc` enforces
  bounded scalar R1 refusals (`REFUSE_TRAP`, checked arithmetic and
  pre-entry validation). S6 checks the same fragment through the IR
  and the Wasm export. Each S6 certificate charges the codecs,
  branches, storage and execution. S7 adds a restricted byte profile
  with separate caller conditions. S8 checks page and command entries
  with the same admission discipline. General recursion, productive reader
  work and richer compound layouts remain open. S9 checks the JS
  boundary and charges execution and delivery for the three profiles.
  S10 checks stack, code, memory, gas and the caller boundary for
  [the Cancun subset](docs/EVM-TARGETS.md). The remaining selectors
  need separate lowerings and bounds.
- **O4, S4 to S8.** [Views and patches](docs/VIEWS.md) records the
  checked D1 and D2 laws, byte premises and finite observations.
  [D3](docs/CELLS.md#full-histories) now checks both directions of
  history equality, realization for a covering enumeration, the
  moving action and finite observers. Both value presentations
  have a checked history quotient and inverse. The full
  quotient uses inhabited set values and explicit byte premises.
  S7 checks the D4 and D5 laws above. S8 checks D6 to D8 for the
  finite witnesses and completed calls above. Binding for the
  particular pair remains a premise. A concrete wire
  implementation, durable storage and Rust correspondence remain
  outside the finite-map deliverable.
- **O5, S3. Probe-forced.** The [transaction implementation](docs/TRANSACTIONS.md)
  records typing premises, compares collisions and checks dependent
  closure. [Tests](docs/VALIDATION.md) cover reader isolation,
  interruption, mixed file modes and portable export. The induction
  assumes faithful recording and sound kernel rules, including S4
  dependent elimination, S5 free induction and S7 and S8 byte operations.
  Replay checks each new conversion under `s8-v6`. Mechanizing this
  correspondence and testing additional hosts remain open.
- **O6, S11.** The [addition experiment](docs/EXECUTION-ARGUMENT.md)
  fixes one checked IR, a public observation, a committed word, an
  optional result and 128 rows. It tests the same complete frames on
  Wasm, JS and EVM and studies a separate Cancun reader. The classical
  word argument and single-view simulation rely on ideal models.
  Quantum soundness and privacy of the concrete transform remain open.
  No production protocol is established.
- **O7, S12 and S13.** For R9 the [S12 tools](docs/AGENT-TOOLS.md)
  work locally. Formatting must preserve parsed declarations and
  inferred versus declared types, pass rechecking and be idempotent.
  A machine check counts parsed and typed user declarations and
  discharged outer laws through the first failure. The TinyCC stdio
  server checks sources, reports direct links and applies the S8
  verifier to finite pages. Only verified coverage permits replacing
  local answers. Unsupported proof formats fail. See the
  [examples](SKILL.md) and [fixed task](docs/TOKEN-COMPARISON.md).
  Discovery and funding fixtures remain for S13.
  No deployment, registry submission, charging or fundraising follows
  from the price decision.

## 10. Milestones

S0 published the seed. S1 on 2026-12-13 Pacific time recorded the
decisions, specification and bounded probes. S2 on 2026-12-13 Pacific
time ported the mixed cubical kernel, fixed HITs, S3 evidence hooks
and bounded scalar R1 refusals (see [docs/VALIDATION.md](docs/VALIDATION.md)
and [docs/INTERVALS.md](docs/INTERVALS.md)). S3 implemented the portable
program database, checked transactions and snapshot queries. S4 adds
view and patch laws and mode-indexed Ethereum types. S5 adds
cell signatures, productive duals, finite quotients and D3. S6 adds
scalar IR v1, the checked Wasm launcher and scalar Wasm v1 (see
[docs/TARGETS.md](docs/TARGETS.md)). S7 adds D4 and D5 publication,
roots, differences, complete range replacement and bounded byte IR v2
and Wasm v1 (see [docs/ROOTS.md](docs/ROOTS.md) and
[docs/BYTE-TARGETS.md](docs/BYTE-TARGETS.md)). S8 adds finite
verification, completed commands, the finite D8 relation and
bounded page IR v3 and Wasm. S9 adds JS ES modules and S10 adds the
offline Cancun subset. S11 tests a bounded STARK with FRI. See
[the slice order](docs/PLAN.md#11-slices) for dependencies.

| Requirement | Basis | Check before claiming support | Slice |
|---|---|---|---|
| R1, total execution | Fixed, Q-S1-5 | Refuse each missing bound or witness. Run accepted limits without traps. | S2, S6 to S10 |
| R2, TinyCC | Fixed | Build locally, check warnings, run the full gate. | S0 onward |
| R3, type theory | Q-S1-1 to 4 | Check mixed substitution and reductions, both observer laws, quotient inverses and counterexamples. | S2, S5 |
| R4, minimal design | Q-S1-6, 7, 9, 11 | Check D1 to D3 with both value presentations, D4 to D5 roots and rebase, D6 to D8 conditional verification and completed commands. | S4, S5, S7, S8 |
| R5, targets | Fixed, Q-S1-5, 10 | Compare encoded outcomes, limits and refusal cases with the evaluator. | S6 to S10 |
| R6, proof of execution | Fixed, Q-S1-8 | Reject altered statements and traces. Review soundness and privacy arguments independently. | S11 |
| R7, immutable records | Q-S1-6 | Compare bytes, hash vectors and rename costs with different caller counts. | S3 |
| R8, transactions | Fixed, Q-S1-6 | Replay old-value conversion, inferred-type change, conflict, interrupted write and reader cases. | S3 |
| R9, agent use | Q-S1-12 | Check formatting, JSON progress, Skill examples, MCP queries, token comparisons, discovery, pricing and funding fixtures. | S12, S13 |

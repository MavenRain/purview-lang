# Program records and transaction checks

Purview S3 stores a checked program in one SQLite database. The unit of
publication is a generation of the whole program. A name selects an active
binding. An immutable record identifies a particular resolved definition.
This is the R7 and R8 store. D7 commands over Firewood worlds have
[separate semantics](../SPEC.md#6-core-operations).

## Record identity

[The rule table](../src/db/record.c) assigns tag 1 to its first row and
increments by one. The tag check and the fixed manifest digest detect
reordering. New incompatible rules, field orders or meanings need a new
profile. All integers are unsigned big-endian. A length or count occupies
eight bytes. A frame is a byte length followed by exactly those bytes.

| Bytes after the common header | Meaning |
|---|---|
| Kind 0, two-byte ID, framed signature | Primitive descriptor for one table row |
| Kind 1, one framed tree | Closed resolved type |
| Kind 2, 32-byte type hash, framed body, annotation count, that many framed annotations | Definition, including inferred types |

The common header is `70 75 72 76 69 65 77 00 01`, one kind byte and
the 32-byte rule-set digest. The digest covers the NUL-terminated string
`purview/rules/1/s8-v6/transparent-all/d6/i32/u01/word64` and every
ID, framed ASCII signature and one-byte arity in order. Negative arities
use the low byte and select the special forms below. This manifest uses
IDs directly, so computing descriptor hashes has no circular dependency.

- Every tree starts with a two-byte tag. A variable has a value, path or
  directed tag and a zero-based de Bruijn index counting all intervening
  binders. A global reference contains only its 32-byte definition hash
  after the tag. Every other tag carries its 32-byte descriptor hash.
- `Type`, word and finite literals, bits, endpoints, directed shape
  sizes, directed face coordinates and the starting endpoint of `hcomp` and
  `transp` carry an eight-byte value. S2 has only finite scalar words.
  There is no representation for arbitrary precision magnitudes here.
- Child counts follow the table. `APP` (2 or 3), `WIT` (1 or 2) and
  `GRAPH` (0 or 1) write an explicit count. Graphs also write source
  and target dimensions, vertex count and one byte per vertex. Check
  the bounds and graph laws before use. Other children follow in kernel
  order. A binder writes domain, two-byte sort and body in the extended
  context. Even an unused slot over `I` or `D n` has the matching sort.
- An annotation frames the local count, two-byte sorts from newest to
  oldest and the inferred type tree in that scope. For a type formation
  input it also carries the reserved two-byte zero marker and the
  unreduced subject tree. This preserves a written lambda domain or
  coequalizer presentation that checking might otherwise replace.
  Types of types are recorded once, without recursive annotation.
- `EV_TYPED` reserves a place on entry and fills it on return. Order is
  preorder of the successful typing derivation, including a written
  signature before its body, proper application prefixes, type lines,
  motives, dimensions and branch judgments in their restricted contexts.
  A saturated primitive is one operation. Its parser spine has no
  intermediate types. Failed inference attempts contribute no entries.
  The body retains implicit arguments and erased fit terms. Types and
  bodies are resolved syntax, with no reduction pass before hashing.

[The wire tests](../test/db/records.c) pin the permutation, manifest,
descriptors and exact bytes for `Nat` and `def price := 19` in all five profiles.

| Rules | Manifest | Definition hash for `def price := 19` |
|---|---|---|
| S3, `s2-v1` | `0aa0db2b6ac772b9b8ae57140064d2231111bdd512b23d28e2e5516338b936a5` | `100a54949ecd6f7dada2152c00b381522d94638bc889cf6ba3003d2dab57cf13` |
| S4, `s4-v2` | `185aaafd9baedec84c358f392ff0359c9f5d9fc9bf52403ee78f168b4e39fec0` | `2cfd1c2550522c67305b639a97f8987d492a660e144bd3a75dbc816d462c39dd` |
| S5, `s5-v4` | `1e5f33ea8eaf2101036b9e86d419be85de67e3dad1a1a4687b741c7da84a0928` | `0229427bfa4bd51900e761c5454dc55d73e3d5bd62d30c6bc731eef196889a63` |
| S7, `s7-v5` | `2bafe3588760b923c4c49903292ada68cb384605628a025fbac981b958c590a8` | `1f6c583fae326c6eb73a6442f802d5bc9005651ea448e36e989bdbe0b18975ee` |
| S8, `s8-v6` | `2db125f81d1cdc3313ff135c7b89780c31598c732e1c640de565a7080a518a00` | `0230516917717d9efd7d80be8b2766a4eb98cf5c229acfa80db09717796f27b7` |

S4 appends `caseInd` after `listInd`. Tag 90 has five children in
order, the domain, motive, left branch, right branch and scrutinee.
Its S4 descriptor hash is
`1760b9fb4d7cbbd449bd0d0d46a86446b92e4bb8908c88076af440c7a7f0cff5`.

S5 appends four fixed-arity nodes. They have no numeric payload,
implicit binder, child count or extra sort byte. All children are
trees. Methods use ordinary lambda binders.

| Wire tag | Name | Children in order |
|---|---|---|
| 91 | `Free` | Shape type, arity family, variable type |
| 92 | `leaf` | Tree type, value |
| 93 | `fork` | Tree type, shape, function of replies |
| 94 | `freeInd` | Tree type, motive, leaf method, fork method, scrutinee |

The explicit tree type in the last three nodes is stored at its
checked `Free` head. The formation annotation retains the written
subject. A different alias can thus change the hash even when both
heads agree. The wire tests pin each descriptor, definition digest,
length, tag and prefix. They also change arities, lengths, descriptors
and scopes, check renaming and reject these frames under S4.
The [library constructions](CELLS.md) have no extra tags.

S6 used S5 records. S7 appends `byteRun` with wire tag 95, two
children in order (selector, input) and no numeric payload. Its
271-byte descriptor has hash
`1b4a999e54b9e902b6edcd0e0df070165d41acc00bb295d33d23951ad4ee40aa`.
For `def digest := byteRun 0 nil` the type record has 194 bytes and
the definition record has 578, with a 110-byte body and three
annotations. The wire test builds both expected frames from fixed
offsets and descriptor hashes and checks every truncated prefix.
The descriptor fixes selector order, row profile and bounds. A change
to its meaning requires a new profile even if its arity stays the same.
The [replay tests](../test/db/replay.c) compare eight more edits with
fresh checking. Concrete reductions and comparisons of stuck calls
can depend on the selector or input. Keep the original conversion
premise and replay it in scope under the proposed definitions.
A `none` result is data. A resource refusal fails that check.
The [target identities](BYTE-TARGETS.md#source-and-records) include
the same rules digest. A store receipt grants no right over a D4 state.

S8 appends [`pageRun`](PAGE-TARGETS.md) at wire tag 96 with the same
child order. Its selector has type `Fin 11`. Its 347-byte descriptor
also identifies the rule for an unavailable parent. Parse the request
without applying it to the current head. The descriptor hash is
`2ee64515fe710784a5b6bb64dad8a9f630242ecfe9873a3f3c6f01d60bdb1ca0`.
The frames for `def digest := pageRun 0 nil` have the same lengths
as for the row call. The definition digest is
`0d823da0513ff1b2d1444ce88876ea47aa0f92f3a0d3395dc97ebc78b4f3b313`.
The tests reconstruct both S8 call frames, check selector domains
and cross-profile refusals, and compare eight further edits with
fresh checking. Stuck calls replay their comparisons too. A
completed D7 command is a value of a finite model. It does not
operate on the program database or change the R7 and R8 protocol.

The frame version, application ID, SQLite schema 1 and `pvtrace1` stay
fixed. The new rule digest changes the record and prelude identities
even for a program using only older primitives. The historical table
prefixes are reconstructed only in the wire tests. The live loader
refuses older profiles with `DB_VERSION`. Preserve the old file, use the old
tool to inspect it and recheck source at a new path. There is no migration.

Changing names, comments or positions preserves identity. Replacing
`19` by `natAdd 10 9 fits` changes it. The bounded scanner checks each
enclosing length, tag, descriptor, variable sort, range and field
order, rejects trailing bytes and needs no term allocation. The active
loader also regenerates the bytes and compares them exactly.

### Poseidon2

[The source pins](../probe/SOURCES.md#program-database-and-tooling)
identify the field and permutation files. S3 uses the BN254 scalar
field, width 3, rate 2, capacity 1, fifth powers, eight full rounds,
56 partial rounds, pinned Grain constants, the external circulant
(2,1,1) and the internal all-ones matrix plus diagonal (1,1,2).
From zero, absorb 1 and the byte count, then big-endian 31-byte
chunks with a zero-padded right edge. Add a zero field element for
an odd final count. Add each pair into lanes 0 and 1 and permute.
Return lane 0 as 32 big-endian bytes. This profile is independent of
D4 and D6 SHA-256 and Keccak-256 and of any eventual execution proof.

S8 speeds up only the field fifth power in this permutation.
The [implementation](../src/db/fr.c) uses base B = 2^29, R = B^9
and the same modulus r. With operands a,b below 2r, each of nine
steps adds a digit of a times b and a multiple q of r, then divides
by B. Take q as the low digit of the sum before cancellation times
2^28 - 1, modulo B. This factor is -1/r modulo B, so division is
exact. The upper columns delay carries. At most 18 products below
B^2 and one carry below 20B sum to less than 2^63 and give the
same carry bound at the next step. The result is (ab + kr)/R with
0 <= k < R, below 2r since 4r < R. The top digit fits and 2r fits
in 256 bits.

The conversion constant is 2^522 modulo r, obtainable by 522
modular doublings. Multiply x by that constant, square twice and
multiply by the original x, each time dividing by R modulo r.
This gives xR, x^2 R, x^4 R and x^5 modulo r. Repack and subtract
r at most once. This is a hand argument. The record tests also
compare 66,552 inputs against the existing multiply and remainder
code, including powers of two and nearby residues. The historical
permutation, record and store checks still apply.

[The insert path](../src/db/store.c) reads an existing key first under
the writer lock. Reuse requires byte equality, identical kind and the
same type link including nullness. Any discrepancy aborts the entire
transaction. Equal records may have different active names and proofs
of origin. Record content is immutable across updates and renames.

## Checked evidence

The embedded [prelude](../kernel/prelude.lang) is checked at library
startup. Each of its definitions gets ordinary type and definition
records. Their hashes in slot order, rule digest and prelude dependency
masks determine the prelude stamp. Its proof steps can be regenerated
from the pinned library. For program bindings, [proof.c](../src/db/proof.c)
persists the steps needed to reuse a derivation without its source.

The v1 evidence header is `pvtrace1`, rule digest, owner hash and four
four-byte fields for owner slot, step count, node count and dependency
count. A postorder node table precedes steps. Node IDs start at one,
zero denotes absence and children point strictly backward. An occurrence
uses a stable slot whose entry in the dependency table includes its
32-byte current hash. This distinguishes two equal aliases. Every step
has a 56-byte fixed part with event, mode, rule, depth, three operands,
span, face masks, dimension counts and local count. Each local adds two
node IDs and a hidden bit stored in a byte. The sorted dependency table
uses four-byte slots and a one-byte mask before each hash. A 32-byte
Poseidon2 checksum covers all preceding bytes.

The writer reuses a scratch array owned by the session's kernel to
translate allocated node IDs into local postorder IDs. It clears the
current range for each proof and grows the capacity geometrically.
The array is absent from the format. Its lifetime ends with the arena.
This bounds index space by the session node count. Keeping a new
session-sized array for every definition exhausted the 256 MiB arena
on the S4 library. [The replay test](../test/db/replay.c) checks the
same trace bytes after unrelated node allocations.

Edges carry independent bits for a direct reference (1), a reference
in saved premises or their contexts (2), a reference unfolded in this
run (4) and an occurrence in the result type (8). Both branches of a
conditional contribute static support. The chosen branch can change, so
replay recomputes the dynamic bit. A read checks the kernel and prelude,
seals, slot and dependency hashes, canonical records, edges and root.
A missing row, stale reference, missing terminal judgment or mismatched
index cannot silently turn into a source recheck.

## When typing evidence survives a body edit

Consider this [transaction](../test/db/start.lang).

```text
def price := 19
def ordinary := natAdd price 23 fits
def law : Path Nat price 19 := refl
```

If `price` becomes `20`, `ordinary` gives 43 and the two endpoints in
`law` no longer convert. Even without a written proof, assigning a
`Fin 19` token to `Fin price` needs a conversion. [The S2
fixture](../test/kernel/support.lang) puts that case first. The S1
[kit equality](../probe/kit/old.lang) and [implicit
conversion](../probe/kit/implicit.lang) are separate comparisons.

[Candidate construction](../src/db/candidate.c) marks the full reverse
closure through all four old edge bits. It schedules submitted syntax
under lexical scope and retained proofs under their old support. It uses
the new dependency order, so new edges cannot read an unbuilt slot.
Missing names, forward references within a submission and cycles
through unchanged bindings fail. New declarations use `add`. An
`update` replaces existing program bindings. Each submitted declaration
goes through `check_declaration` once.

Compare each new result type to the old type with references rebound
to candidate hashes. Compare full bytes and structural shape up to
alpha-renaming, including active slot choices. Changing which of two
currently equal aliases a signature uses affects what a later edit
means. A changed result, written or inferred, requires every old
dependent to be submitted and checked, transitively. Repeat this test
at each hop. For example, changing a selector can change the inferred
result of `first p` from `Nat` to `Flag` under an unchanged type name.
If the projection was omitted, its old product head no longer fits.
If supplied, its new function type triggers the closure rule for its
own callers. Omission at either point blocks the whole transaction.

For retained affected slots, instantiate the old derivation by changing
the hash selected at each stable slot simultaneously. Rebuild canonical
types, bodies and annotations from it, then run [replay.c](../src/db/replay.c).
The proof graph has no source text. It carries the two original operands
of each conversion, their comparison type when present, binder and
dimension context, face assumptions, spans and rule. A head demanded by
typing is preserved as a demand. Nested computation steps are recomputed
from these inputs. Reusing just successful comparisons or their two
old normal forms would lose the dependence on `price`.

### Derivation reuse argument

Assume the starting generation came from this checker, its derivations
are intact, the rule set and transparency are fixed and S2 reduction,
substitution and conversion are sound for the admitted fragment.
For each retained slot, after replacing its references, successful
replay gives the same typing judgment under the replacement, including
its inferred result. The outer induction is over the candidate dependency
order. Earlier slots either have a new checked derivation, satisfy this
claim already or are outside the affected closure and unchanged. The
inner induction is over the original successful typing derivation.
At each node assume the result for every actual premise, including
implicit and erased arguments.

1. **Contexts and variables.** The empty context remains empty. Extend
   a valid prefix by its rebound, already well-formed domain and a fresh
   variable of the same sort. A local lookup still selects the same
   variable and domain. Saved telescopes preserve identity, order,
   hiding and faces. A global lookup uses the earlier slot's new body
   with a checked closed type. `EV_REF` checks structural equality
   (`same_structure`) of the closed types before weakening, running
   `same` only on mismatch to locate the first difference before
   refusing with `DB_TYPE_CHANGE`. A directed context
   need not admit an extra independent block just to make this check.
   Shadowing and spelling cannot capture a substituted global.
2. **Conversion and formation.** `EV_REQUIRE` calls `same` again at
   the recorded type in the restored context. This includes typed eta,
   congruence, transparent unfolding and reduction under binders. A
   rule that inspected a weak head must recover the same structural
   head and children, including unreduced Glue presentations. Literal
   Nat demands are covered by the explicit arithmetic predicates below.
   `EV_UNIVERSE` checks the exact level. Consequently the original
   noncumulative sort, maxima, fibrancy and external-classifier tests
   still hold. A type formation input retains its original subject.
   [Named application comparison](INTERVALS.md#comparing-named-applications)
   runs again on the current bodies. Exact name-to-body matches and
   unfolding named lambdas record `EV_STEP` for the reference.
   This contributes to the dynamic edge mask. A previous fast match
   cannot replace replaying the required comparison.
3. **Pi, Sigma, lambdas and application.** Apply the induction to the
   domain and the codomain or body in the extended telescope. A written
   lambda domain still converts to the required domain. Recover the
   Pi head at every application prefix and the Sigma head at a dependent
   elimination. By structural induction, capture-free opening commutes
   with rebinding closed references. At a variable, substitution selects
   the same argument. At a reference, only its target changes. Under a
   binder, choose a fresh variable and apply the induction to its body.
   The other constructors map over their children. `EV_SUBST` also
   recomputes each top-level opening and compares its result up to
   renaming. Batched beta substitutions inside evaluation are redone by
   the evaluator. Thus inserted domains and instantiated results agree.
4. **Data and eliminators.** `Nat`, `Unit`, `Flag`, words, `unit` and
   bits keep their rules. Formation of `Prod`, `Sum`, `Option`, `Map`,
   `List`, `Fin`, `NonZero` and fit types uses the field, level and
   index premises above. Pair, pack, injections, optional values, nil
   and cons use their checked fields and expected heads. Projections
   use the recovered pair type and, for payload, the reopened second
   field. `flagIf`, `either` and `option` keep the scrutinee, result
   and every branch judgment, including an unselected branch. A
   successful inference fallback retains its successful witness and
   conversions. The rejected speculative attempt is irrelevant to
   existence of that derivation. `listInd` keeps its motive, base,
   step with induction hypothesis and list. Computation on nil or
   cons is redone whenever conversion demands it. For `caseInd`,
   preserve the domain head, the motive in its extended context, both
   branches at the motive's constructor instances and the scrutinee at
   the original domain. The result is the motive at that scrutinee.
   A changed alias can invalidate the head even if the name survives.
   Replay the head demand and all branch conversions, including those
   in a branch that did not compute. Recompute a demanded selection
   from the current scrutinee. On a neutral, compare the motive under
   a fresh variable and both branches at their dependent types.
   For [free trees](INTERVALS.md#free-trees), the three formation
   premises preserve the levels and the family's domain. Positivity
   follows from the fixed rule. The explicit head demand recovers
   the same tree parameters for each constructor or eliminator.
   Check the leaf value at the variable type, the shape at its type
   and the continuation at the instantiated reply domain. The motive
   and both method derivations survive by induction, including the
   hypothesis for each child. Reopening and comparing under the
   instantiated family uses the same substitution and conversion
   premises as above. Replay reduces a demanded constructor case
   again or compares both typed methods on a neutral. The
   [cell replay cases](../test/db/replay.c) change names' bodies,
   arities, values, head selection, neutral and unused methods and
   mixed faces. For each, an independent check tests the outcome
   for an equivalent replacement and a changed number.
5. **Path and directed structure.** Path endpoints, meets and joins,
   directed vertices, maps and graph tables depend on scoped dimension
   variables and fixed finite data. No ordinary global can substitute
   a new face formula. The same dimensions therefore give the same
   normal forms, live cells and mixed restrictions. `EV_THIN` reruns
   independence for a new directed block. `Path` and `PathP` keep the
   checked line, level and endpoint fibers. Path abstraction checks
   its body and both endpoint conversions. `refl` replays constancy of
   the line and agreement of the endpoints. Path application keeps
   the checked path head and substituted fiber. Recomputed comparison
   handles beta, eta and endpoint rules even beneath other binders.
6. **Systems, composition, transport and Glue.** Induct over the arms
   and each live cell of the guard. `EV_FACE` checks the restriction,
   `EV_OVERLAP` compares the new partial values on intersections and
   `EV_FORCE` rechecks forcing. `hcomp` and its reverse check tube
   types and agreement with the cap on each cell. For either direction
   of `transp` replay the line, input fiber and constancy demands.
   Glue formation keeps the level and equivalence over each restricted
   type. Introduction replays exact coverage (`EV_COVER`), forced arms
   and agreement after applying the equivalence. Elimination recovers
   the presentation and checks its argument. Derived `Equiv`, `ua`
   and transport witnesses have the same induction as other checked
   terms. No univalence oracle enters the store.
7. **Fixed higher inductive types.** `Coeq` formation retains both
   types and maps. `classOf` and `link` recover the same presentation
   and the checked point or generating edge. `Trunc` and `SetTrunc`
   retain the fibrant parameter. Point, squash and higher squash
   constructors retain the prescribed endpoints and paths. Each
   eliminator uses the saved motive, point case, required dependent
   coherence with its boundary arguments and scrutinee. Their types
   are constructed from the same earlier terms by opening, application
   and binding. Apply the corresponding induction hypotheses. Use
   the S2 computation rules again for each demanded reduction.
8. **Arithmetic and erasure.** A `Fin` literal must still be strictly
   below the evaluated bound (`EV_INDEX`). `finValue` requires the
   finite head. `EV_FIT` evaluates both current words and checks the
   addition or multiplication bound without overflowing. For `natAdd`
   and `natMul` retain the argument proof and its conversion to the
   actual claim (`EV_ERASE`), even if evaluation omits that proof.
   Saturating subtraction, comparison and checked optional arithmetic
   keep their fixed primitive signatures. Recompute their values inside
   any affected comparison or executable obligation.
9. **Declaration.** Apply the body judgment and, when present, the
   checked signature and conversion to that signature. `EV_DECLARE`
   fixes the conclusion. Conservative comparison of all consumed
   heads and closed reference types prevents a changed projection,
   implicit result or eliminated presentation from silently escaping.
   This establishes the outer induction step. Unchanged dependencies
   inherit the starting judgment. Acyclicity and fixed structural
   eliminators are preserved. No unchecked axiom, recursive declaration
   or general family can enter through the database.

A test or contract is a persistent flag on a closed definition of
`Flag`. Force the result to `flagYes` on every affected publication.
An explicit proof flag requires a path or arithmetic proof, possibly
under function binders. Reuse still needs every proof premise, whether
the proof is flagged or ordinary. No scalar execution certificate
survives a database edit. S2 `certify` remains a separate check of the
actual source and entry. S3 issues no target or resource certificate.

The argument is conditional and by hand. The correspondence between
C events and the rule premises, normalization and general S2 metatheory
are unmechanized. [The S2 limits](INTERVALS.md) still apply. A changed
head can conservatively require resubmission even if some different
derivation exists. This is a sufficient reuse condition, with no claim
of a complete incremental decision procedure. The loader checks local
consistency. Its checksums cannot authenticate a database manufactured
by another party. Use a trusted starting file and verified transfers.

## Publication and recovery

[store.c](../src/db/store.c) uses SQLite application ID `0x50565231`,
schema 1, strict tables, foreign keys, private connections and
`read_uncommitted=OFF`. A new file can have only the schema and a
zero-generation marker after a failed first addition. It has no checked
program yet. The [pinned build](../vendor/sqlite/README.md) is
single-threaded. Use separate processes, or serialize handles in a
process. Writers require WAL with `synchronous=FULL`. Readers open
read-only with `query_only=ON` and pin one read transaction.

1. Load the starting generation and root, check the manifest, namespace
   and evidence, and measure history in the pinned read. Release it and
   construct the candidate privately. This work can fail without a
   publication. No writer lock is held during typing or replay.
2. [Begin an immediate transaction](../src/db/publish.c). Compare both
   root and generation to the start, including when a change and its
   inverse restored the same root. Reject a busy writer, stale comparison
   or reused transaction ID. Insert or match records, write bindings,
   replace evidence and outgoing edges and let SQLite maintain indexes.
   The last changes insert a history receipt and conditionally advance
   the singleton head. Check every required single-row write.
3. A commit publishes the changes together. An older reader keeps the
   old snapshot. A new reader gets one complete version. Errors roll
   back uncommitted changes. If the commit reply is uncertain, close
   and look up the transaction ID on a fresh connection. Success needs
   the intended generation and root. If the process itself stops, query
   the caller-chosen ID before retrying. A history row records a
   generation, root, verb and ID. It does not retain a past namespace.
4. The local consistency root is the prelude stamp XOR one Poseidon2
   digest per program binding. Each digest covers `purview/binding/1`,
   slot, framed name, definition hash, flags, framed source path and
   evidence checksum. This permits a keyed rename to remove the old
   contribution and add the new one. A root can change with metadata
   even when all definition hashes stay fixed. It is unsuitable as a
   cryptographic execution commitment.
5. Rename assumes a checked starting snapshot and uses indexed lookups,
   the selected binding's seal and the generation check. Only the name,
   name index, receipt and head change. No caller row, type, immutable
   record or proof is rewritten. Its work is constant in caller count
   at fixed namespace and definition size. No constant-time claim is
   made about disk latency or growth of the namespace or history.

Use `verify` on a closed transfer. It checks SQLite integrity and foreign
keys, index presence, history shape, all retained records and links,
the active evidence and root, acyclicity, replay and active obligations.
Inactive records retain immutable content, without an active derivation.
`export` checks the pinned snapshot, backs it up to a new exclusive
destination and settles that copy in rollback-journal mode. Copy just
that file. Never copy the main file of a live WAL store alone. The
[publication experiment](../probe/CAPABILITY.md#publication-experiment)
describes the macOS system SQLite failure. [Validation](VALIDATION.md)
separates the pinned result, virtual Linux transfer and remaining limits.

## Diagnostics, queries and limits

A failed replay reports the affected definition, old and candidate
hash, original span, rule, expected and observed terms and a shortest
path over direct reference edges. A breadth-first search starts at
changed submissions, with the changed type as origin for a closure
failure. If needed it follows the broader support graph. An omitted
declaration or an error before record formation has no candidate
hash. The diagnostic says `unavailable`. Long terms have bounded
previews and conversion reports the first difference when available.
Use `query evidence` for the published body, conclusion, source,
counts, conversion rules and face masks. A failed candidate never
replaces the published evidence.

[The command guide](../AGENTS.md) lists all query forms. Active hash
lookup refuses an ambiguous alias. Signature search elaborates one type
against the pinned environment and matches canonical type hashes.
It does not search for all definitionally equivalent presentations.

S3 bounds include 512 bindings including the prelude, 63-byte names,
1023-byte source paths, 1 MiB input per submission, 4096-byte signature
queries, 8192 displayed nodes per tree, 8 MiB per record or trace,
65536 steps and 262144 nodes per proof. History may hold 65536 records
and 64 MiB of record bytes, including current records. Only new content
counts toward these two limits. The kernel uses 4 million fuel units,
depth 384 and a 256 MiB arena per request, plus a separate library arena.
These independent limits may cause an earlier refusal. They are tool
budgets, separate from R1 execution bounds.

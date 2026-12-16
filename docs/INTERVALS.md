# Directed computation and equality paths

Q-S1-1 fixes the two kinds of dimension. S2 implements this mixed
checker in `src/kernel/` (`build/langc`) while keeping the S1 kit
unchanged under `build/kit/build/langc`. The rules below record both
the implemented behavior and the remaining proof obligations.

## Directed contexts

Use the reflexive graphs of [Pinyo and Kraus, definitions 17 to 19
and 26](https://drops.dagstuhl.de/storage/00lipics/lipics-vol175-types2019/LIPIcs.TYPES.2019.5/LIPIcs.TYPES.2019.5.pdf).
Write `T n` for the context of n directed dimensions. Vertices are
bit strings in coordinate order. Besides loops, an edge in coordinate
j changes only that bit. It starts at the parity of the number of
zeros strictly before j. Equivalently, build the next cube by
reversing the zero copy of the previous cube, retaining the one
copy and adding forward edges between corresponding vertices.

Admit a simultaneous substitution from m to n exactly when it is
a graph homomorphism `T m -> T n` and all edges of each source
dimension have the same target dimension. Treat a loop as a distinct
dimension for this test. Use equality on vertices and function
composition. Edges are determined by their ends. Check identity,
composition, weakening and the face operations with this criterion.
Do not assume a Cartesian context. There is no reversal of the
directed one-cube, arbitrary exchange or diagonal. A projection to
the first k coordinates is allowed. Dropping the first coordinate
of a two-cube while keeping the second fails the edge test.

[Pinyo's thesis, chapter 6](https://arxiv.org/pdf/2307.01327)
gives unique Hamiltonian order (6.17), distinguishes the full graph
category from the dimension-preserving one (6.35 to 6.38), and
states uniqueness of a surjection for m at least n and the Reedy
property for the latter (6.39 and 6.40). In the paper, theorems 21,
23 and 27, lemmas 29 to 31 and theorem 33 concern this order,
the face image and factorization. These results do not supply
univalent type theory on the mixed contexts.

### Faces and a candidate compact encoding

A principal face fixes a subset of output coordinates to 0 or 1.
The other positions are free in order. Its inclusion must preserve
edge direction, even if this flips the bit shown in a drawing.
For example the inclusion `0?` sends 0 to 01 and 1 to 00.
Admit bottom, top, endpoint faces, finite intersections and unions.
A face condition includes all restrictions of any map it contains.
Represent it by maximal faces and their downward closure. Intersect
by unifying fixed coordinates and dropping contradictions, then
discard contained faces. Union combines the generators with the same
pruning. The endpoints together omit the generic edge.

Pull back a face condition by precomposition. Test a source face by
whether its composite factors through the target condition. Compare
partial sections after restriction to each common face, using the
actual oriented inclusions. Require agreement as terms in the common
context, including its free dimensions. A vertex comparison alone
does not check dependent terms.

Use a word of n symbols from `0 1 ?` with at most m question marks
as a candidate encoding of a map from m to n. It specifies its
image face. The unused source suffix is forgotten. Pinyo and Kraus
give ternary notation in definition 34 and claim the category
isomorphism in theorem 36. There is a problem with the printed
composition in equation (48), also present in the
[preprint](https://arxiv.org/pdf/1902.10820).

Take the vertex `f = 00 : 0 -> 2` and the identity
`g = ?? : 2 -> 2`. The first output is 0. Counting zeros in the
**composite prefix** now flips the second 0 to 1. The result 01
violates the identity law. Keep this as a negative control. The
normative definition is composition of graph maps.

The following candidate algorithm is local to Purview. For each
fixed bit of g, output it and toggle a pending flip if it is zero.
On each question mark consume the next symbol of f. Flip a fixed
input bit if pending, leave a question mark free, then clear the
pending flip in either case. Start with no flip.

To see the proposed rule on vertices, compare source and output
zero parities just before a free coordinate. A fixed zero in the
output toggles their difference. At a free coordinate the output
bit must be the source bit XOR that difference to preserve edge
orientation. The resulting parities now agree again. Thus only
fixed zeros since the previous free coordinate affect this bit.
For a composite, the parities of the two maps combine by XOR.
Prove that this realizes the unique map of each image, including
degeneracies and word composition for all dimensions, before
using the encoding for conversion. Until then compare graph maps
directly within the checking budget.

## Equality contexts

Use the free bounded distributive lattice on path names. Terms are
names, 0, 1, meet and join. There is no primitive reversal. Normalize
a term to an antichain of finite sets of names. Each set denotes a
meet, the family their join. Zero is the empty family and one is the
family containing the empty set. Join merges families. Meet unions
the sets in each cross pair. Remove duplicates and strict supersets.
For simultaneous substitution evaluate each old clause under the
whole substitution, without substituting into its replacements.

Allow endpoint equations on these terms. To equal 1, every member
of some clause must be 1. To equal 0, each clause must contain a
member equal to 0. This reduces faces to unions of consistent
partial endpoint assignments. Check every common restriction and
keep the remaining names generic. Do not equate the boundary with
the whole interval. Refuse excessive normal forms or face splits
with a source location. Never approximate an equality on overflow.

The proposed mixed context carries one directed shape and a separate
list of path names. Reindex each by its own simultaneous substitution.
Require the two restrictions to commute. Combine directed and equality
faces by products and finite unions. Do not convert an arbitrary
directed edge into a path or transfer path symmetries to the directed
shape. Derive path inversion with checked operations such as filling,
without assuming judgmental involution. `PathP A x y` abstracts a
path variable in a varying family and checks x at 0 and y at 1.
A constant family gives `Path`. Require computation of application,
including endpoints of neutral paths. This mixed rule still needs a model
and a soundness proof.

## What the pair result establishes

[Cavallo and Sattler, theorem 65 and section 7](https://arxiv.org/pdf/2605.15080)
study the product of an interval with its dual. For a self-dual
interval theory, adjoining reversals gives a weak equivalence of
the indicated initial models after restriction to the stated MLTT
fragment with Sigma and identity. Their opaque rules omit strict
computation of filling at individual type formers and of higher
inductive eliminators at path constructors. The theorem does not
transfer strict reductions.

Section 7 constructs strict models separately. Proposition 69 uses
a product interval under the paper's presheaf hypotheses. Theorem 71
uses a semilattice cube base with one connection and product endpoints
`(0,1)`, `(1,0)`. It models reversal. The product lacks the proposed
connection from both meet and join in that base. The presentation of
infinity-groupoids there assumes classical logic. Neither result
proves the selected graph/path interface.

The [comparison](../probe/lattice.c) uses independent positive and
negative coordinates with swapped reversal, meet/join on the first
and join/meet on the second. A generic i has both coordinates true
at one assignment, so `meet i (rev i)` has a nonzero positive
component despite vanishing at both endpoints. This check concerns
only the discarded proposal.

## All-dimensions directed graph proof

The finite checks in `probe/directed.c` and `test/kernel/maps.c` cover
dimensions 0 through 3 exhaustively (126 maps, 4,822 composites,
185,635 associative triples) and check sampled composites up to
`D_MAX = 6`. The following argument holds for all finite dimensions
`m, n >= 0` under `dir_valid` (`src/kernel/dim.c:15-30`):

1. **Affine bit dependence.** By the dimension-preserving condition,
   each source coordinate `j < m` has a constant difference mask
   `diff_j` (either `0` for a loop or `1 << k_j` for one target bit
   `k_j < n`) with `f(x xor e_j) = f(x) xor diff_j` for all vertices
   `x` of `T m`.
2. **Injectivity on non-degenerate coordinates.** Suppose `j1 < j2`
   both had `diff_{j1} = diff_{j2} = 1 << k`. Comparing `x` with
   `x' = x xor e_{j2}` leaves bits `<= j1` fixed, so
   `start(x', j1) = start(x, j1)`. In the target,
   `f(x') = f(x) xor e_k` flips bit `k` while leaving bits `< k`
   fixed, flipping `start(f(x), k)`. Contradiction.
3. **Order preservation.** Suppose `j1 < j2` had `k_{j2} < k_{j1}`.
   Comparing `x` with `x' = x xor e_{j2}` preserves `start(x, j1)`,
   while `f(x') = f(x) xor e_{k_{j2}}` flips a bit strictly before
   `k_{j1}`, flipping `start(f(x), k_{j1})`. Contradiction. Thus
   `k_{j1} < k_{j2}`.
4. **Degenerate suffix.** Suppose `j1 < j2` had `diff_{j1} = 0` and
   `diff_{j2} = 1 << k`. Comparing `x` with `x' = x xor e_{j1}` flips
   the zero-prefix parity before `j2`, flipping `start(x, j2)`, while
   `f(x') = f(x)` leaves `start(f(x), k)` unchanged. Contradiction.
   Hence the non-degenerate coordinates form an initial prefix
   `0, ..., r - 1` (`r <= min(m, n)`), mapped strictly monotonically to
   `k_0 < ... < k_{r-1}`, and coordinates `r, ..., m - 1` are constant.
5. **Unique XOR shift and word bijection.** At each free target bit
   `k_j`, `start(x, j) = start(f(x), k_j)` forces
   `f(x)_{k_j} = x_j xor parity(fixed zeros in target strictly between k_{j-1} and k_j)`
   by induction on `j = 0, ..., r - 1`. Therefore `dir_word`
   (`src/kernel/dim.c:42-65`) is a bijection between ternary words of
   length `n` with at most `m` question marks and all dimension-preserving
   graph maps `T m -> T n`. The local word composition rule in this
   document agrees with vertex composition `dir_after` for all
   `m, n, p >= 0`. The kernel keeps direct vertex composition (`dir_after`)
   and vertex equality (`dir_equal`) normative up to `D_MAX = 6`, and
   `test/kernel/maps.c` cross-checks the local word rule on all 4,822
   composites in dimensions 0 to 3 plus 30 sampled composites in
   dimensions 4 to 6.
6. **Exact principal face pullback and mixed commutation.** Because
   every target bit `f(x)_k` is either constant or `x_j xor c_j` for a
   unique `j < r`, the inverse image of any principal directed face
   under `f` is either empty (a fixed bit contradicts the face) or a
   single principal subcube fixing `x_j = b_{k_j} xor c_j` for each
   constrained `k_j`. Thus `pull_dir` (`src/kernel/dim.c:176-192`) is
   exact and functorial for all `m, n >= 0`. Because directed bits
   (`P_MAX..P_MAX+D_MAX-1`) and Dedekind path bits (`0..P_MAX-1`) occupy
   disjoint coordinates of each `Cell`, `cover_pull`
   (`src/kernel/dim.c:194-216`) preserves antichain normal forms,
   commutes directed pullback with path substitution, and is functorial
   under mixed substitution composition.

## S2 computation rules and proof obligations

The S2 kernel keeps opaque Kan rules (as in Cavallo and Sattler
Theorem 65) strictly separate from strict semantic models (Section 7).
Every judgmental reduction cites an explicit rule in `src/kernel/` or
a checked guest definition in `kernel/prelude.lang`:

| Behavior | Computes by `refl` or needs proof | Governing rule and S2 fixture |
|---|---|---|
| Lambda, pair, Sigma, `flagIf`, `either`, `option`, `listInd`, `finValue`, literal arithmetic | Computes by `refl` | `arithmetic`, `beta` and `step` in [eval.c](../src/kernel/eval.c), `test/kernel/{foundations,words,view}.lang` |
| Eta for Pi, Sigma, Prod, Path, Glue, plus typed congruence through constructors, eliminators and reductions | Computes by `refl` | `under` and `compare` in [eval.c](../src/kernel/eval.c), `src/kernel/kan.c:147-163`, `src/kernel/hit.c:158-183`, `test/kernel/{eta-type,eta-cong,eta-neutral}.lang`, `test/kernel/congruence.cases` |
| Dedekind antichains, path application beta and endpoint/face evaluation (`p @ i0`, `p @ i1`) | Computes by `refl` | `src/kernel/dim.c:92-171`, `path_nf`, `path_end` and `step` in [eval.c](../src/kernel/eval.c), `test/kernel/paths.lang` |
| Directed graph composition, oriented face pullback and mixed reindexing | Computes by `refl` | `src/kernel/dim.c:15-90,176-216`, `dir_nf_in` and `same_map` in [eval.c](../src/kernel/eval.c), `src/kernel/kan.c:9-44`, `test/kernel/{mixed,twisted,substitute,directed-schema}.lang` |
| `hcomp` / `hcompBack` on a forced face | Computes by `refl` | `src/kernel/kan.c:181-184` (CHM homogeneous boundary); `test/kernel/{kan,twisted}.lang` |
| `hcomp` off-face (no regularity shortcut) | Opaque (stays neutral) | No regularity rule; `test/kernel/action.lang:42-51` (`adjust`) |
| `transp` / `transpBack` on forced constancy face or constant discrete family (`Nat`, `Unit`, `Flag`, `Fin`, `NonZero`, `AddFits`, `MulFits`) | Computes by `refl` | `src/kernel/kan.c:185-197`; `test/kernel/kan.lang:29-33`, `test/kernel/schema-transp.lang` |
| `transp` along non-discrete, varying indexed or `ua` lines | Opaque; requires proof | Negative controls: `test/kernel/{bad-discrete,vary-fin,vary-map,vary-nonzero,vary-add,vary-mul,bad-ua-refl}.lang` |
| `Glue` / `glue` / `unglue` on forced face, and off-face `unglue (glue g sys b) --> b` | Computes by `refl` | `src/kernel/kan.c:169-180` (CCHM Fig. 4); `test/kernel/glue.lang` |
| Transport along `ua` (`uaBeta`, `uaBeta1`) and univalence contraction | Proved in guest/prelude (NOT `refl`) | Checked definitions in `kernel/prelude.lang:22-25,41-44` via `kan.c:186`; `test/kernel/{ua,univalence,univalence1}.lang`; negative controls `bad-ua-refl.lang`, `bad-contraction.lang` |
| Path inversion (`pathBack` / `reverse`) | Proved via `hcomp` (no interval reversal) | `test/kernel/kan.lang:13-18`, `test/kernel/action.lang:25-27` |
| `coeqInd`, `truncInd`, `setInd` on point, path and square constructors | Computes by `refl` | `src/kernel/hit.c:119-156`; `test/kernel/{coeq,prop,set}.lang` |
| `coeqInd`, `truncInd`, `setInd` on neutral or unforced Kan terms | Opaque (stays neutral) | `src/kernel/hit.c:126,138,140`; negative controls `bad-{coeq-distinct,prop,set-local}.lang` |
| D1 `ext`, `at`, `atExt`, `extAt` on `Map Key Bytes` | Computes by `refl` | Path beta/eta and function beta/eta; `test/kernel/view.lang:2-13,32-37` |
| D3 `ends`, `actionComputes` and `d3Computes` at generic `i : I` | Computes by `refl` | Matches `Firewood.agda:357-358` via lambda/path beta and `witness (pack f _) --> f` in [eval.c](../src/kernel/eval.c) (`step`), and `unglue (glue ...) --> b` (`kan.c:179`). See `test/kernel/action.lang:10-21,67-78` and negative control `bad-action.lang` |

## S4 dependent case analysis

`caseInd T P l r s` checks a fibrant domain with one of the heads
below, a fibrant family `P` over that domain and a scrutinee `s : T`.
The result has type `P s`. Both branches are checked.

| Domain | Type of `l` | Type of `r` | Selection |
|---|---|---|---|
| `Flag` | `P flagYes` | `P flagNo` | Yes selects `l`, no selects `r`. |
| `Option A` | `P none` | `(a : A) -> P (some a)` | None selects `l`, some selects `r a`. |
| `Sum A B` | `(a : A) -> P (inl a)` | `(b : B) -> P (inr b)` | Injections select `l a` and `r b`. |

Substitution into the selected branch gives the stated result type.
On a neutral scrutinee, compare the two motives under a fresh variable
and compare both pairs of branches at the corresponding constructor
types. The checker and conversion share `case_branch`. Existing
`flagIf`, `option` and `either` keep their fixed result rules. The
left unit on an unknown edit in [patch.lang](../lib/patch.lang) needs a
result type that mentions the edit in each branch.

No new interval equations or Kan computation rules follow. All the
paths in [the S4 library](VIEWS.md) use equality dimensions. The
scalar machine refuses a demanded `caseInd` with `REFUSE_DEMAND`.
See [induction cases](../test/s4/induction.cases) and the
[record and replay account](TRANSACTIONS.md#record-identity).

## Free trees

S5 adds one strictly positive inductive scheme. The
[library](CELLS.md) builds signatures, the dual and both finite
constructions from ordinary terms. No new judgment for paths or
directed maps is involved.

Let `C : Type c`, `B : C -> Type b` and `X : Type x`, with all
three levels 0 or 1. Form `T = Free C B X` in the maximum level.
All parameters must already be formed. In particular `T` cannot
occur in its own arity. The only recursive field has fixed form
`B a -> T`, strictly positive in `T`. There is no unchecked
constructor syntax, recursion annotation or forward reference.

| Term | Checked premises in addition to T | Result |
|---|---|---|
| `leaf T y` | `y : X` | `T` |
| `fork T a f` | `a : C`, `f : B a -> T` | `T` |
| `freeInd T P l n t` | Fibrant family `P` on `T`, both methods below, `t : T` | `P t` |

The types of the methods use the actual constructor arguments.

```text
l : (y : X) -> P (leaf T y)
n : (a : C) -> (f : B a -> T) -> ((v : B a) -> P (f v)) -> P (fork T a f)
```

The eliminator sends a leaf to `l y` and a fork to
`n a f (fun v => freeInd T P l n (f v))`. The latter call is on
the immediate subtree selected by a fresh `v`. Substituting the
constructor into the motive gives exactly the respective method
result. These are structural computation rules. A neutral tree
leaves a neutral eliminator.

The explicit tree parameter is checked as a type and stored at
its `Free` head in the constructor and eliminator. None of the four
nodes binds a variable. Ordinary simultaneous substitution and face
restriction traverse the children, including the typed applications.
The fresh lambda and its Pi type use the usual binder machinery.
Consequently restricting a redex first restricts its parameters and
the methods, and the two displayed reductions still use those
restricted arguments. A restriction can also expose a constructor.
There is no new transport through a neutral Kan term.

Conversion compares the shape type, arity family under a fresh shape,
and variable type. It compares the leaf value at `X`, the fork shape
at `C` and its children at the instantiated function type. For a
neutral eliminator, compare tree types, motives, both methods at
the types above, and scrutinees. The checker and conversion share
`free_branch`. [Raw tests](../test/s5/raw/tree.lang) include higher
levels, dependent arities, eta, neutral methods and a mixed face.
The [controls](../test/s5/trees.cases) include recursion, negative
positions, wrong levels, wrong children and incompatible caps.

## Bounded bytes

S7 adds `byteRun : Fin 17 -> List (Fin 256) -> Option (List (Fin 256))`.
Check both arguments. The operation binds nothing. The selector
must reduce to a literal before reduction demands list cells and
byte literals from the left. A neutral demand leaves the call stuck.
After 8,192 bytes another cons gives `none` without forcing that
head or tail. Nil finishes the input. The [bounded operation](ROOTS.md#row-interface)
then gives `none` or a list of finite literals under `some`.
The output has at most 9,216 bytes. Compare neutral calls at the two
argument types. The [record format](TRANSACTIONS.md#record-identity)
stores the unreduced children.

Substitution and face restriction visit both children. They preserve
the literals and list constructors already inspected. A completed
reduction depends only on those observations, including the extra
cons in an overlong input. Restriction can expose a redex that was
stuck. This argument assumes the deterministic bounded C operation
and the existing conversion rules. No rule reflects a digest equality
into a view path or a directed edge into equality. Source checking
fuel and arena limits are separate from [R1](BYTE-TARGETS.md).

S8 adds `pageRun : Fin 11 -> List (Fin 256) -> Option (List (Fin 256))`
at a distinct head. The same argument order, stuck cases, input
and output limits, substitution argument and refusal rules apply.
The selector domain is smaller, so a `byteRun` selector cannot be
substituted freely. See [checking and artifact identity](PAGE-TARGETS.md#checking-and-artifact-identity)
for the fuel charge and profile. The finite laws use ordinary paths
with premises. There is no elimination from a command step to a path.

## Comparing named applications

Unfolding a shared family on both sides can duplicate a large
argument. [Conversion](../src/kernel/eval.c) first tries congruence
on two typed application spines with the same global head. The
shortcut uses structural equality, a name against its exact body
and bounded beta steps headed by named lambdas. Comparing applications
requires agreement of the functions, their argument domains and
the arguments. A definition step uses transparency. A beta step
uses simultaneous substitution as in ordinary head reduction.
Both record their reductions for replay.

Each spine inspection stops at `MAX_ARGS`, and the attempt has
`2 * MAX_ARGS` nontrivial comparisons. On a miss, use the ordinary
comparison of the original terms. The attempt never evaluates a
discarded arithmetic primitive just to compare the arguments of
a constant family. See [conversion cases](../test/s5/raw/conversion.lang)
and [replay](TRANSACTIONS.md#derivation-reuse-argument).

## S2 acceptance conditions and remaining proof gaps

1. **Context, substitution, faces and conversion.** Satisfied for the
   S2 kernel by the all-dimensions graph/pullback proof above, the
   explicit capture-avoiding simultaneous substitution in
   `src/kernel/core.c:118-177`, independent directed block thinning in
   `src/kernel/core.c:254-303`, bounded conversion with fuel/depth/cover
   limits (`src/kernel/eval.c`, `dim.h`), `test/kernel/maps.c` (126
   maps, 4,822 composites, 185,635 triples, 160,000 path substitutions,
   9,720 mixed cases, 114,048 forcing checks, 30 dim 4-6 word checks,
   324 mixed functoriality checks) and CLI fixtures
   (`maps`, `substitute`, `thinning`, `congruence`, `core`, `elab`).
   *Remaining gap:* global subject reduction, strong normalization and
   confluence of the full mixed cubical core are argued informally and
   tested on bounded suites, not yet mechanized in an external proof
   assistant.
2. **`hcomp` and `transp`.** Checked by `face_term`, `check_arm`,
   `system_term` and `kan` in [check.c](../src/kernel/check.c)
   and `src/kernel/kan.c:168-197`. Verified by `test/kernel/kan.cases`
   (13 cases including `bad-cap`, `bad-overlap`, `bad-mixed-overlap`,
   `bad-transport`, `bad-transp-face`, `bad-discrete` and all five
   `vary-*` nonconstant indexed families) plus `schema-transp.lang`.
   *Remaining gap:* formal presheaf soundness of mixed directed/path
   faces in Kan operations remains a metatheoretic obligation.
3. **Universes, `Glue`, `ua`, univalence and D1.** Noncumulative
   `Type 0`, `Type 1` plus internal top/external classifiers checked in
   [check.c](../src/kernel/check.c) by `fibrant`, `domain`, `operation`,
   `elaborate` and `typed_mode`. Verified by
   `glue.cases` (12 cases), `univalence.cases` (3 cases, including full
   CCHM Corollary 10 contractions at `Type 0` and `Type 1`),
   `inference.cases` (13 cases) and `view.cases` (6 cases for D1 `ext`,
   `at`, `atExt`, `extAt` and `List (Fin 256)` length `<= 1024`).
4. **Local truncation and higher induction.** Checked for `Coeq`,
   `Trunc` and `SetTrunc` in `src/kernel/hit.c` and verified by
   `coeq.cases` (6 cases), `prop.cases` (4 cases) and `set.cases`
   (6 cases), including missing coherence, boundary mismatches and
   non-global UIP controls. [S5](CELLS.md) adds dependent containers,
   shape equations, productive duals and finite observed quotients.
   Arbitrary new higher inductive declarations remain outside this scheme.
5. **D3 equivalence and `action-computes`.** `test/kernel/action.lang`
   constructs `change` from `section`, `roundtrip` and `patchSet`
   without interval reversal or `hcomp` regularity, checks both
   endpoints (`ends`), and proves both `actionComputes` and
   `d3Computes` at generic `i : I` by `refl` (matching
   `Firewood.agda:357-358`). `bad-action.lang` confirms a mismatched
   argument fails with `TYPE_REFL`. [Full histories](CELLS.md#full-histories)
   now construct the inverse laws for D3 and specialize the moving
   action to the actual batch quotient.

See the [finite checks](../probe/CAPABILITY.md#independent-models),
[validation](VALIDATION.md) and [S3 reuse argument](TRANSACTIONS.md#derivation-reuse-argument).

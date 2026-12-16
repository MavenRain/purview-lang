# Cells, histories and finite observations

A batch that keeps a key and one that deletes it agree on a blank
map. Put a value there first and they disagree. Design section 3 uses
this distinction twice. It determines equality in the full history
type. It also explains why a finite summary of edits must work in
earlier as well as later contexts.

## Try it

From the repository root, use the TinyCC build and the three S5
bundles. Each bundle is a single Purview source in dependency order.

```text
make build build/cells.lang build/history.lang build/indexed.lang
build/langc check build/cells.lang
build/langc check build/history.lang
build/langc check build/indexed.lang
build/langc evidence build/history.lang actionComputes
build/langc evidence build/indexed.lang actionComputes_h
build/langc eval build/cells.lang invert 0
build/langc eval build/history.lang presenceEntry 1 0 1
```

The last two commands give `ok 1` and `ok 0`. The second applies
a deletion to a present cell. The three inputs are the write bit,
the new presence bit and the old presence bit. `make check-cells`
runs the positive and negative [CLI cases](../test/s5/).
`make check-cells-db` checks storage, refused edits, reuse, reopen
and fresh comparison. See [validation](VALIDATION.md).

Use a separate new database for each bundle. They share names.
The [Makefile](../Makefile) specifies the exact source order.
`cells` loads the finite construction and cell examples, `history`
loads just the S4 dependencies for the general D3 proofs and
observations, and `indexed` extends the complete S4 library with
histories and observers for the two modes. The compiler still
allows 512 definitions including the 11 in the prelude.
It also limits the work and space of a check.
Spare slots alone do not guarantee a successful check.

## Checked signatures

A [CellSig](../lib/cells/cells.lang) is a pair of a small type
`Shape S` of requests and a family `Pos S c` of possible replies.
A fork with shape `c` has one child for each reply. This is a
dependent container. It can have nullary shapes, varying arities and
paths between shapes. The full signature lives in `Type 1`.

`present` takes point constructors, equation generators, two endpoint
maps and the arity family on the points. It forms the shape type
by `Coeq`. Every equation needs a path between the endpoint arities.
`coeqInd` checks those endpoints and extends the arities over the
shape type. `arityPath` checks the result at every interval position.
`requestPath` needs a dependent path of continuations. The induction
step sees the entire moving constructor (`cellEdge`), and the answer
and successor move together on the dual side (`dualEdge`).

For example, [turnSig](../lib/cells/turn.lang) has two points. The
arity at either point is `Flag`. The path uses univalence for the
equivalence that exchanges the two flags. The continuation on the
first side has its inputs flipped. `turnReply` checks that responding
to the second point flips the response to the first. Equating the
branches without that transport fails. Equations here are paths in
an already checked shape type. The language has no declaration of
arbitrary recursive equations or user-supplied conversion rules.

The [kernel rule](INTERVALS.md#free-trees) admits just the positive
shape of recursion in `Free C B X`. `FreeCells S X` uses its small
instance. `pureCell` inserts a variable and `request` builds a fork.
`cellInd` gives a dependent induction hypothesis for each child,
even when the branch type depends on the request. The library defines
[substitution](../lib/cells/substitution.lang) by this eliminator.
`subRequest`, `leftUnit`, `rightUnit` and `subAssoc` check computation
and the monad laws for arbitrary handlers and trees.

## Productive dual

[Dual S X](../lib/cells/dual.lang) assigns a reply to each finite
word of requests. A reply contains a label of type `X` and an answer
of type `Pos S c` for every current request `c`. The empty word gives
the counit and current answers. Prepending `c` to the word selects
the successor. `unfoldDual` walks a state machine by structural
recursion on that word. `unfoldStep` checks the head and transition.
`unfoldUnique` proves by induction that matching these equations
determines all the replies. No recursive value must be evaluated
to reveal the first node.

[Coextension](../lib/cells/coextension.lang) changes a node's label
by applying a function to the dual rooted there. The answers remain
available. `coCounit`, `coUnit`, `coAssoc` and `coStep` check the two
counits, associativity and agreement with one step. The free and dual
structures interact in [play](../lib/cells/interact.lang). A request
takes the current reply, follows that branch and advances the dual.
`playRoute` identifies the residual dual by its finite word. `playSub`
and `playCo` check substitution and coextension during play.

### Demand and execution

[Demand S fuel](../lib/cells/demand.lang) pairs a word with a proof
that it fits a list of unit tokens. Each advance uses one token.
Reading the current node uses none. [driveLaw](../lib/cells/drive.lang)
proves that a walk with insufficient fuel returns `none` and that a
fitting walk returns its destination. `receiveBounded` identifies
the reply with that of the unfolded dual. `allWords` constructs
a budget for each word, so agreement at every bounded query implies
agreement of the entire dual.

[withinBudget](../lib/cells/window.lang) hands the label function
only a reader for fitting suffixes. `joinDemand` proves that a prefix
and such a suffix fit the concatenated budgets. `coBounded` shows
how to answer the coextended query with that depth. This bounds
how far the reader can look. It gives no bound on how often a
function calls it, other work, allocation or stack use.

The [scalar profile](STATUS.md#what-works) remains in force. [tickEntry](../lib/cells/tick-entry.lang)
equates a one-step dual query and a free request with `invert`.
[Presence](../lib/d3/presence-entry.lang) has a scalar implementation
and a proof for every combination of input bits. The evaluator and
[S6 Wasm launcher](TARGETS.md) can run these scalar implementations.
The comparison includes both inputs of `invert` and all eight of
`presenceEntry`. Trying to certify the general
term `oneAdvance` returns `REFUSE_DEMAND`. No residual tree, recursive
walk or unconstrained observation gains executable status from a law.

## The finite former

[Observer A](../lib/finite/observer.lang) carries a summary type,
a projection from `A`, a type of class indices and an indexed family
of tests. A test can choose its answer type. `Certified A o` requires
the summary to be a set, an exact image and a proof for each test
that related inputs give equal answers. The relation is the kernel
of the projection, so paths supply reflexivity, symmetry and
transitivity. The projection may distinguish more than a particular
test. The library never assumes that every test distinguishes all
classes.

1. [Finite J](../lib/finite/finite.lang) supplies equality with a
   reflexivity proof and a proof that success gives a path. Transport
   gives the converse. A list must cover every index and each head
   must be absent from its tail. [decisionSet](../lib/finite/sets.lang)
   proves setness. `twoFlags` and `threeEdits` are checked tables.
2. [Image](../lib/finite/image.lang) requires a total index and a
   representative for each index. `classSound` respects the kernel.
   `ixRep` rules out spurious indices. `repIx` says the original
   observation survives the return trip. `classComplete` recovers
   the kernel from equality of indices. `codeDecode`, `decodeCode`
   and `imageEquiv` identify the quotient with this exact table.
3. `Observed A o evidence` forms a [local set quotient](../lib/finite/quotient.lang)
   using `SetTrunc` of a `Coeq` on related pairs. `record` introduces
   a class. `observeElim` requires setness of the target and a proof
   of respect. `readAt` discharges both from the certificate.
   `readSummary` witnesses reflection of equality. `choose` goes via
   the index and its representative. `canonical` gives relatedness
   on original inputs, and `recordChoose` recovers every quotient
   point. A caller may compute on the chosen representative but needs
   a separate respect proof to get the result on an arbitrary original.

Both specializations take their signature, observer and proofs as
values. Their additional obligations depend on the operations.

- [FiniteFree S a](../lib/cells/free-quotient.lang) requires respect
  for requests branch by branch and for substitution in both the
  handler and its argument. Substitution between two presentations
  needs `LinkSub` for that pair. `qPure`, `qRequest` and `qBind` use
  these representatives. [qNode and qSubstitute](../lib/cells/free-laws.lang)
  check agreement with the original operations. `qLeft`, `qRight`
  and `qAssoc` check the quotient laws. For instance, a [policy](../lib/cells/follow.lang)
  choosing a reply to every request makes `follow` a projection to
  the returned variable. For finite variables the leaves are
  representatives. `choiceLink` uses the same policy on both sides.
- [FiniteDual S a](../lib/cells/dual-quotient.lang) takes a
  [machine](../lib/cells/machine.lang) closed under every advance.
  Its carrier presents behaviors and may contain repeats. `fullDual`
  uses all behaviors. Either way, a finite instance needs its own
  certificate. Equal behaviors must have related states. Related
  states agree on the label and every answer, and successors stay
  related. `machineWords` proves agreement for any word.
  `qBehavior` reflects equality, and the counit, answers, bounded
  observations and successors descend. A [CoMap](../lib/cells/co-map.lang)
  must realize the entire coextension in the target machine.
  `qCoLaw`, `qCoLeft`, `qCoRight` and `qCoAssoc` check its action
  and laws, with `composeCo` constructing the composite evidence.

The [toggle machine](../lib/cells/toggle.lang) uses two bits. Each
input flips the public bit and stores the input in the private bit.
It returns the input. Four presentations give two observable classes.
`flipMap` realizes a nonidentity coextension by uniqueness of unfolding.

The [functor actions](../lib/cells/maps.lang) follow from the triples.
`mapCell` substitutes leaves carrying the new values. `mapDual`
coextends a map of the current label. `mapReply` proves that the
label changes at every word and the response function is preserved.
Each construction has identity and composition laws, independent of
inhabitance on the other side. `qMapPoint` and `qMapBehavior` check
compatibility with the finite versions under the same `LinkSub`
and `CoMap` obligations as before.

## Earlier and later contexts

For a monoid `M`, [Tw M](../lib/finite/twist.lang) uses
`(a,b) * (c,d) = (a*c,d*b)`. The action is `(a,b).m = (a*m)*b`.
Products read left to right in time. Applying the inner context
`(c,d)` first gives `a*(c*m*d)*b`, hence the reversed product on
the right. `contextUnit` and `nested` check both action laws.
`reverseTw` checks that swapping factors reverses products.

[Together](../lib/finite/context.lang) compares every test after
every such action. It is an equivalence. `atIdentity` recovers the
original test. `surround` closes it under more context. `prependContext`,
`appendContext` and `congruent` give two-sided congruence.
[contextHom](../lib/finite/summary.lang) transports the context
through a homomorphism. `factorContexts` uses a monoid homomorphism
and factorization of all source tests to prove contextual agreement
from equality of summaries, and `sufficient` specializes it to a
`FiniteHom` (finiteness is not used for contextual agreement).
`allContexts` applies path congruence to any equal summary values
under arbitrary target contexts, including those with no preimage.
A homomorphism alone supplies no inverse to a summary. Exact image
evidence is still required to form the finite quotient. A
construction without a finite monoid can use the independent `Image`
proof directly.

[dualTests](../lib/cells/dual-tests.lang) ranges over every budget
and every fitting input word. The result is the entire reply,
including the response function. `contextualDual` proves sufficiency
for these tests given a finite homomorphism and setness of replies.
`sameEveryWord` applies this argument to the toggle machine. Its
summary is projection onto the first bit, with disjunction on flags.

## Full histories

[SameAction](../lib/d3/reflection.lang) quantifies over **all**
starting states. `preserve` uses S4 fusion. To go back, choose a
value `v` and inspect one key on two constant maps.

| Edit | Initially absent | Initially present with v |
|---|---|---|
| Keep | Absent | Present with v |
| Delete | Absent | Absent |
| Put x | Present with x | Present with x |

`recoverEdit` reads the first result. If present it supplies the
put value, even when `x = v`. Otherwise the second result tells keep
from delete. `recoverAct` and `recoverApply` check the left inverse.
`reflect` uses that inverse pointwise with fusion. `emptyAgrees`
and `filledSeparates` [exhibit the missing test](../lib/d3/separate.lang).
For a dependent family `F`, `reflectAt` requires `(k : J) -> F k`.
[reflect_h](../lib/d3/reflection-h.lang) specializes this to the
mode-indexed keys and values of S4.

[Hist V](../lib/d3/history.lang) uses the local quotient of batches
by `SameAction V`. `histPack`, `histGlue` and `histTrunc` are the
three constructors of the design. For an inhabited set `V`,
`patchSet` uses function and option setness. `normal` descends
`norm` by reflection. `packGlue` checks both point and line
computation. `normalTrunc` checks the square on arbitrary parallel
paths, with both coordinates free.

[emit](../lib/d3/emit.lang) gathers non-keep rows from a covering
list. A present row with no value emits a deletion. A present row
with a value emits a put. The first matching row in sparse lookup
must win, so the head row is emitted last. `normRows` proves this
by induction for arbitrary rows. `normEmit` uses the S4 sparse
lookup law. Coverage suffices even with repeated keys.
`realize` packs this batch. `section` computes its normal form,
then `roundtrip` uses glue on representatives and induction into
a proposition for general quotient points.

The [change of representation](../lib/d3/moving.lang) takes a
`Model V` with an inhabitant, setness, `ByteReflect` and a covering
list with evidence. The concrete `enumeration` for `allKeys`
additionally uses `ByteRefl` and `AlphabetCovers alphabet`.
See the [byte premises](VIEWS.md#proof-boundary). A proof with these
arguments does not allocate the mathematical enumeration.

Only after the two inverse laws does `equiv` give `Hist V` equivalent
to `Patch V`. `u` applies univalence and `moveHist` checks transport.
`alongHist` specializes `along`. The domain of `actionPath` changes
with `u`. Applying it to that moving argument computes to `runHist`
by reflexivity at an arbitrary equality coordinate (`actionComputes`).
`actionFaces` checks the argument and function on both faces.
This uses the equality interval throughout. No directed arrow is
reversed or turned into equality.

## Histories for each mode

[Batch_h](../lib/d3/batch-h.lang) is a list of successful logical
operations of the S4 type `Op_h h`. Each put carries a key and a
value of that key's type. A range deletion tests its prefix against
the full key encoding, even if the prefix is shorter than an account
key. In the [account and slot example](../test/s5/indexed/eth-updates.lang),
deleting the account leaves the slot alone. Using the same address
bytes as a prefix deletes both. `run_h` applies one operation at a
time. `norm_h` combines the patches first. `fusion_h`, `preserve_h`
and `reflectBatch_h` check the connection for all starting maps
in the chosen mode.

- [probe_h](../lib/d3/point-h.lang) supplies a logical value at each
  key. It uses the empty byte list for MerkleDB, an account with
  empty nonce and balance and the key's digest as code hash for an
  Ethereum account, and a single zero byte for a slot. These witnesses
  require no payload decoder. `atShape` can carry a value between
  keys of the same shape. `place_h` checks the key bytes before
  using it. `reflectKey_h` uses S4's key parsing round trip to turn
  equality of encodings into equality of keys. Thus `placed_h` can
  use the original dependent patch at the destination.
- [emit_h](../lib/d3/emit-h.lang) visits a covering list directly,
  emitting each head before its tail. Unlike a list of arbitrary
  rows, repeated visits use the same patch. `gateTwice` combines
  the two membership tests by idempotence. `normAt_h` proves the
  result for any list, including an incomplete one. `normEmit_h`
  then uses coverage. [enumeration_h](../lib/d3/cover-h.lang) uses
  `allKeys` for MerkleDB. For Ethereum it covers every digest by
  filtering strings of at most 32 bytes for exact length. It includes
  the account key and the full list of slot keys at each address.
- [valueSet_h](../lib/d3/set-h.lang) derives local setness from
  byte-list setness by retraction, products and cases. The
  [quotient](../lib/d3/history-h.lang) checks its three constructor
  laws and both inverse laws separately. [model_h](../lib/d3/moving-h.lang)
  takes `ByteRefl`, `ByteReflect` and `AlphabetCovers alphabet`.
  Other covers also suffice. `actionComputes_h` and `actionFaces_h`
  check the moving action at a free coordinate and at both endpoints.
  This construction only uses logical maps. It gives no account
  encoder, authenticated root or permission to publish.

[S7](ROOTS.md) reuses the cell decision and observation approach.
Logical agreement determines inheritance on rebase. A slot change
can also change published account bytes, so the patch describing
published changes can have an additional write. The D5 laws work
pointwise for dependent cells without a finite-observer assumption.
The [stability paths](COMMANDS.md#a-saved-root-and-a-verified-page)
use this pointwise agreement at every covered key. Agreement only at
chosen watches cannot discharge that premise.

## What the watches see

[view and project](../lib/d3/watch.lang) take arbitrary functions
`key : J -> K` and `classify : V -> W`. Classification maps over the
inner option for a cell and both options for an edit. At a watch,
`none` as an edit keeps, `some none` deletes and `some (some w)`
writes the observed class. `projection` checks composition and
observed action together. [projectHom and batchHom](../lib/d3/watch-hom.lang)
give the homomorphisms for patches and lists.
[stableLater and stableBatch](../lib/d3/stability.lang) prove that
equal views stay equal under a common sequence of successful edits
and under a common batch.

[watchAction](../lib/d3/watch-moving.lang) observes
`actionPath i (alongHist z i)` on any state. At every position
the answer agrees with applying the projected normal patch to the
observed state. The [indexed version](../lib/d3/watch-h.lang) takes
a classifier of type `(j : J) -> V_h h (key j) -> W`. It checks
composition, action, stability under a common successful batch and
observation along the moving action in both modes. The finite class
certificate remains a separate obligation.

[Monitor](../lib/d3/monitor.lang) requires exact class evidence
for both kinds of input and congruence of composition and action.
[monitor](../lib/d3/monitor-watch.lang) uses the projection law for
any watches with the two images. [actThen and actOn](../lib/d3/class-ops.lang)
descend in both arguments. `seeAction` checks both computations on
points. `classMonoid`, `classHom`, `classAction` and `classIdentity`
give multiplication, the homomorphism and the action laws for all
classes. The [transfer lemmas](../lib/finite/binary.lang) require
a right inverse for each input carrier.

For [one-key presence](../lib/d3/tags.lang), a tag is one of keep,
delete and put. The patch and batch maps into this monoid have
`FiniteHom` proofs. `presenceAction` checks the observed update.
`recoverContext` uses the identity context and a preceding put to
recover the tag from tests starting at absence. `putSeparates` rules
out merging keep with deletion. [historyCertificate](../lib/d3/history-view.lang)
uses realization to show that this observation on full `Hist` has
exactly these reachable tags.

### Bounds and exact sizes

[Power](../lib/d3/bounds.lang) forms a tuple with one coordinate per
listed watch, ending in the empty product `Unit`. For any covering
list, `samplesReflect` recovers equality of functions from equality
of their tuples. It follows the cover to the head or the tail.
`imageBound` samples the representative of each class. Equality of
samples gives equal observations, and the inverse law for indices
then gives equal classes. [watchBounds](../test/s5/history/watch-size.lang)
checks the resulting injections for state and edit indices together.

The arithmetic count is by hand. The checked list of `n` watch
indices has no duplicate indices. Several indices can watch the
same key. With `d` value classes each coordinate has `1+d` choices
for a cell and `2+d` for an edit. The products therefore have
`(1+d)^n` and `(2+d)^n` elements, respectively. The injections give
upper bounds even when many tuples cannot occur.

- [presenceStates and presencePatches](../lib/d3/presence.lang)
  construct the images for any inhabited watch type that repeats
  one key and a classifier returning only `flagYes`. `repeatedStates`
  and `repeatedEdits` identify the classes with `Flag` and
  `Option Flag`. A single presence watch has two states and three
  edits. Two watches of the same key with an unused class still
  have two and three, below nine and sixteen. The
  [concrete check](../test/s5/history/class-watch.lang) exercises the
  repetition. An extra index for the unused class cannot pass
  the inverse laws.
- [forgotten](../lib/d3/forget.lang) checks two states that agree
  at both watches but differ at a new key. Neither these tests nor
  stability confer a root, rebase decision or commit authority.
  R7 and R8 [program transactions](TRANSACTIONS.md) operate on
  checked definitions. Authenticated world transitions remain separate.
- [readFull](../lib/d3/history-view.lang) recovers an arbitrary list
  of bytes from one put at the empty key, given setness of byte lists.
  [outsideTable](../lib/d3/infinite.lang) concatenates the payloads
  of any proposed finite table. Each covered row fits within that
  many bytes by `fitsRows`. Appending a zero gives a payload that
  does not fit, by `beyond`. This argument uses induction on lists.
  It needs no machine integer large enough to count their elements.
- `noEncoding` rules out recovering every byte string through a
  finite type. `noFinitePatches` applies it directly to patches.
  `noFiniteHist` uses `readFull` for histories. `bytesSet` supplies
  the set premise given `ByteRefl` and `ByteReflect`.
  `noFullImage` rules out any certified finite image from which such
  a read factors. In particular, a certified finite observer on
  `Hist Bytes` that reflects equality gives `Yes flagNo` by
  `noFullObserver`. The loss is necessary even if only one key is
  used. None of these results depend on compiler resource limits.

See [validation](VALIDATION.md) for the separate finite enumeration,
refusals, kernel and storage checks. The proofs above are Purview
terms checked relative to the [kernel rules](INTERVALS.md) and their
stated inputs. They leave the general metatheory and machine
correspondence open.

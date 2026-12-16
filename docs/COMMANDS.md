# Completed commands and finite correspondence

The commands below describe the authenticated views of
[design sections 7 and 8](../design/DESIGN.md). A caller can hold a
view after losing the ability to look it up. It can also consume a
proposal, get an error and observe a changed world. The compiler's
[R7 and R8 transactions](TRANSACTIONS.md) store checked programs.
Those have different objects, receipts and failure rules.

## How to check the model

Run `make check-s8` under the [resource guard](VALIDATION.md).
Use `build/langc evidence build/s8/children.lang matchUpdate` to inspect
one proof. The [verifier and collector](VERIFICATION.md) have four bundles.
Four more bundles divide the command and correspondence laws so each
fits with the 11 prelude definitions in the 512 binding slots.

| Bundle under `build/s8` | What the checker sees |
|---|---|
| `commands.lang` | Relational sequencing, lookup, ownership, decision, cleanup, visibility, writes, close and update |
| `children.lang` | Normalization, proposal and reconstruction steps, related worlds, completion, return and bind |
| `stability.lang` | Both implications for rebase and a lost page |
| `correspondence.lang` | Construction with a delayed batch and observation of a finite view |

These proofs have no row count, trace length or serialized byte
premise. The [byte profile](PAGE-TARGETS.md) bounds a separate
executable instance. A finite comparison of that instance does
not establish a path for arbitrary inputs.

## Outcomes

`Cmd W E A` assigns a proposition to a world, a `Result E A` and a
successor world. `returnCmd` needs set witnesses for worlds and
results. Its success fixes the value and the unchanged world.
`bindCmd` hides a `StepWitness` by propositional truncation. A success
supplies an intermediate value and world, then the second command's
result and world. An error fixes the final result and propagates
the first command's successor. See `thenSuccess`, `thenError` and
`bySteps`. Elimination into a proposition does not expose a choice of
schedule. `blocked` has no completion.

`Action` gives a deterministic step once its external choices have
been supplied. `asCmd` embeds its optional pair of result and world.
A missing pair means no completion. It differs from a completed error
and from a successful optional lookup returning no value.
`failedCheck` shows how a verification error can leave a proposal in
the registry.

## Which view

`World h i` is indexed by mode and process instance. A token carries
its namespace and a serial. Revision, proposal and read-handle roles
are distinct. `Parent` distinguishes committed and pending identities.
A proposal records the immutable base as well as the proposed contents.
The required head plus the reverse list of earlier recent revisions
encodes nonempty history. The memory index, archive, registered
proposals, rights, held snapshots and persistence state are separate.

A committed lookup tries the memory index first, then the Ethereum
empty view for its special public digest, then the optional archive.
MerkleDB has no empty digest. A miss can return `missingRevision`.
The dynamic adapter translates that miss to success with `none`.
General lookup tries the first matching registered proposal before
committed lookup. See `lookupPriority`, `misses`, `defaultLookup`
and `lookupView`. `pinProposal` adds a held snapshot without a commit
right. `pinned` observes the head, rights and held list together.
`independentRetention` separates a fresh lookup from held availability.
The general model takes a retention choice. A live reference can
delay reaping.

A child captures either the current revision or the selected pending
parent. A successful proposal allocates a fresh identity and right
and leaves the head alone. Linear reconstruction retires the selected
committed or reconstructed read handle and returns a reconstructed
read handle. A mere proposal view is ineligible. `linearSources`,
`allocated` and `rebuiltView` keep these effects explicit. `childPatch`
compares the child with the action of the normalized batch. By append
and action, `twoChildren` identifies the contents of two successive
children with those of a single child for the concatenated batch.
The path gives no right, handle equality or parent substitution.

## Deciding and finishing

`decideCommit` checks the live right, registry entry and worker.
It consumes the right on a completed owned call, including refusal.
`resolve` uses the observed parent and head. The paired `decisions`
law covers both policies at each possible comparison.

| Parent | Ordinary | Rebase allowed |
|---|---|---|
| Pending | `notLatest` | `notCommitted` |
| Committed elsewhere in this instance | `notLatest` | Fresh candidate on this head using `rebase b t c` |
| Current revision | Original candidate | Original candidate |

Here `b` and `t` are the proposal's captured base and proposed contents,
and `c` is the observed head's contents. After an edit and undo,
`staleAfterUndo` still takes the middle row given distinct revision
identities. No root participates in this table.

Only an eligible candidate reaches `decideNode`. `NodeRoot h` is
either no internal node or its mode-specific digest. This is a
different type from the public `Root h`, which can report an Ethereum
default digest for an absent node. On a match the decision preserves
the entire head. `logicalReuse` requires binding for this particular
comparison to infer a contents path. A genuine no-op leaves other
proposals on the head eligible. A mismatch with space available
installs a new revision and queues its contents. A full queue can
block. See `chooseHead` and `headLaw`.

The serialized decision produces a ticket with the exact candidate
and revision identities. Cleanup can follow release of the lock.
`finishCommit` consumes a decision result. `errorWorld` keeps the
error successor and `successWorld` returns unit after cleanup.
`commitCall` is the composition without intervening steps. To study
a race, retain the ticket and supply the world at cleanup separately.
The new revision is observed at the successor world.

`sweep` processes a parent-before-child registry from the right.
A right or a retained pending descendant can keep an entry live.
Cleanup removes the candidate, prunes unreferenced entries and
reparents surviving direct children of the ticket's proposal,
including on reuse. Descendants of a stale original have a different
parent when a fresh candidate commits. See `directChild`,
`differentChild`, `retainedChild`, `pruned` and `cleanupRead`.
Dropping a right leaves the registry alone until a sweep.

## A saved root and a verified page

`updateCmd` binds proposal creation, a read of its root, commit
and return of the saved value. Given the three completions,
`updateReceipt` supplies that result even if the final world's head
has since changed. Given an error at commit after the read,
`updateLost` propagates the error and its successor. Interleaving
is an input to these component relations. The executable trace
tests an intervening commit after the root is saved.

The [verified cut](VERIFICATION.md) has the form `cut R b t`.
For a new head `d`, `Stable R b t d` requires `d k = t k` at every
covered key where `b k = t k`. With the stated decisions for cells,
`stableSuffices` gives a path from the rebased cut to `cut R d t`.
Outside the certified region the new head wins. Inside, changed
keys get the target. Unchanged keys inherit the head, where stability
applies. Conversely, `stableNecessary` uses agreement after rebase at
each of those unchanged keys to recover stability.

`lostAgreement` instantiates the two covered keys with two flags.
Reading them as `a` and `ab`, the base is red at both. The target
changes only `ab` to blue. A concurrent change of `a` to blue survives
rebase. Both keys are now blue and the page claim at `a` fails.
A caller needs a stability argument or a new verification.

### Two-key comparisons

The [finite model tests](../test/s8/world.c) take each combination
of a base, target and competing head. At each of two keys a value
can be absent or have one of two contents. This gives nine MerkleDB
maps. The Ethereum keys are an account and its slot. Excluding both
orphan states leaves seven maps. Each ordered triple runs once under
ordinary commit and once with rebase. Every proposal explicitly writes
or deletes both keys, including when the answer stays the same.

The expected result comes from the two logical cells. The test
derives account storage roots, public roots and ordered rows with
the independent hash and trie model. It checks the head identity,
commit decision, consumption, reads and pinned target across cleanup.
A competing no-op keeps the parent current. The ordinary call goes
stale on 648 MerkleDB and 294 Ethereum triples.

| Rebasing outcomes | Reused head | Preserved page | Lost agreement | Invalid map |
|---|---:|---:|---:|---:|
| MerkleDB | 225 | 441 | 288 | 0 |
| Ethereum | 123 | 209 | 118 | 16 |

Reuse overlaps the other observations. The last three columns
partition each set of triples. An Ethereum rebase can combine a
deleted account and a live slot, even when each input is complete.
The bounded command profile rejects these 16 results. Stability in
the unrestricted map algebra concerns logical answers. It gives no
general preservation theorem for the domain of canonical roots.

## Completion and persistence

`submit` advances visibility and enqueues a snapshot. `saveLatest`
can advance the completed frontier past several submissions and
clear the queue. `writeFrontiers` checks both phases. The most recent
completed image and optional digest archive play separate roles.
There is no requirement to archive every visible intermediate.
A blocked writer admits no completed result (`writerWaits`).
`scanResults` distinguishes a completed stream from a prefix followed
by a read error.

The successful finite close transition requests the latest image,
records it and joins the worker. `refusedClose` covers a failed
worker. `reopenLaw` compares the close outcome and reopened revision
together, assuming a healthy worker, a successful storage model and
the same mode. [Restart](../lib/d7/reopen.lang) uses the completed
write frontier, archive and recovered revision. `restartLaw` checks
the full new world. It has a running worker, no pending writes, no
old in-memory revisions and no proposals, rights or held handles.
The initial digest index covers exactly the restored head when it
has a public root. With archival lookup enabled, the persisted head
also precedes earlier archive entries with the same digest.
The allocator supplies fresh instance and revision identities. The
path does not prove their freshness. `restartFailed` checks that
a faulted worker gives an error with the old world and no successor
instance.
Dropping, crash recovery, power loss and scheduling fairness have
no such theorem.

## What the finite implementation proves

In `lib/d8/view.lang`, a `FiniteView` contains a base map, a delayed
batch and an optional interruption point. `Rep` says that applying
the log in order gives the model map. The concrete constructor
validates the tagged submission with `checkedBatch_h` and appends the
accepted operations. `ValidBatch` pins the validation result to
`some xs`. Given representation, validity and a successful result,
`builtLog` and `constructLaw` relate that result to applying the
normalized batch. A wrong-mode submission is refused.

`readOneLaw` compares a point with its published value. A stream
error carries exactly the prefix from `scanTake`. `streamLaw` eliminates
that branch only under a successful complete read. Given `Rep`, that
success and the observed root, `observeLaw` proves a single path

```text
Path (Prod (List (Prod Bytes Bytes)) (Root h)) (pair rows d)
  (pair (entriesOf s h m) (commitment s h m))
```

The scheme supplies publication, traversal and root folds. Their
interpretation on canonical stores uses the [D4 conditions](ROOTS.md)
and [D6 premises](VERIFICATION.md).

For transitions, `Runtime` can have a delayed head. It shares the
materialized non-head fields with the model. `RepWorld` requires a path
on the entire decoded world. Equal head contents would leave
identities, rights, availability and persistence unaccounted for.
A `Program` takes a child builder and returns an action. Implementations
run the ordered child calculation, specifications use normalized
patches. Both use the same choices, checks and other transition code.
`implementations` lifts the child calculation to a path of builders.
`recorded` handles encoding and decoding replies. `matchCompleted`
uses both paths to supply the same result, including an error, and
a related successor for every completed program. `allocationStep`
specializes it to proposal creation.

`matchCall` lifts completion to a proposition. `matchReturn` and
`matchBind` prove closure under return and sequencing with the decoded
successor as witness. The error branch propagates that successor
without calling the continuation. `matchUpdate` composes three
component simulations under the stated set hypotheses. There is
no obligation to fabricate a result for a blocked writer.

## Assumptions and remaining obligations

- Fresh names, correct equality decisions, valid maps, parent-before-child
  allocation, distinct live rights and a consistent index are inputs
  or representation invariants. Allocating a fresh name after its
  parent and removing only dead dependency chains preserves the
  intended order by inspection. The individual sweep equations assume
  their stated distinctness and liveness premises. There is no general
  checked preservation theorem for arbitrary hand-built registries.
- The model accepts external scheduling, successful storage and
  retention choices. The close theorem concerns the durable image.
  It does not specify filesystem writes, synchronization or an archive
  implementation.
- C comparisons cover finite traces and the byte verifier. Implementing
  the Rust adapter still requires a representation of actual handles,
  scheduling and storage, matching completed steps and a sound wire
  verifier for each mode. The finite proofs do not verify that adapter,
  the C implementation, a compression codec or a target execution proof.

# Verified pages

A request for `[a,c]` can yield a page certified only through `ab`.
Suppose the target has blue at `ab` and `c` and no other entries.
A one-item range page proves absence at `a` and returns the pair
`(ab,blue)`. The receiver starts with four red values.

| Key | Receiver | Target | After range replacement |
|---|---|---|---|
| a | red | absent | absent |
| ab | red | blue | blue |
| b | red | absent | red |
| c | red | blue | red |

The last column is the proposed logical map. Only its first two
answers are authenticated. The right edge proves `ab`. A continuation
can ask for `[ab ++ [0],c]` and must keep the original end. It has
no authority to delete `b` or change `c`. See
[the executable case](../test/s8/pages.c) and
[the finite call formats](PAGE-TARGETS.md).

## Check the statements

Run from the repository root after [building](../AGENTS.md).

```text
make build/s8/verified.lang build/s8/changes.lang build/s8/collection.lang
make build/s8/boundaries.lang
build/langc check build/s8/verified.lang
build/langc evidence build/s8/verified.lang installRangeChecked
build/langc evidence build/s8/verified.lang rangeAnswerLaw
build/langc check build/s8/changes.lang
build/langc evidence build/s8/changes.lang changeInstallation
build/langc evidence build/s8/changes.lang changeAnswerLaw
build/langc check build/s8/boundaries.lang
build/langc check build/s8/collection.lang
build/langc evidence build/s8/collection.lang collectionLaw
```

These are ordinary Purview definitions checked under the common
prelude. Separate programs keep the 512 definition slots. The laws
use the key domain, dependent values, publication and cuts from
[views](VIEWS.md), [cells](CELLS.md) and [roots](ROOTS.md).
There is no limit on the number of entries in the proofs.
`make check-s8` also checks failures, examples, the completed
commands and the bounded implementations.

## Assumptions and scope

The [scheme](../lib/d6/scheme.lang) packages a decoder with its codec
laws, a storage root operation and the D4 folds. Mode `h` indexes the
keys, values and commitments. A complete witness or target carries a
`RootDomain` proof, including valid Ethereum accounts and a parent
account for every live slot. The caller fixes the trusted mode, public
commitment and request. A page cannot choose them. A logical map can
represent a partial view. Publication recomputes derived storage roots.

For `BindingFor s h u t`, only a path between the two computed
commitments being compared implies a path between those two states.
One must justify this premise for the relevant encodings and
preimages. A collision, ambiguous encoding or invisible orphan slot
can invalidate it. Equal digests by themselves supply no such path.
The signature works at any specified `Root h`, including the explicit
MerkleDB empty case. Taking `some d` gives the digest form in D6.
Ethereum's public empty digest is Keccak-256 of the byte `80` in hex.

The laws take correct comparisons as inputs. `Equality A` supplies
a reflexive test and reflection of true results into paths. It is
used at the whole observation type. `ByteReflect` is required to turn
the comparison used by a point edit into equality at the dependent
key type. The byte implementations must still realize those tests,
the supplied codec, hash functions, canonical order and folds.

## Verification in Purview

1. **Validate.** [Request checks](../lib/d6/request.lang) test
   endpoint order, a positive optional item limit, and the relationship
   between the request and the returned end. A narrowed page needs a
   last key, which can be a deletion. `acceptedPrefix` derives
   `PrefixOf` from successful validation. The lower endpoint comes
   from the request. A present empty key differs from an open bound.
2. **Rebuild.** The verifier uses explicit finite data. A full map
   is a possible point or range witness. For a change, the exterior
   supplies answers outside the proposed interval. The verifier
   computes a commitment and both terminal observations on the fork.
   The receiver never needs the starting revision.
3. **Interpret.** [The review law](../lib/d6/review.lang) splits a
   successful comparison into validity and a single path for the
   commitment and observation. `identify` composes acceptance with
   the inverse of the caller's trusted path and applies the specified
   binding. `interpretation` transports just the required observation.

### One key

[`verifyPoint`](../lib/d6/point.lang) checks a nonempty map and the
claimed optional bytes at the queried key. `soundPoint` gives the
path from the published answer to the returned value. The comparison
distinguishes a missing key from a present empty MerkleDB value.

The executable witness also contains the search trail and a value
digest when present. The checker reconstructs the entire witness and
compares it with the frozen input. A diverging terminal stays in the
trail. Ordinary generation on an empty trie reports an empty proof
error. The separate Ethereum export uses already hashed addresses and
slot keys. It returns RLP nodes and preserves the request order,
including duplicates. An absent account has zero scalars, the empty
code hash and the empty storage root. This applies to an empty trie.
A MerkleDB request to that export fails.

### Complete answers in an interval

[`verifyRange`](../lib/d6/range.lang) checks strict order, limits,
the anchoring rule, terminal answers, the root and the entire ordered
published slice. Equality of the slice checks both absence and
inclusion. On a bounded empty result, replacement removes all local
entries in that interval. A reversed interval fails. An unbounded
range on an empty trie is an error. If enumeration runs out before
the limit, the generator keeps the requested upper bound, including
an open end.

`soundRange` gives the prefix and the slice. The separate
[installation law](../lib/d6/install.lang) quantifies over the local
map as well. It uses D4's `erasePublish` on the complete witness.
One path pairs the returned rows and the installed logical map with
the target slice and the cut at the certified bounds. Storage slots
outside an account-only interval can therefore remain local. A new
publication of that proposal may derive a different account root.

[`rangeAnswer`](../lib/d6/answer-range.lang) returns a decision on
a [page reply](../lib/d6/reply.lang). For any successful reply,
`rangeAnswerLaw` pairs the underlying successful decision and the
reply in one path. Given the trusted commitment and binding for the
witness and target, the reply contains the certified interval, its
ordered published rows and the cut into the supplied local map.

### Changes

Generation resolves the end first. It compares published rows in
key order. A slot change can cause an account put even when the
logical account is unchanged. Edits are single deletes or puts.
Prefix deletion belongs to the batch algebra. An end proof can narrow
an unbounded request, including at a deleted key proved absent.

[Terminal checks](../lib/d6/terminals.lang) compare the reported
bytes if both ends name the same key. When an edit names that key,
a deletion must match absence and a put must agree with the decoded
logical value. Check canonical account scalars even away from the
ends. The account comparison erases the derived storage root.
Finish still compares the reconstructed publication at both ends and
its commitment. See [the paired cases](../test/s8/boundaries.lang).

[The typed edit list](../lib/d6/edits.lang) contains only the two
point forms. Each value has the type for that key. `listedInRange`
uses induction on the list and reflection to prove that the patch is
keep at every outside key. `maskInRange` then removes the mask.
[The three stages](../lib/d6/stages.lang) have different results.

| Stage | What it establishes |
|---|---|
| `structure` | A context indexed by the caller's decoder, mode, root, request and witness. `validation` gives the prefix and edit support. Even an empty list still needs authentication. |
| `candidate` | A proposal with a path fixing its origin, the same witness, and the result of applying the interpreted edits to that pinned base. |
| `finishChange` | Equality of the reconstructed commitment and endpoints with the expected seal. A caller cannot replace the proposal's base while finishing. |

`validateSeal` follows the actual success branches of the composed
verifier. In [reconstruction](../lib/d6/reconstruct.lang), the fork
takes the proposal inside the interval and witness data outside.
Binding for this fork and the target identifies them. `reconstruction`
then identifies the fork with the mathematical cut using the true
target exterior. `interior` gives agreement on the interval.
`soundChange` combines those facts with prefix and support.
`changeInstallation` pairs the local proposal and the fork in one
path. The local result equals the cut into the receiver. The
authenticated fork equals the whole target. No minimality or
historical-source assumption occurs.

[`changeAnswer`](../lib/d6/answer-change.lang) keeps the same
interval and local map fields. The middle field is the patch
interpreted from the point edits. With binding for the reconstructed
fork and target, `changeAnswerLaw` gives the successful decision
and that complete reply in one path. This proof follows the actual
success branch. Neither reply takes its bounds from a cursor.

The more general [cut laws](../lib/d6/check.lang) can also be used
without these witness structures. Write `x` for the result of the
masked edits and `u` for the cut taking `x` inside and the target
outside. `checkedPage` needs agreement of `x` with the target on the
region. `verifiedCut` needs binding for `u` and the target, a path
from the computed commitment to the root of `u`, and a path from the
computed commitment to the target root. Reversing the reconstruction
path and composing with acceptance gives the input to binding.
The inside-cut law supplies the agreement used by `checkedPage`.

## Collection and continuation

[The collector](../lib/d6/collection.lang) takes a list of arbitrary
items and an encoded-size function. Its meter holds an item allowance
and optional remaining bytes. Start with the smaller of the requested
count and 65,536, or 65,536 with no count. The first item needs a count
slot only. A first item larger than 5 MiB uses up the allowance.
Otherwise subtract its size and admit each further item only if it
fits the remaining bytes and there is still a count slot. This avoids
overflow in totals. Exactly filling the budget can leave room for
zero-size items. An oversized first item cannot.

`collectionLaw` is one path pairing two observations. Rejoining the
collected items and the suffix recovers the input in order. Rechecking
the collected list accepts every item and the suffix is either empty
or starts with a refused item. The induction `collectionProof` works
from any meter. `keepLarge` uses the actual positive-count and
oversize premises and gives the precise split.

[Frame and continuation checks](../lib/d6/continuation.lang) leave
serialization and compression abstract. A missing report represents
serialization failure. `decodedLaw` recovers all three tests from a
successful report, namely 32 header bytes, one zstd frame and at most
6 MiB decoded. These are claims about reported sizes. The checks
do not parse a zstd stream.

`continuationLaw` gives a query starting just after the last key,
with byte zero appended and the original end. It assumes an end
proof and a last key strictly below that end, or an open end. No
last item or no end proof gives no next query. Reaching the end can
also finish. This construction takes arbitrary bytes, including
a 1,025-byte next lower bound. [The negative case](../test/s8/no-cursor.lang)
cannot use a continuation as certified coverage. Verify each new
page and trust completion of a change only after verifying its root.

## Where the evidence stops

The executable verifier uses [bounded tables](../src/bytes/page.c)
and can represent a disjoint exterior by child commitments. The next
guide explains the conservative disjointness checks. A hand argument
relates a correct commitment at a real child edge to replacing that
child by its digest. The kernel does not derive this correspondence
from C. It checks the abstract finite functions and reduces specific
closed byte calls. Independent examples and products of small maps
test the implementation, including alternate receivers and hidden
storage. See [validation](VALIDATION.md).

No Firewood wire decoder, compressor, store or Rust correspondence
proof is supplied here. The frame check is a predicate on supplied
facts. A concrete decoder must validate those facts. Reusing a page
after rebase requires the [stability check](COMMANDS.md) or fresh
authentication.

# Views and patches

A view gives the answer at each key. A batch tells us how those
answers change from **any** starting view. For instance, deleting
`a` and doing nothing both leave the empty view empty. They disagree
on a view containing `a`. S4 checks the lookup and action laws of
[design sections 1 and 2](../design/DESIGN.md) in Purview.
[Histories and finite observations](CELLS.md#full-histories) use these
laws to compare whole batches in S5.

## Try the library

Run these commands from the repository root.

```text
make check-views
build/langc check build/views.lang
build/langc check build/s4/abc.lang
build/langc evidence build/views.lang fusion
build/langc eval build/views.lang byteEq 0 255
build/langc eval build/views.lang sameMode 0 0
build/langc check build/s4/bad-fusion.lang
```

The two checks before evaluation print `ok`. The evidence summary
starts with `kernel=s8-v6 transparent=all name=fusion`. The scalar results are
`ok 0` and `ok 1`. The last check must fail with `TYPE_REFL`.
The [Makefile](../Makefile) joins the files in `VIEWS` in dependency
order. The combined file is an ordinary submission. Append definitions
to a copy or load it into a fresh program store. The prelude has no
implicit domain imports.

```text
make check-views-db
```

This longer test uses fresh files in the temporary directory. It
checks all definitions, tries two bad edits, checks for missing
receipts and the original generation, then accepts a different
implementation of the same temporal choice. It reopens and verifies
the store without a source submission. It also checks all the edited
source afresh in another store. The test compares every active name,
definition hash, type hash, obligation flag and origin. An equivalent
edit can change hashes throughout its dependency closure. The two
stores have different histories.

## D1. Observations

[view.lang](../lib/view.lang) defines `Byte = Fin 256`, `Bytes = List
Byte` and `K` as a dependent pair of bytes and a path from `validKey`
to `flagYes`. The bound consumes one element of a 1024-byte list per
input byte. The empty input succeeds even with no fuel left. A nonempty
input then fails. This avoids a machine-word length counter. Point
writes and deletion prefixes use K. Raw queries and slice bounds take
arbitrary bytes. An overlong point query is absent. A lower bound may
be longer than a stored key and still precede other keys.

`Cell V = Option V`, `State V = K -> Cell V`. The empty state returns
`none`. A present empty byte string returns `some nil`. For arbitrary
states and paths, `ext` moves the equality variable outside application
and `at` moves it back. `pointwise` and `recover` check the two endpoints
and both inverse laws. The indexed versions use the same `cellsExt`
and `cellsAt`. The variable has type `I`. Directed coordinates are a
[separate structure](INTERVALS.md).

### Enumeration and sparse traversal

| Checked source | What it establishes |
|---|---|
| [base](../lib/base.lang) and [keys](../lib/keys.lang) | Successful flag witnesses agree. Reflecting byte equality gives a path of bounded keys, including the length evidence. Equal strings are prefixes and a proper prefix precedes its extension. |
| [coverage](../lib/coverage.lang) | `strings` visits the empty word first, then every one-byte extension of the smaller words in blocks by initial byte. `coversWords` works for any fuel and covering alphabet. `coversKeys` includes every bounded key after refinement. |
| [increasing](../lib/increasing.lang) and [lex](../lib/lex.lang) | Each block preserves tail order. Distinct ordered heads separate whole blocks. Putting the empty word first and refining the words to keys yields `keyOrder` and then `entriesOrder`. |
| [entries](../lib/entries.lang) | `gather` emits only present values. For any traversal, `lookupGather` returns the original cell gated by key membership. `sparseLookup` recovers the state when every present key is covered. `lookupEntries` applies this to the mathematical traversal. |
| [order](../lib/order.lang) and [slice](../lib/slice.lang) | Strict order compares each key with every later one. Gathering and filtering preserve it. `sliceLookup` recovers the original cell inside the region and absence outside. `iter` returns entries. `iter_from` includes the lower bound. Either bound of `interval` can be missing. |

A `Sparse V m` contains rows, strict order evidence and a path from
lookup in the rows to `m`. For the constructor `sparse`, a traversal
may skip every absent key. Coverage alone allows duplicates. Strict
order alone allows missing keys. Both conditions matter. A scan of an
unknown source cannot establish completeness just by checking order.
The caller must supply a trustworthy completion signal and, to claim
agreement with a particular view, the lookup or coverage evidence.

## Proof boundary

The design fixes sets of keys and values, with an inhabitant of V.
The checked extensionality, patch and batch paths work for any
`V : Type 0`. They use neither a default value nor a general uniqueness
principle for paths. The set interpretation matters for uniqueness
of the ordered sequence and later quotient reasoning. D3 reflection
will need a way to distinguish keeping from deleting, for example a
present initial cell. An indexed version needs witnesses per key.

The following premises are explicit function arguments. S4 has no
induction rule for arbitrary machine words. It supplies no closed
proofs of these four propositions.

| Premise | Used for |
|---|---|
| `ByteRefl` | Testing a byte against itself succeeds. This gives reflexivity on strings and the equal-head step for lexicographic order. |
| `ByteReflect` | A successful test gives a byte path. It justifies replacing the key under a read or region predicate. |
| `AlphabetCovers alphabet` | Every byte is visited. `Visits` means that any flag predicate accepting that element succeeds in the list search. |
| `LettersInOrder alphabet` | Each byte is strictly smaller than all later bytes. This premise is independent of lookup. |

**Hand argument.** In the intended finite word model, `finValue` on
`Fin 256` returns the represented integer from 0 through 255.
`natEq` tests equality of these integers, so self-comparison succeeds
and equal integers give the same byte. The first differing pair of
heads decides order by integer comparison. Exhausting one word first
puts the proper prefix first. This gives a strict total order.
[The finite alphabet test](../test/s4/alphabet.lang) checks both
length inequalities against 256 positions, each self-comparison and
each adjacent increase. In this model transitivity gives all later
comparisons. There are 256 distinct elements of a 256-element set,
so every byte occurs. Any predicate true at one of them succeeds in
the finite search. This explains how the four premises hold in that
model.

There are `1 + 256 + ... + 256^1024` possible bounded strings.
Successful length evidence has a unique path class by `sameYes`.
Thus every support is finite. For strictly increasing rows, at most
one row can have a given key. Lookup equality fixes both its presence
and its value. In the set model two such streams have the same least
present key and value, then the same remainder by induction. This
last uniqueness argument is by hand. No full enumeration runs during
the checks. S4 proves no correspondence to a physical cursor, cache,
trie, disk layout or Firewood implementation.

## D2. Editing and running

At one key the outer option answers whether to write. The inner
option supplies the new cell.

| Edit | Meaning | Result on `old` |
|---|---|---|
| `none` | Keep | `old` |
| `some none` | Delete | `none` |
| `some (some v)` | Store | `some v` |

[patch.lang](../lib/patch.lang) defines `then V p q` in time order.
The second edit wins unless it keeps. `units` pairs the two unit
laws and idempotence in one path. `assoc` and `lastWrite` prove
associativity and `(p then q) then p ~ q then p`. `action` proves
`apply (p then q) m ~ apply q (apply p m)`.

Two edits are compatible if either keeps or the two written cells
are equal by a path. `commute` turns pointwise compatibility into a
path between both orders. `necessary` evaluates a commutation path at
each key. For two writes, `agreeAt` applies the common edit to absence
and reverses the resulting path. This recovers agreement of the cells
without deciding equality on V.

[batch.lang](../lib/batch.lang) maps `Put`, `Delete` and
`DeleteRange` to patches by `atom`. `norm` folds the atoms from the
right in temporal order. The independent `step` reads the original
operation and tests the key or prefix directly. `run` passes each
result forward as the next state. `atomStep` links one operation
to its edit. `clear` checks the empty prefix on every state. List
induction gives the following paths.

| Law | Endpoints, with type arguments omitted |
|---|---|
| `append` | `norm (xs ++ ys) ~ norm xs then norm ys` |
| `fusion` | `apply (norm xs) m ~ run xs m` |
| `serial` | `run (xs ++ ys) m ~ run ys (run xs m)` |

[effects.lang](../lib/effects.lang) checks the edit and the result
of the independent step in one observation. A range includes its
prefix. `writeAgreement` applies `commute` to show that two puts at
the same key with equal cells commute.
[partitioned](../lib/partition.lang) takes any key predicate, masks
the input into complementary parts, runs the whole batch on each and
selects each key's answer from its own part. `partitionLaw` proves
agreement with the direct run, even when a deletion spans the split.
This model makes no scheduling or work-saving claim.

### Failure boundary

In [input.lang](../lib/input.lang) a successful read returns a cell.
A failed read occupies the other arm of a sum. A successful scan
supplies the complete rows. An interruption carries the partial rows
and cannot act as a successful end marker. `prepare` validates the
whole raw batch and collects only complete, strictly ordered rows.
Invalid writes take precedence over scan errors. The error arms
distinguish a bad write, invalid order and an interrupted scan.
`readyLaw` requires successful validation and order. `agreeRuns`
compares the normalized and partitioned outcomes with the serial
outcome for every ready input, including errors. `failedBatch` and
`failedScan` check the corresponding failure paths.

[The finite example](../test/s4/abc.lang) starts with `a = 1`,
`ab = 2`, `b = 3` and splits at `ab`. Deleting prefix `a`, then
putting `ab = 7`, leaves `ab = 7` and `b = 3`. The reverse leaves
only `b = 3`. All three routes also agree on clearing the map.

## Mode-indexed observations

[mode.lang](../lib/mode.lang) uses the two flags as modes. The
stored tag on a digest carries a path to the required mode. A root
is optional. The full key selects the logical and stored value types.

| Mode and key | Logical value | Payload |
|---|---|---|
| MerkleDB, any K | Bytes, including empty | The same bytes |
| Ethereum, address hash of 32 bytes | Nonce and balance bytes, code digest | Nonempty bytes with a successful four-field decode |
| Ethereum, address hash followed by a slot hash, 64 bytes | Nonempty slot bytes | The same slot bytes |

The account decoder is a parameter. A successful account payload
carries its decoded fields and a path showing that this decoder
accepted these bytes. `eraseRoot` drops field 2 counting from zero.
`accountFields` checks both observations. `rootIrrelevant` shows
that changing only that field leaves the logical account alone.
The fixture decoder recognizes a sample. S4 supplies no RLP codec,
no proof that an arbitrary decoder enforces the intended format, no
storage-root computation and no reachability assumption on states.

[observe.lang](../lib/observe.lang) separates the generic bound and
nonempty Ethereum put checks from `checkedBatch_h`. The latter also
checks the mode, full point key shape and account payload. A range
prefix still has type K, including the empty prefix. `checkedPair`
validates a put or point replacement pair and erases the supplied
root. An out-of-domain query gives absence for both observations. A
bad write is refused.

[query.lang](../lib/query.lang) checks splitting at any exact length,
then `parseBytes`, `logicalQuery` and `payloadQuery` for all typed keys.
[indexed.lang](../lib/indexed.lang) specializes the single-edit laws at
each value family. `entries_h` keeps the logical key and value paired.
`iter_h` and `iter_from_h` expose full byte keys and payload bytes.
`valuesLookup` and `rowsLookup` lift the D1 results separately.
[S7 publication](ROOTS.md#logical-cells-and-rows) connects a logical
map to published account bytes. The general paths require a codec
law on canonical account fields. S7's bounded implementation checks
the stored account format and derives roots from the supplied slots.
Correcting a legacy account can change its byte observation.
The S3 program database models
R7 and R8 only. [S8](VERIFICATION.md) checks authenticated prefixes
and uses [separate worlds](COMMANDS.md) for changes to views.

S5 shares eleven definitions through [base.lang](../lib/base.lang).
Use the Makefile order, which loads that file between `view.lang`
and `keys.lang`. The [indexed reflection proof](../lib/d3/reflection-h.lang)
extends `build/views.lang` in `build/indexed.lang`. It requires a
logical value for every key of the chosen mode. An arbitrary byte
string cannot serve as a witness in every indexed family.
See [the mode-specific D3 proofs](CELLS.md#histories-for-each-mode)
for the checked choice at each key, batch equality, enumeration,
realization and the action on history classes.

## Further checks

[The CLI cases](../test/s4/) separate finite observations from false
equations and ill-typed terms. They cover the 1024 and 1025 boundaries,
long queries, invalid digests, modes, account and slot mixups, bad
scans and conflicting writes. The scalar evaluator can run byte and
mode comparisons. Compound maps and demanded dependent eliminators
remain outside its profile. See [validation](VALIDATION.md) for the
guarded gates and [transactions](TRANSACTIONS.md) for record identity.

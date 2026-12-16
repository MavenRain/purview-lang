# Publication, roots and differences

S7 covers [design sections 4 and 5](../design/DESIGN.md#4-from-logical-answers-to-authenticated-bytes).
Publication is a pure function on data. These operations do not change
a [program database](TRANSACTIONS.md), advance a revision or check
the authenticity of a page.

## Try it

Run each command from the project root with the local compiler.

```text
make build build/roots.lang build/s7/radix.lang
build/langc check build/roots.lang
build/langc evidence build/roots.lang publishedPage
build/langc evidence build/roots.lang installChanges
build/langc check build/s7/radix.lang
build/langc evidence build/s7/radix.lang ethereumLink
build/langc eval lib/d4/entries.lang rootRows 0x010000000000000000
build/langc eval-hex lib/d4/entries.lang rootRows 0x0000000000000009000000000000000000
make check-s7
```

The first evaluation gives `ok some 0x0100`. It calculated the absent
MerkleDB root. The second gives a successful framed answer whose last
32 bytes are the Ethereum empty root. A malformed mode in that same
frame gives `0x0000`. The outer failure and the inner absent MerkleDB
root are different results. See [the byte interface](#row-interface)
and [the target budgets](BYTE-TARGETS.md).

## What the checker proves

The two large programs share [S4 views](VIEWS.md), the indexed value
families and a publication library. They use different extensions.
The Makefile gives the dependency order. Check each program in its
own fresh database with the 11-definition prelude. The roots bundle
uses 501 additional slots and the trie bundle 500. Concatenating all
examples into one submission would duplicate definitions.

| Program | Contents |
|---|---|
| `build/publication.lang` | Views, well-formed logical accounts, publication, forgetting and roots |
| `build/changes.lang` | Publication, S5 finite decisions and [the D5 library](../lib/d5) |
| `build/roots.lang` | Changes, 17 executable entries and closed digest checks |
| `build/trie.lang` | Publication, the [S5 free tree](CELLS.md), radix construction and compression |
| `build/encoding.lang` | Trie and the node and account byte reference functions |
| `build/s7/radix.lang` | Encoding, concrete trees, thresholds and links to the executable |

### Logical cells and rows

`State_h h` gives a logical cell at every typed key. `Rows_h decode h`
gives an optional payload. An input payload can contain a stale storage
root. A published payload uses the slots visible in this state.
`Mode`, `K_h`, `V_h`, `Payload_h`, `State_h`, `Rows_h`, tagged roots
(`Root` / `Digest_h`) and batch mode checks (`sameMode`,
`checkedBatch_h`) come from [S4](VIEWS.md). `Db h`, mode checking when
opening a data instance and instance-indexed handles are D4/D7 design
items not supplied by S4 or S7; by design, opening a data instance stays
separate from S3 program receipts.

- A MerkleDB key is a byte list of length at most 1,024, including the
  empty key. A present value can be empty. A key can be a proper prefix
  of another stored key. Publication and erasure are identities.
- An Ethereum key is either a 32-byte address hash `a` or `a ++ s` for
  a 32-byte slot hash `s`. Both hashes are already supplied. The slot
  holds a nonempty payload. An account retains the nonce, balance and
  32-byte code hash. It has no logical storage-root field.
- `Well` is automatic for MerkleDB. For Ethereum, every present account
  must pass `canonicalAccount`. The scalars are minimal unsigned
  big-endian bytes, zero is empty, the nonce fits eight bytes and
  the balance fits 32. See [the nonce limit](https://eips.ethereum.org/EIPS/eip-2681).
  The key and nonempty checks on a generic write alone cannot establish
  these facts.

[Publication](../lib/d4/publish.lang) computes `slots m a s` by lookup
at `a ++ s`. At a present account it calls `store (slots m a)` and
restores field 2, counting from zero. It leaves a missing account
absent even if slots exist. `forget` retains only logical fields.
`canonicalize` is `publish` after `forget`. For totality on arbitrary
logical inputs the guest function maps an invalid account to absence.
The executable rejects a packet containing one.

`Codec decode` supplies an encoder into nonempty bytes and a decoding
path for every valid account and **every** replacement digest.
`AccountEncoding` in the encoding bundle expresses agreement with the
RLP byte reference. These are explicit interfaces. No theorem turns an
arbitrary decoder into an Ethereum codec.

| Checked path | Quantification and premises |
|---|---|
| `erasePublish` | For both modes, every codec, every storage function and every `Well` state, forgetting after publication recovers the state. The Ethereum proof splits on key, presence and validity. |
| `publishAgain` | For input rows whose erasure is well formed, applying `canonicalize` twice equals applying it once. Apply publication along the preceding path. |
| `publishedLookup` | Under `ByteRefl`, `ByteReflect` and `AlphabetCovers alphabet`, lookup after enumeration agrees with stored point reads if the stored rows equal their canonicalization. |
| `emptyRoots` | Both empty row traversals in one product path, independent of nonempty folds. |
| `rootCong` | Given a state path and domain witnesses at both ends, the tagged roots agree for a fixed codec, storage function and folds. `mapRoot` applies a total extension along the path. |
| `canonicalCong` | Specializes the same result to canonical trees and fixed node encoders. |

An exact model of a legacy store with stale point reads would need
both the raw map and corrected enumeration. `lookupRows` chooses the
canonical view. A logical lookup outside the mode's full-key domain
returns absence. A malformed key in a stored table is an input error.

### Which state is committed

[The root function](../lib/d4/root.lang) enumerates the published
view. MerkleDB uses all rows. Ethereum uses the published accounts
after computing a separate storage commitment per address. `RootDomain`
requires `Well` and `closedSlots` for Ethereum. Every present slot must
have a present account. The mathematical state already answers every
key. For a finite presentation the caller must also know that omitted
keys really are absent or supply the missing exterior. No scan can
infer that a download is complete.

The empty MerkleDB root is `none`. The empty Ethereum state and empty
storage have digest `Keccak256 [0x80]`, the hash of the RLP empty byte
string. The bytes are
`56e81f171bcc55a6ff8345e692c0f86e5b48e01b996cadc001622fb5e363b421`.
The Ethereum root is present. Keep the mode with a root even when two
digests happen to coincide.

There is no inverse to `rootCong` in this library. At one fixed
MerkleDB key, 33-byte values alone outnumber all possible 32-byte
digests. The test `noBinding` also exhibits equal roots under a
constant fold, and the corresponding attempted view path fails. The
merge compares cells directly. Any future shortcut that skips a
subtree on equal commitments must assume binding for the particular
mode, codec, position and commitments being compared and justify
reconstruction separately.

## Reference trees and byte rules

[Radix insertion](../lib/d4/radix.lang) uses a free tree with a
possible value and sixteen indexed edges per fork. `readInserted`
proves read after write at an arbitrary nibble path under `NibRefl`.
`preserveBranch` retains the prefix value and a different child in one
path given a negative edge comparison. [Compression](../lib/d4/compress.lang)
drops a vertex exactly when it lacks a value and has one active child.
It threads the full path even through the vertices it drops. The
encoder receives each present child and the incoming path. Neither
addresses nor insertion order enter a node's byte image.

**Hand argument for the two constructions.** Insert unique rows,
splitting each byte high nibble first. A new row follows exactly its
digits, preserving off-path branches, and sets the final value. In
a nonempty group, a vertex before the common prefix ends has no
value and just one child. The first surviving vertex carries a value
or separates at least two children. Each child repeats the argument
on the group with that next digit, one step deeper. Hence contraction
gives the longest-common-prefix tree. The native fold sorts the pieces
by path. Its first and last path give the common prefix of the entire
group by lexicographic order. Contiguous runs after a possible value
are exactly the next-digit groups. It numbers children after parents
and reads nodes in reverse order. This proves the same recurrence by
hand for well-formed rows. The general equivalence of the implementations
is not a kernel theorem.

[The guest reference](../lib/d4/encoding.lang) defines `referenceFolds`
and `referenceStorage` given byte hashes. It uses the design's key
length and the RLP length domain below 2^64. Use it with canonical
rows, coverage of the byte alphabet, valid digits, the intended
hashes, matching account encoding and correct lengths. No row count
or executable input cap enters the general paths.

- [MerkleDB node hashing](https://github.com/ava-labs/avalanchego/blob/master/x/merkledb/README.md#node-hashing)
  starts with the child count. Write each index followed by its
  32-byte child digest in ascending order. Append `00` for no value
  or `01`, the value digest length and the digest for a present value.
  Use the original bytes when shorter than 32, SHA-256 otherwise.
  Append the **full** path length in bits and its packed nibbles.
  An odd final digit occupies the high half with a zero low half.
  Integer fields use unsigned base-128 varints, low group first.
  Counts up to 16, indices up to 15 and digest lengths up to 32
  fit one byte. A 1,024-byte key has bit length 8,192 (`80 40`).
  Hash the node image with SHA-256. For the single key `ab` in hex
  and a present empty value, the image is `00 01 00 08 ab`.
- [Ethereum trie nodes](https://ethereum.org/developers/docs/data-structures-and-encoding/patricia-merkle-trie/)
  use [RLP](https://ethereum.org/developers/docs/data-structures-and-encoding/rlp/).
  A lone byte below 128 represents itself as a string. For other
  strings and lists up to 55 bytes, prefix the body length plus
  128 or 192. For longer bodies prefix the length of the minimal
  big-endian length plus 183 or 247, followed by that length.
  A leaf is a list of the hex-prefix path and the value string. A
  branch has 16 ordered links followed by the value field. Missing
  fields use the empty string. Consecutive digits before a branch
  become one extension with a path and link. The high flag digit
  is `2*terminal + odd`. An even path has a zero padding digit
  immediately after the flag. The path omits the incoming edge.
- Embed a child whose **entire list encoding** has length below 32
  directly as a list. At 32 or more write the RLP string of its
  Keccak-256 digest. Always hash the top encoding, even if short.
  Keccak-256 here has a 136-byte rate, first padding byte `01` and
  final bit `80`, which can share a byte. SHA3-256 uses a different
  suffix. Neither hash is the Poseidon2 hash of program records.
- The storage trie starts at digit zero of the 32-byte slot suffix.
  Even when the combined key has just one storage child below an
  account, retain that child's first nibble. The single-leaf path is
  `20` followed by all 32 suffix bytes. Slots hold opaque nonempty
  bytes. No extra interpretation as a scalar or second key hash is
  performed. The state trie then takes address hashes and published
  RLP account strings.

The independent [C hash definitions](../test/s7/reference.c) and
[radix oracle](../test/s7/radix.c) use separate code from the native
implementation. [Closed guest checks](../test/s7/link-laws.lang)
connect concrete reference preimages to `byteRun` for a MerkleDB
root, a storage root and an Ethereum root. These checks do not assert
collision resistance or a correspondence theorem for arbitrary inputs.

## Differences and complete replacements

In [D5](../lib/d5), `J` is any key type and `F` any value family on
`J` in the small universe. A `Cell (F k)` can be absent. A `Writes J F`
maps each key to an edit. Keeping and setting absence are separate.
`Decisions J F` supplies reflexivity and reflection for each cell
test. The library builds the byte list, checked subtype, product,
option and mode instances from `ByteRefl` and `ByteReflect`. The
executable uses exact byte equality after validation and erasure
or republication, as appropriate.

| Checked path | Result |
|---|---|
| `reconstruct` | Overlaying the effective difference from `b` to `t` on `b` returns `t`. |
| `minimal` | For any patch carrying `b` to `t`, if a cell path at `k` implies false then the patch sets `t k` there. This implication needs no decision procedure. |
| `unchanged` | Equal endpoints give both `keep` and the current cell `c k` in one path. |
| `changed` | Unequal endpoints give both `set (t k)` and `t k`, even for deletion. |
| `reconstruct_h`, `changedRows` | Reconstruct the indexed logical state and the published byte view respectively. |
| `insideCut`, `outsideCut` | Follow the target in the selected region and the receiver elsewhere. |
| `cover` | Two cuts from the same target equal one cut on the union. |
| `fromSource` | Under `Agree r c b`, overlaying the masked logical difference on `c` equals cutting it to `t`. |
| `readBack`, `publishedPage` | Recover the logical cell and prove the corresponding masked cut for the published difference at matching typed and byte keys. |
| `fitsBlock`, `keyInDomain` | Appending an equal-length block to the front of a word and its bound preserves the length check. Both key shapes fit the byte domain. |
| `installChanges` | Apply the interpreted and masked published difference to any receiver agreeing with the source in the region. The result equals the complete logical cut as a state path. |
| `finiteCover`, `converge`, `convergeAll` | Installation from any finite list of pages for a common target equals a cut on the union. Coverage gives agreement on the desired region, or a full path if every key is covered. |

The proofs compare endpoint cells. Replaying an old put of red over a
concurrent blue would write red. If the old cell already contained
red, rebase inherits blue. Similarly a prefix deletion has no effect
on a new concurrent key missing from both endpoints. A real deletion
wins over the current value. For Ethereum a slot-only change can alter
the published storage-root field and thus two published rows. The
logical difference can contain just the slot. Rebase preserves a
concurrently changed nonce and publication recomputes the root.

`publishedPage` assumes well-formed source and target, a codec and
storage function, the byte premises, source agreement **inside** the
region and a path identifying the byte key of the typed query. It
interprets the published edit by erasing the supplied field.
`installChanges` takes the matching byte key from the typed key
itself. The MerkleDB key carries its length witness. For Ethereum,
consume 32 bytes of the 1,024-byte bound for the address and another
32 for a slot, using the digest lengths. Applying the pointwise
path at each such key gives the whole-state path. The proof uses
the same validity and source-agreement hypotheses. Using published
account puts directly for a rebase could lose a nonce.

A `Page` pairs its predicate with an arbitrary representative and
agreement on that predicate. Its exterior need not agree with any
other page. Exact replacements may overlap. Mixing targets, leaving
a gap or dropping source agreement for change pages invalidates the
corresponding conclusion.

For a request from `a` through `c` certified only through `ab`, cut
only `[a, ab]` in byte order. If a complete answer contains just a
present empty value at `a`, delete `ab` and preserve `b` and `c`.
If that same put is the sole change, preserve `ab` too. See
[the examples](../test/s7/examples.lang) and the negative cases in
[test/s7](../test/s7). Sorting and merging never certify a bound,
a missing value, a page or a trusted target.

## Row interface

[The entries](../lib/d4/entries.lang) have type `Input -> Option Input`
where `Input` is `List (Fin 256)`. There are two layers.

1. `eval` accepts the **raw** input as one hex string with `0x` and
   prints `ok some 0x...` or `ok none`. `eval-hex`, IR and Wasm take
   a framed input, `u64 size` followed by exactly that many bytes.
   A malformed frame or a size above 8,192 is refused before entry.
   A framed reply is `00 00` for none or `00 01` followed by a
   length-prefixed raw answer. The answer limit is 9,216 raw bytes.
2. Inside the frame, `rows-v1` uses the following grammar. A packet
   outside the selected operation's domain gives none. This includes
   missing bytes, junk at the end, malformed fields, over-limit fields,
   duplicate keys and bad ordering. The hash entries take arbitrary
   raw bytes. There is no selector inside the packet.

```text
u64       = eight bytes, unsigned big-endian
field     = u64 byte-count, that many bytes
opt X     = 00 | 01 X
mode      = 00 (Ethereum) | 01 (MerkleDB)
digest    = 32 bytes
map X     = u64 count, count repetitions of (field key, field value of kind X)
edits X   = u64 count, count repetitions of (field key, opt (field value of kind X))
span      = opt field lower, opt field requested-upper, opt field certified-upper
exteriors = u64 count, count repetitions of (opt digest scope,
            u64 nibble-count, packed prefix, digest)
```

Only the mode, presence and option tags occupy one byte. All lengths
and counts here use `u64`. Map and edit keys are strictly increasing
in unsigned byte order, prefix first. Each input table has at most 16
entries, each key at most 1,024 bytes, each value at most 2,048 bytes.
A patch contains only writes. `00` at a listed key deletes it. Omitting
a key keeps it. A reply can contain up to 32 keys and can exceed the
input byte limit. Check the input limits again before reusing a reply.

| Kind | MerkleDB | Ethereum |
|---|---|---|
| P, payload | Any bytes | For an address, canonical RLP list `[nonce, balance, suppliedRoot, codeHash]`. For storage, nonempty bytes. |
| L, logical | Any bytes | Address list `[nonce, balance, codeHash]`. Same slots. |
| C, published | Same as P | Same shape as P with field 2 computed from the slots. |

Both account digests are exactly 32 bytes. The natural numbers in the
list are RLP strings of their minimal encodings. Zero is encoded as
`80`. Extra fields, nonminimal lengths, a leading zero, a short digest
or the wrong list shape fail. Reading P validates even the root to be
discarded. Reading L never accepts a fourth term.

The table below describes raw requests and successful raw answers.
`P`, `L` and `C` stand for a whole `map` of the indicated kind.
`M` means one mode byte for the entire request or reply. For
`logicalDelta`, `publishedChanges`, `maskDelta` and `rebaseRows`, the
ordering of multiple maps is `source`, `target` and then `current` when
present. For `replaceRows`, the ordering is `current` (receiver) first
and the in-span replacement `page` second, matching `applyChanges` and
`applyLogical`, which also take `current` first and in-span edits
second.

| Selector | Definition | Input | Answer |
|---:|---|---|---|
| 0 | `sha256` | bytes | digest |
| 1 | `keccak256` | bytes | digest |
| 2 | `forgetRows` | M P | M L |
| 3 | `publishRows` | M L | M C |
| 4 | `canonicalRows` | M P | M C |
| 5 | `rootRows` | M P | M opt digest |
| 6 | `logicalDelta` | M P (source) P (target) | M edits L |
| 7 | `publishedChanges` | M P (source) P (target) | M edits C |
| 8 | `rebaseRows` | M P (source) P (target) P (current) | M L |
| 9 | `replaceRows` | M span P (current) P (page) | M L |
| 10 | `applyChanges` | M span P (current) edits P | M L |
| 11 | `maskDelta` | M span P (source) P (target) | M edits L |
| 12 | `applyLogical` | M span P (current) edits L | M L |
| 13 | `storageRoot` | slot map, exteriors | digest in Ethereum mode |
| 14 | `rootExterior` | M P exteriors | M opt digest |
| 15 | `erasePrefix` | M P field | M L |
| 16 | `lookupRows` | M P field | opt field of kind C |

`storageRoot` has a fixed mode. Its input keys are 32-byte suffixes.
`erasePrefix` accepts any prefix up to 1,024 bytes, including empty.
Query and interval fields may be longer than a stored key, within the
packet limit. A span uses inclusive ends. An absent lower bound means
unbounded below. An absent certified upper end is legal only for an
unbounded request. Require lower <= certified <= requested for the
defined endpoints. `replaceRows` and both apply operations require the
**second** table to be in the certified interval. `maskDelta` compares
two full endpoints and filters the difference. None of these calls
establishes authenticity or checks agreement against a hidden source.

### Opaque children

Pass at most 16 exterior entries. Use an absent scope for the top trie,
including the top of `storageRoot`. Only `rootExterior` in Ethereum mode
allows a present scope. It must name an account in the supplied map.
The packed prefix has `ceil(nibble-count/2)` bytes, high nibble first
and unused low half zero. Its maximum depth is 64 for Ethereum and
2,048 for MerkleDB. Sort by scope (absent first) then prefix. Reject
overlaps between pieces, duplicate paths and noncanonical padding.

An opaque entry supplies an entire child at its **entry** depth, just
after a parent's branch digit. The digest can hide a longer path below
that depth. A root by itself uses depth zero. The fold rejects an
unexplained skip before an opaque child. A MerkleDB parent consumes the
child hash. For Ethereum the caller must supply a canonical hash link
to a child of RLP length at least 32, or expose the rows for an inline
child. A digest alone cannot prove its child's size or shape.

Adding target exterior commitments can give the full target root while
a local replacement keeps a different exterior and produces another
root. Check the supplied pieces structurally here. Binding, coverage,
the connection to a trusted root and a verified proposal from a frozen
witness remain D6 to D8 work for S8. S7 defines no proof wire format.

For the exact finite checks and outstanding obligations see
[validation](VALIDATION.md) and [the target profile](BYTE-TARGETS.md).

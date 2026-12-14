# purview-lang domain design

> Paste the domain design below the line, verbatim. Do not edit it.

This file is the only source of the core types and the core operations of
purview-lang. `SPEC.md` sections 5 and 6 cite its sections. Do not add a core
type or a core operation that this file does not give.

When the design changes, paste the new version. Then record the change as an
open item in `SPEC.md` section 9.

---

The design "An algebra of authenticated views" follows, verbatim. It is
pasted block 1 of the USER request of 2026-12-13. `docs/PLAN.md` holds the
other parts of the request and the answers of the USER.

# An algebra of authenticated views

A denotational design in Cubical Type Theory

Take an empty database. Deleting a and doing nothing give the same view. Put a in the starting database and the two batches disagree. Now commit a change and undo it. A reader can again see the original contents, yet an old proposal can fail to commit.

These examples force three different notions of equality. A view means answers to queries. A batch means how answers change for every possible input. A proposal also carries permission to attempt a particular transition. The Merkle root adds a way to authenticate answers. It cannot replace any of these three meanings.

This design follows Conal Elliott’s denotational design method. Choose a mathematical model with useful operations, then require each implementation operation to preserve the corresponding operation on meanings. The central instance here is a monoid acting on a set. We derive the monoid from one question about a single key.


## 1. Start with one lookup

Fix a set of keys K and an inhabited set of values V. Think of a key as a finite byte string, ordered lexicographically with a proper prefix first. Write none for absence and some v for presence. The empty byte string is an ordinary byte string.

Byte   = Fin 256
Bytes  = List Byte
K      = Σ k : Bytes . length k ≤ 1024
Cell V = Option V
State  = K → Cell V
empty  = λ k → none

This is exactly the ordinary MerkleDB model with V = Bytes. The write bound makes K finite, so every such function has finite support. The enormous enumeration is useful in a proof. An implementation only needs the present entries. Bounds for queries can be arbitrary byte strings. For Ethereum we will choose different value observations in §4.

Notation. = introduces a definition or a computation rule. x ≡ y abbreviates Path A x y in the type of its endpoints. A path is a term ⟨i⟩ t i on the cubical interval with specified faces at i0 and i1. PathP (λ i → A i) x y allows the type to vary. Σ is a dependent pair, Π a dependent function, × an ordinary pair, and ≃ an equivalence. We use Cubical Agda’s conventions for cubical type theory. The displays suppress inferable arguments.

For a healthy, immutable view v, choose the meaning function by asking what can distinguish it.

⟦ v ⟧ k           = the logical answer to val(v,k)
entries m         = increasing [(k,v) | m k ≡ some v]
slice I m         = filter (λ (k,v) → k ∈ I) (entries m)
⟦ iter v ⟧        = entries ⟦ v ⟧
⟦ iter_from v l ⟧ = slice [l,+∞) ⟦ v ⟧

For fixed mode and canonical values, the family of lookup answers determines the map and the map determines the complete ordered stream. Looking up a key in entries m recovers m k. A missing key gives none. Reading a page from disk can instead fail. These are different outcomes of the view API.

In cubical notation the proof of view extensionality is a program.

ext : ((k : K) → m k ≡ n k) → m ≡ n
ext p = ⟨i⟩ λ k → p k i

at : m ≡ n → (k : K) → m k ≡ n k
at p k = ⟨i⟩ p i k

A change in allocation, traversal or path compression that preserves every lookup therefore preserves every function of this map, including its canonical root. A diagnostic dump, an I/O failure or a proposal’s eligibility can reveal more. We give those observations a larger domain.

## 2. Derive the batch algebra

Fix a key k. Inspecting the three batch constructors shows that an operation either passes through the old answer or replaces it with a constant answer. Such transformations are closed under composition. This determines the type of an edit.

Edit V = keep | set (Cell V)              ≃ Option (Option V)
Patch  = K → Edit V

act keep    x = x
act (set y) x = y

ε k           = keep
(p ▷ q) k     = case q k of
                  keep  → p k
                  set y → set y
apply p m k   = act (p k) (m k)

Read p ▷ q in time order, with p first. The outer option distinguishes silence from a write. The inner option distinguishes deleting from storing a value.

| Operation | Keys affected | Edit on an affected key |
|---|---|---|
| Put x v | k ≡ x | set (some v) |
| Delete x | k ≡ x | set none |
| DeleteRange s | s is a byte prefix of k, including equality | set none |

Every other key gets keep. The empty prefix clears the map. On a map containing a, ab and b, deleting prefix a then putting ab leaves ab and b. Reversing the two operations leaves only b.

Let atom be the table and run the left-to-right action of the original list. The unique monoid morphism from the list of operations that extends atom is determined by two equations.

norm []        = ε
norm (o ∷ ops) = atom o ▷ norm ops

append : norm (xs ++ ys) ≡ norm xs ▷ norm ys
action : apply (p ▷ q) m ≡ apply q (apply p m)
fusion : apply (norm xs) m ≡ run xs m

The proof of action fixes a key and inspects the later edit. If it is keep, both sides use the earlier result. If it sets a cell, both sides return that cell. Function extensionality assembles these pointwise paths. Induction on xs gives append and fusion.

This is the central design constraint. The following two routes must agree for every starting map.

 Batch × State   ───── run ──────→  State
       │                               ↑
       │ norm × id                     │ apply
       └────────────────────────→  Patch × State

The algebra also determines exactly when parallel reordering is valid.

(ε ▷ p , p ▷ ε)          ≡ (p , p)
(p ▷ q) ▷ r              ≡ p ▷ (q ▷ r)
(p ▷ q) ▷ p              ≡ q ▷ p
(p ▷ q ≡ q ▷ p)          ↔ ∀ k → Compatible (p k) (q k)

Compatible keep    _       = ⊤
Compatible _       keep    = ⊤
Compatible (set x) (set y) = x ≡ y

Taking q = ε in the third law gives idempotence. Two writes to the same key can commute if they agree. Equal keys are only one source of interaction. A prefix deletion also touches every key below that prefix. Serial application and partitioned application owe the same successful result, including the special case of the empty prefix. Validation and iterator failures are handled before claiming this equivalence for an input.

## 3. Which histories have the same meaning?

A representation that retains every intermediate edit distinguishes too much for a batch. A representation that retains only the final view from empty distinguishes too little. The correct relation for the successful map action quantifies over all inputs.

xs ≈ ys = (m : State) → run xs m ≡ run ys m

preserve : norm xs ≡ norm ys → xs ≈ ys
reflect  : xs ≈ ys → norm xs ≡ norm ys

The first implication follows from fusion. For the converse choose any v₀ : V. Observe the action at the same key in two input maps, one everywhere absent and the other everywhere present with v₀.

| Edit | Input none | Input some v₀ |
|---|---|---|
| keep | none | some v₀ |
| set none | none | none |
| set (some v) | some v | some v |

The rows are distinguishable even if v ≡ v₀. They define a left inverse recover v₀ to apply. Thus equality on all inputs implies equality of patches. Single-key probes would also suffice, since a key’s edit can only read that key. This is a theorem about the mathematical state space. It requires no database large enough to store the second probe.

### A checked change of representation

Present histories as a higher inductive set quotient. Keep the truncation local to this type.

data Hist : 𝒰 where
  pack  : Batch → Hist
  glue  : (xs ys : Batch) → xs ≈ ys → pack xs ≡ pack ys
  trunc : (x y : Hist) (p q : x ≡ y) → p ≡ q

normal (pack xs)         = norm xs
normal (glue xs ys e i)  = reflect xs ys e i
normal (trunc x y p q i j) =
  patchSet (normal x) (normal y) (cong normal p) (cong normal q) i j

For the inverse, enumerate the keys. Emit no operation for keep, one delete for set none, and one put for set (some v). The finite enumeration need only cover the keys. Repeating the same edit at a key has no effect. This gives realize p = pack (emit keys p).

section   : (p : Patch) → normal (realize p) ≡ p
roundtrip : (z : Hist)  → realize (normal z) ≡ z

equiv : Hist ≃ Patch
u     : Hist ≡ Patch
u     = ua equiv

For a packed batch, roundtrip is glue applied to preserve of the section law. Induction into propositions extends that argument over the quotient. The Agda proof derives setness of the edits from decidable value equality and constructs the type path with Glue.

The operation moves with the representation. Put runHist z = apply (normal z). The checked path actionPath connects programs whose input types differ.

along      : (z : Hist) → PathP (λ i → u i) z (normal z)
actionPath : PathP (λ i → u i → State → State) runHist apply

action-computes : (i : 𝕀) (z : Hist) →
                  actionPath i (along z i) ≡ runHist z

At the left face we act by a history class. At the right face we act by its patch. Applying the operation to the corresponding argument gives the same transformation throughout the interval. In the companion the last proof is refl. The equivalence is between history classes and patches. Many lists represent one class, and many physical tries can represent one view.

### A finite observer

The key bound alone does not make the space of values finite in the byte-list model. Suppose a client watches key : J → K and sees only classify : V → W. Map these functions over cells and edits, preserving the two kinds of absence. Write view and project for the resulting restrictions.

project (p ▷ q)  ≡ project p ▷ project q
view (apply p m) ≡ apply (project p) (view m)

Equal observations stay equal under any common future sequence of successful edits. With n watched keys and d observable value classes, there are at most (1+d)ⁿ observed states and (2+d)ⁿ observed patches. Presence alone at one key gives two states and three edits. This quotient forgets information that a root query, rebase comparison or a new watched key may need.

## 4. From logical answers to authenticated bytes

The hash mode is chosen when opening a database and checked against the persisted header. Use a mode-indexed family. A dynamically opened database packages Σ h : Mode . Db h. A handle also belongs to a particular database instance.

Mode   = MerkleDB | Ethereum
Digest = Vec Byte 32
Root h = Option Digest

Stateₕ   = (k : Kₕ) → Option (Vₕ k)
Rowsₕ    = (k : Kₕ) → Option (Payloadₕ k)
publishₕ : Stateₕ → Rowsₕ
forgetₕ  : Rowsₕ → Stateₕ
erase-publish : (m : Stateₕ) → forgetₕ (publishₕ m) ≡ m

Here Vₕ k is the logical value at a key. Payloadₕ k is the subtype of well-formed bytes for that key, allowing a supplied account root to differ from the computed one. Coerce keys and payloads to bytes for queries and enumeration. A query outside Kₕ returns absence in this model. Keep the mode with each digest, even when two digests have identical bytes.

MerkleDB. Logical and observable bytes agree. Storing an empty value is different from deleting a key. A value at a prefix can coexist with values strictly below it.

Ethereum. On well-formed state, the key for an account is a 32-byte address hash a. A storage key is a ++ s with a 32-byte slot hash s. The full-key rules describe this domain. The generic batch check enforces the 1,024-byte limit on keys and prefixes and rejects an empty Ethereum put. That check alone does not certify account structure.

Take Kᴱ to consist of these two key shapes. A logical account value retains the fields of the RLP list except its derived storage root. A slot retains its payload. Interpret puts and range pairs by erasing the supplied account root before a logical write. Pointwise laws apply to the logical cells. The checked proofs in §§1–3 use one unrestricted value type. They make no reachability assumption about complete Ethereum states.

slots m a s = m (a ++ s)
publishᴱ m a =
  map (λ fields → encodeAccount fields (storageRoot (slots m a))) (m a)
publishᴱ m (a ++ s) = m (a ++ s)

The account formula is for account keys and the second formula is for slot keys. Absence of an account stays absence. Encoding restores field 2, counting from zero, and preserves the other fields. A slot-only change can therefore change the published bytes at two keys. Hashing updates the account value. Iteration can also correct older stored values, while point lookup reads the stored bytes. The unified byte-level view law assumes canonical stored accounts. To model a legacy store exactly, retain its raw point-read map alongside the corrected enumeration.

For well-formed data the equation forgetₕ ∘ publishₕ ≡ id follows by inspecting each key. Consequently publishₕ ∘ forgetₕ is idempotent on its domain. An account root computed from a partially downloaded set of slots can differ from the eventual full root. This distinction matters for range replacement.

### Which commitment follows from a view?

Define a canonical tree from a nonempty set of entries by taking their longest common nibble prefix, storing the value at that prefix if present, partitioning the strictly longer keys by their next nibble, and recursing on each nonempty group. Keep full paths available to the encoder. This construction admits an internal node carrying a value and uses no allocation addresses.

rootᴹ empty = none
rootᴱ empty = some (Keccak256 [0x80])

rootᴹ m = some (foldMerkleDB (canonical (entries m)))       -- m nonempty
rootᴱ m = some (MPTroot (publishedAccounts m))              -- m complete, nonempty

root-cong : (p : m ≡ n) → rootₕ m ≡ rootₕ n
root-cong p = ⟨i⟩ rootₕ (p i)

For MerkleDB, the SHA-256 preimage combines the ordered child count and index/hash pairs, the presence and length-delimited value digest, then the full path’s bit length and packed path. The value digest uses raw bytes below 32 bytes and SHA-256 from 32 bytes up.

For complete Ethereum state, apply the Ethereum Merkle Patricia trie encoding to each account’s slots and then to the accounts. The slot trie is keyed by the suffix s. Children with RLP shorter than 32 bytes are embedded. Other children are referenced by Keccak-256. The root is a digest. The combined trie has to restore the missing nibble for a lone storage child to agree with the separate storage trie. Partial storage used in proof verification also needs the external subtree commitments in §6.

The forward path root-cong is unconditional wherever rootₕ is defined. There is no term of the design that decodes arbitrary digest equality into map equality. Even one fixed key can carry more distinct byte strings than there are digests. At the Rust boundary, a shortcut that relies on equal hashes needs a binding assumption for the commitments compared in that execution.

## 5. Differences, rebase and replacement

Three operations can all produce a new view from an old one. Their treatment of keys omitted from the input determines which operation to use.

| Input | Meaning of omission |
|---|---|
| A batch interpreted as a patch | Inherit the starting cell |
| A difference from old to proposed | Keep the current cell if the original endpoints agreed |
| A complete range of pairs | Delete omitted keys inside the covered interval and keep those outside |

### The effective difference

For decidable cell equality the least patch taking b to t, ordered by inclusion of its writes, is forced pointwise.

Δ b t k = if b k ≡ t k then keep else set (t k)

reconstruct : apply (Δ b t) b ≡ t
minimal     : apply p b ≡ t → (b k ≡ t k → ⊥) → p k ≡ set (t k)
rebase b t c = apply (Δ b t) c

unchanged : b k ≡ t k → rebase b t c k ≡ c k
changed   : (b k ≡ t k → ⊥) → rebase b t c k ≡ t k

When the endpoints disagree at k, inheriting would give the wrong result. The only possible constant is t k. When the endpoints agree, the empty edit suffices. This also proves minimality. The difference stream traverses the two tries and can skip subtrees with matching hashes, subject to the binding assumption.

Suppose the old map has a ↦ red. One proposal puts red at a again. A competitor commits blue there first.

| Operation performed on the new head | Result at a |
|---|---|
| Replay the original put | red |
| Rebase by the effective difference | blue |

Likewise, deleting a prefix from the old map cannot generate a deletion for a key that first appeared under that prefix in the concurrent head. For an actual disagreement, the proposal’s new cell wins, including deletion.

Rebase happens by comparing stored endpoints. In Ethereum mode it drops reconstructed account puts whose sole difference is the derived storage root. On canonical data, this implements Δ on logical account fields and slots. A changed slot survives the rebase without overwriting an independently changed nonce. The account tests exercise this distinction. Change-proof generation uses the published endpoint differences, which can still contain that account put.

### An interval of complete answers

Let R be a predicate on keys. Proof intervals are inclusive with optional lower and upper bounds. Interpret a sorted, unique list of pairs inside R as a map t with missing cells absent. Interpret a change list as a patch p with missing edits equal to keep.

cut R b t k  = if R k then t k else b k
mask R p k   = if R k then p k else keep
Agree R x y  = (k : K) → R k ≡ true → x k ≡ y k

inside  : Agree R (cut R b t) t
outside : R k ≡ false → cut R b t k ≡ b k
cover   : cut S (cut R b t) t ≡ cut (R ∪ S) b t

from-source : Agree R c b →
              apply (mask R (Δ b t)) c ≡ cut R c t

These are logical cell equations. The range merge creates a proposal denoting cut. Its ordered merge iterator can skip unchanged pairs. Supplying sorted, in-range entries is a precondition for this law. The method does not authenticate those entries.

The last law explains why a receiver that has already synchronized some other interval can still apply a new page. It suffices to agree with the starting revision within this page. Repeated use of cover proves convergence for any finite family of pages certified against the same target whose union covers the desired keys. Overlap is harmless for exact replacements. Reordering pages from different targets has no such guarantee.

## 6. What does a proof prove?

There are three things here. A claim is a type about a target map. A witness is a finite collection of nodes, values and digests. A verifier is a fallible program receiving a trusted digest and hash mode from its caller. Only the claim is a cubical proposition. Distinct byte strings can support the same claim.

Fix a complete, canonical target t and put T = publishₕ t. Intervals I and R below describe requested and certified keys. PrefixOf I R means that R has the same lower bound and an upper bound no greater than that of I.

Point t k x      = Path (Option Bytes) (T k) x
Range t I R xs   = PrefixOf I R × Path (List (Bytes × Bytes)) (slice R T) xs
Change t I R c p = PrefixOf I R × InRange p R × Agree R (apply p c) t

Here c is the receiver’s logical base, p the interpreted point edits, and InRange p R means that p is keep outside R. In an Ethereum page we erase the derived account field before comparing logical cells. Boundary evidence supplies the commitments for slots outside the page. The final logical state need only agree with t on the covered region.

One can specify verifier soundness uniformly. A request q includes its mode and any local base. A reply a includes its certified bounds when applicable.

Soundₕ verify Claim =
  (t : Stateₕ) (d : Digest) (q : Requestₕ) (w : Wire) (a : Answer q) →
  rootₕ t ≡ some d →
  BindingForThisCheck h t q w →
  verify h d q w ≡ ok a →
  Claim t q a

BindingForThisCheck excludes collisions or ambiguous encodings among the relevant value and node preimages. It does not assert that the verifier is correct. Correct validation, reconstruction and interpretation of the covered keys are separate obligations. This signature specifies the theorem one would have to prove about Rust. Agda proves the consequences of an established agreement, without assuming that arbitrary bytes supply one.

### Single keys

Point t k (some v) means inclusion. Point t k none means exclusion. Generation follows the search path, including a diverging terminal when appropriate. Verification authenticates the optional value digest and checks the supplied answer. An absent key in a nonempty trie can have a valid proof. Ordinary single-key generation on an empty trie returns ProofError::Empty.

The separate eth_get_proof export takes already-hashed account and slot keys. It produces Ethereum MPT-RLP proof nodes and preserves input slot order. Absent accounts use zero scalar fields and the conventional empty hashes. The exporter handles an empty trie as absent and rejects the other mode.

### Range pages

For a requested interval I, generation takes a prefix of slice I T. A bounded left edge is proved even if that key is absent. If more entries remain, the proof anchors at the last returned key. On exhaustion it uses the requested right bound, if any. A bounded interval can have no entries in a nonempty trie. A reversed interval fails. An unbounded request on an empty trie gives RangeProofOnEmptyTrie.

Verification checks the mode, strict ordering, bounds, edge evidence, listed values and reconstructed root. It returns a ProvenRange. A terminal strictly beyond the last pair can prove an open upper edge. The inclusive result can conservatively stop earlier. The range structure wrapper additionally checks the supplied item limit and calls this full verifier.

Use the returned interval for replacement. The requested upper bound alone gives no authority to delete keys beyond the established coverage. Consider a < ab < b < c. The receiver has four red values. The target contains just ab ↦ blue and c ↦ blue. A one-pair answer to [a,c] certifies [a,ab].

| Result | a | ab | b | c |
|---|---|---|---|---|
| Receiver before merge | red | red | red | red |
| Replace [a,ab] with the page | absent | blue | red | red |
| Replace [a,c] with the same page | absent | blue | absent | absent |
| After all certified replacements | absent | blue | absent | blue |

The second row is the correct intermediate state. The third has lost the receiver’s value at c before the replacement for it arrived.

### Change pages

Generation resolves the end revision first, then the start revision. If both are missing the end error wins. It enumerates the published differences in key order within the request, emitting only puts and single-key deletes. The target supplies both boundary proofs. Even an unbounded request can have an end proof at the last operation.

The change verifier takes an end digest and the current local map. It does not require the start revision to remain available. The following dependent types express the information gained at each step. w names the same frozen proof throughout.

structure : (w : Wire) → Result Error (Context h d I w)
candidate : (w : Wire) → (c : Stateₕ) → Result Error (ProposalFrom c w)
finish    : (w : Wire) → Context h d I w →
            (c : Stateₕ) → ProposalFrom c w → Result Error Unit

1. Structural checks establish mode, size, key order, limits and boundary consistency. Prefix deletes are disallowed. The right edge can narrow to the last operation, including a trailing deletion proved absent.
2. Apply the point edits to the latest committed base c, creating a proposal. Its contents may include unrelated local keys outside the page.
3. Recompute the target commitment from the candidate’s interior and the proof’s exterior. With no boundaries the verifier compares the whole candidate root. With boundaries it reconciles paths and collapses extra branches on a temporary fork. The fork is used for checking. The proposal keeps the local exterior.

The useful conclusion is agreement of the result. A verified reply need not be the unique smallest diff from a particular historical source. Structure alone cannot justify an empty change list. The following consequence is checked for arbitrary masks and maps.

checked-page : Agree R (apply (mask R p) c) t →
               apply (mask R p) c ≡ cut R c t

When every edit lies inside R, masking preserves p. The conclusion then covers the actual proposal. For Ethereum, partial storage tests explain why a bytewise comparison of recomputed account roots would be too strong. If the proposal is later rebased, it acquires a different base. To reuse the original claim one must re-establish agreement on R or verify again.

### The meaning of boundary reconstruction

Why can the candidate’s entire root differ from the trusted digest? Form a mathematical map u by taking the candidate inside R and the trusted target everywhere else. The verifier can use the boundary witnesses to stand for that exterior. This map describes what the digest calculation must mean. It is never an input the receiver needs to download.

x = apply (mask R p) c                  -- candidate to publish
u = cut R t x                            -- map to authenticate

Binds u t = rootₕ u ≡ rootₕ t → u ≡ t

verified-cut : Binds u t →
               computed ≡ rootₕ u →
               computed ≡ rootₕ t →
               x ≡ cut R c t

The premises concern binding for this pair, correctness of reconstruction, and acceptance, respectively. Compose the inverse of the second path with the third. Binding yields u ≡ t. On covered keys the definition of cut also gives x k ≡ u k. These paths give Agree R x t, so checked-page finishes the proof. The checked derivation is conditional. The Rust-specific work is to justify the reconstruction equation, including Ethereum’s account boundary cases, and the binding premise for the execution.

### Page size, continuation and encoding

The ordinary item collector uses at most min(limit, 65536) items, interpreting an absent limit as unbounded. It stops before crossing the 5 MiB encoded-item budget after the first item. A first item is kept even if oversized. This makes progress on honest nonempty streams possible. Serialization can still fail. Wire framing has a 32-byte header and one zstd frame with a 6 MiB decoded-body cap. The separate sized builder is internal at this revision.

Both range continuation and change continuation can resume at lastItemKey ++ [0x00] with the original end. This is the immediate successor among finite byte strings. It is a query bound, even when it exceeds the insertion limit. An empty list, no end proof, or reaching the upper bound can yield completion. The helpers can also request an extra page to establish an empty suffix. Trust change completion only after root verification. The continuation cursor and the inclusive endpoint that authorizes replacement serve different purposes.

## 7. A database is a changing family of views

Queries on a held view are functions of its contents. Commands can change which views are available and which transitions are legal. Give a command a meaning as a relation on worlds, so fresh identities, scheduling choices and error results are explicit.

Parent   = committed RevId | pending PropId
Revision = RevId × Stateₕ
Proposal = PropId × Parent × Stateₕ × Stateₕ      -- base and proposed contents

Worldₕ = record
  head      : Revision
  recent    : NonEmptyList Revision
  index     : Digest ⇀ Revision
  archive   : Digest ⇀ Stateₕ
  proposals : List Proposal
  held      : Handle ⇀ Stateₕ
  rights    : FinSet PropId
  storage   : Persistenceₕ

Cmdₕ A = Worldₕ → Result Error A → Worldₕ → hProp

⇀ denotes a partial map. A held view pins a snapshot. A right records an unconsumed proposal handle. The proposal registry can retain an entry after the handle is dropped. The head is the last recent revision. A proposal’s base is the immutable content of its parent when it was built. The graph of parent links is acyclic. Equal roots need not imply equal identities.

Composition is relational sequencing with error propagation. Write ∥_∥₋₁ for propositional truncation, hiding intermediate witnesses. The result types are sets. The two summands below represent success of the first step and propagation of its error.

return a w z w′ = (z ≡ ok a) × (w′ ≡ w)
(c >>= f) w z w′ =
  ∥ (Σ a w₁ . c w (ok a) w₁ × f a w₁ z w′)
  + (Σ e . c w (error e) w′ × (z ≡ error e)) ∥₋₁

A failure can have a resulting world. In particular, a verification attempt may have built a proposal before failing. These are laws of completed calls. A blocked writer need not have a completed outcome.

### Reading and constructing views

| Call | Meaning of success |
|---|---|
| db.root_hash() | Public root of the current head |
| revision(d) | A committed view selected by the lookup policy below |
| view(d) | First matching registered proposal, with committed lookup as fallback |
| db.propose(xs) | Capture the head, allocate a fresh proposal and right, leave that head unchanged |
| p.propose(ys) | Capture p as a pending parent and use its proposed contents |
| p.view() | An immutable read handle without the commit right |
| reconstruct(v,xs) | A new read-only view using a committed or reconstructed base |

Every successful child construction satisfies the same content equation.

contents (child v xs) ≡ apply (norm xs) (contents v)
contents (child (child v xs) ys) ≡ contents (child v (xs ++ ys))

Here child abstracts over proposal construction and linear reconstruction on eligible parents. The second law follows from append and action. It compares contents only. A nested proposal still depends on its parent and consuming a reconstructed view creates no commit right.

Committed lookup tries the memory index, then synthesizes the Ethereum empty view for its default digest, then consults the optional root store. Otherwise it can return RevisionNotFound. MerkleDB’s empty root is none, so it supplies no digest to this interface. General lookup tries proposals first. The dynamic committed-view adapter maps a missing committed revision to ok none.

A limit on recent revisions is a retention policy. A live reference can prevent reaping. A held view or descendant can remain readable even when a fresh lookup would fail. This is why held, recent and index are separate components.

### Publishing a proposal

Assume a healthy worker, an owned proposal p and head (i,c). Take b and t from the captured base and proposed contents. Decide eligibility before comparing candidate roots.

| Parent at decision time | Ordinary commit | Commit with rebase |
|---|---|---|
| pending q | ParentNotLatest | ParentNotCommitted |
| committed j, j ≠ i | ParentNotLatest | Build a fresh candidate rebase b t c on i |
| committed i | Candidate t | Candidate t |

Parent identity is process-local. In the history (i,A) → (j,B) → (k,A), a proposal off i is stale at k even if every lookup and the root agree. Precisely this round trip is tested.

For an eligible candidate u, the commit decision compares internal optional node roots. A match reuses the current revision and identity. Otherwise the manager schedules persistence and installs a fresh revision with contents u. The logical interpretation of the equal-root shortcut uses the binding assumption in §4. A genuine no-op therefore leaves other proposals on i eligible.

The commit call consumes its handle. On success cleanup removes the committed candidate, drops unreferenced proposals and reparents its surviving direct children to the resulting revision. This includes the reuse case. A stale rebase constructs a new proposal. Reparenting matches the specific proposal that committed, so it cannot be inferred for children of the stale original from a content path alone.

The head decision is serialized. Cleanup follows release of the head lock. Model these as separate steps when studying races. The table describes a decision at its observed parent and head. It makes no schedule or fairness guarantee.

update xs = do
  p ← propose xs
  r ← readRoot p
  commit p
  return r

This derived operation returns the root of its own successful proposal, even if another commit wins the next instant. It can fail if its parent goes stale before commit.

### Exactly when does a verified page survive rebase?

This is a consequence of the model. Let the verified proposal be cut R b t. Between verification and commit the head becomes d. Rebase preserves the page precisely when the new head still agrees at every covered key the proposal left unchanged.

Stable R b t d =
  (k : K) → R k ≡ true →
  b k ≡ t k → d k ≡ t k

stable-suffices : Stable R b t d →
  rebase b (cut R b t) d ≡ cut R d t
stable-necessary :
  Agree R (rebase b (cut R b t) d) t →
  Stable R b t d

Outside R the proposal inherits the new head. Inside R it restores every changed key, while an unchanged key inherits the head. Those three cases prove sufficiency. Necessity follows by observing any unchanged key. The earlier inside law connects the two statements.

For example, the base has a ↦ red and ab ↦ red. A page certifies a ↦ red and ab ↦ blue. Its effective patch writes only ab. If a concurrent commit changes a to blue, rebase leaves both keys blue. The original page claim now fails. A concurrent change at ab alone would be overwritten. This gives a sharper condition than disjoint key ranges, with no claim that the Rust API tests it.

### Visibility, persistence and errors

An abstract persistence record keeps a visible commit sequence, a frontier of completed writes, pending work and worker status. A successful nontrivial commit advances visibility. A background write can advance the frontier past several submissions by writing the latest one. Backpressure can delay another commit. Intermediate revisions need not each be present in the archive.

Successful close requests persistence of the latest head, joins the worker and checks its result. Under successful storage and reopening with the same mode, the design requires the reopened head to have the closed contents. The identity can change. Dropping without close does not give that contract. Crash recovery and power-loss guarantees require separate storage assumptions.

Use the error sum at the boundary. In particular, ok none, a missing revision, a malformed proof and a deferred persistence failure carry different information. A fallible iterator may expose a prefix of successful pairs and then an error. The ordered-stream equation in §1 concerns complete successful reads. The map model deliberately abstracts from physical dumps, consistency checks, timing, counters and metric registration.

## 8. What the implementation owes the model

Let Repₕ r m mean that the concrete view r exposes the logical state m in mode h. For canonical stores this includes successful point and stream agreement with publishₕ m. Let RepWorld also relate identities, pending rights, lookup availability and persistence. A successful implementation of batch construction should give the following commuting square, expressed as a path in the observation type.

construct-law :
  Repₕ r m → validₕ xs → construct r xs ≡ ok r′ →
  Repₕ r′ (apply (norm xs) m)

observe-law :
  Repₕ r m → readAll r ≡ ok rows → rootOf r ≡ d →
  Path (List (Bytes × Bytes) × Root h)
       (rows , d)
       (entries (publishₕ m) , rootₕ m)

For a command, every completed implementation transition from a related world must have a matching result and related successor allowed by Cmdₕ. For the wire verifier, the corresponding theorem is Soundₕ from §6. These are the points where implementation evidence is needed. The checked algebra makes them independent of the choice of normal form.

### Reproduce the checks

The two companion files use only built-ins from Agda 2.8.0.2. Both declare --safe --cubical. Run this command in their directory.

agda --no-libraries --ignore-all-interfaces --warning=error FirewoodExamples.agda

The examples import the full proof module. The command type-checks both files and rebuilds the interfaces of the built-ins. No standard library or external Cubical library is required.

| Checked result | Where to look in Firewood.agda |
|---|---|
| Monoid action, last edit and exact commutation criterion | Maps.action, last-wins, commute, must-agree |
| Serial execution, normalization, both directions of observational equality | Programs.append, fusion, preserve, reflect |
| Higher inductive quotient and finite presentation | Hist, Induction, Quotient.Inverse, Language.Finite |
| Univalence and the action along the path | ChangeOfCoordinates, actionPath, action-computes |
| Preservation by smaller observers | Observe.project-then, observe, future |
| Covered keys, frame, convergence and dependent transport of agreement | inside, outside, checked-page, cover, vary-target |
| Authentication given binding and reconstruction | Authentication.authenticated, verified-cut |
| Reconstructing differences and rebasing | Differences.reconstruct, minimal, changed, unchanged, from-source |
| Survival of a verified page under rebase | stable-suffices, stable-necessary, example lost-agreement |
| Healthy commit decision | Publish.decide, different-parent, trivial |

The checked examples use a four-key alphabet and two distinct values. The general proofs quantify over their stated types. They do not execute Rust or prove a correspondence with file I/O, Ethereum encoding, hashing, concurrency or the proof codec.

The design rule. Forget an edit history down to a patch when the observation is its action. Forget a patch down to a view when the starting map is fixed. Keep the parent identity when asking to commit, and keep the verified coverage when replacing a range.

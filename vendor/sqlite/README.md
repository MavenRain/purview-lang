# SQLite 3.54.1

These are the unmodified amalgamation and header from `vendor/sqlite`
in errand-lang at `6e2f63ef95ab55cdcb1518089db327af6e8160a0`. The
same two blobs occur in notary-lang at
`e8525837a989aade988044e7cbcaf7fa7da13442`. The upstream copyright
disclaimer and dedication are retained in the sources.

| Uncompressed file | Git blob |
|---|---|
| `sqlite3.c` | `ac7549011639e3f1df0b6ef6faf85760a2d2292e` |
| `sqlite3.h` | `30d431bc34ae21b25cb1906ca0b88cbb5d2b3ac2` |

The archives preserve exact source bytes, including upstream whitespace.
Regenerate each from a verified checkout with `gzip -n -9 -c`. From
the Purview root, `make build` expands them into `build/sqlite` and
checks the two uncompressed hashes in [SHA256SUMS](SHA256SUMS) before
compiling. Neither sibling repository is a build dependency.

The [Makefile](../../Makefile) sets `SQLITE_THREADSAFE=0`,
`SQLITE_OMIT_LOAD_EXTENSION`, `SQLITE_DQS=0`,
`SQLITE_DEFAULT_MEMSTATUS=0` and `SQLITE_DISABLE_INTRINSIC`. Keep
library use serialized within each process. The main and sanitizer
builds use this source with the same flags. See [validation](../../docs/VALIDATION.md)
for the mixed-mode lock comparison and [transactions](../../docs/TRANSACTIONS.md)
for reader, writer and export behavior.

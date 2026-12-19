# Purview and its separate S1 comparison, built with TinyCC.
TCC ?= tcc
CC ?= cc
CFLAGS = -std=c99 -Wall -Werror -Isrc
CLANG_FLAGS = -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only -Isrc
FRONT = src/front/base.c src/front/lexer.c src/front/parser.c src/front/front.c src/front/eval.c src/front/check.c src/front/lower.c
TARGET = src/wasm.c
SRC = src/main.c $(FRONT) $(TARGET)
FRONT_TOOL = test/fronttool.c $(filter-out src/front/front.c src/front/lower.c,$(FRONT))
HEADERS = $(wildcard src/*.h src/front/*.h)
BYTES = src/bytes/hash.c src/bytes/tree.c src/bytes/data.c
PAGES = src/bytes/page.c src/bytes/commands.c
WASM_CC ?= /opt/homebrew/opt/llvm@22/bin/clang
WASM_LD ?= wasm-ld
WASM_FLAGS = --target=wasm32 -mcpu=mvp -Oz -std=c99 -ffreestanding -fno-builtin \
             -fno-vectorize -fno-slp-vectorize -fno-unroll-loops -fno-jump-tables -Wall -Wextra -Werror
WASM_OBJECTS = $(patsubst src/bytes/%.c,build/wasm/%.o,src/bytes/run.c src/bytes/export.c $(BYTES))
PAGE_OBJECTS = $(patsubst src/bytes/%.c,build/page-wasm/%.o,src/bytes/run.c src/bytes/export.c \
               src/bytes/hash.c src/bytes/tree.c $(PAGES))
KERNEL = src/front/base.c src/front/lexer.c src/front/parser.c $(wildcard src/kernel/*.c) $(BYTES) $(PAGES)
AGENT = $(wildcard src/agent/*.c)
KH = $(wildcard src/kernel/*.h src/bytes/*.h src/agent/*.h) $(HEADERS)
CORE = $(filter-out src/kernel/main.c,$(KERNEL))
RECORDS = src/db/fr.c src/db/poseidon2.c src/db/record.c
PROOFS = $(RECORDS) src/db/proof.c src/db/replay.c
STORE = $(PROOFS) src/db/store.c
DATABASE = $(STORE) src/db/program.c src/db/snapshot.c src/db/candidate.c src/db/publish.c src/db/query.c src/db/export.c
SQLITE_FLAGS = -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_DQS=0 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_DISABLE_INTRINSIC
DBFLAGS = -DPURVIEW_KERNEL -Ibuild/sqlite
DBH = $(wildcard src/db/*.h)
IR_WASM = src/target/ir.c src/target/binary.c src/target/verify.c src/target/launch.c
BYTE_TARGET = src/target/byte-ir.c src/target/byte-entry.c src/target/byte-decode.c \
              src/target/byte-exec.c src/target/byte-wasm.c
T1 = $(IR_WASM) src/target/entry.c src/target/command.c $(BYTE_TARGET)
T1H = $(wildcard src/target/*.h) build/bytes.inc build/pages.inc
T1_CASES = test/target/commands.cases
T2 = src/target/js.c src/target/js-host.c
T2H = build/js-common.inc build/js-scalar.inc build/js-bytes.inc
T2_CASES = test/js/commands.cases
T3 = src/target/evm.c src/target/evm-gas.c src/target/evm-check.c src/target/evm-run.c
T3_CASES = test/evm/commands.cases
EVM_ORACLE = test/evm/engine.c test/evm/oracle.c
EVM_LIMITS = test/evm/limits.c src/kernel/machine.c src/target/ir.c src/target/byte-ir.c $(BYTES) $(PAGES) $(T3)
EVM_DEPS = $(EVM_ORACLE) test/evm/engine.h test/evm/oracle.h test/evm/samples.h test/js/vectors.h $(CORE) $(KH) $(T1) $(T1H) $(T3) $(PROOFS) $(DBH) build/sqlite/sqlite3.h build/prelude.c Makefile
EVM_DRIVER = $(EVM_ORACLE) $(CORE) $(IR_WASM) $(BYTE_TARGET) src/target/entry.c $(T3) $(PROOFS) build/prelude.c
S7_DATA = test/s7/cases.c test/s7/reference.c test/s7/model.c test/s7/radix.c
S8_DATA = test/s8/points.c test/s8/pages.c test/s8/limits.c test/s8/product.c \
          test/s8/storage.c test/s8/world.c test/s7/reference.c test/s7/radix.c
S8_HEADERS = test/s8/model.h test/s7/checks.h
S7_CASES = $(wildcard test/s7/*.cases)
S7_EXAMPLES = build/s7/examples.lang $(patsubst test/%,build/%,$(wildcard test/s7/no-*.lang))
S7_FILES = build/roots.lang build/s7/radix.lang build/s7/byte-lookup.lang $(S7_EXAMPLES)
S8_CASES = $(wildcard test/s8/*.cases)
S8_PROGRAMS = $(addprefix build/s8/,verified.lang changes.lang stability.lang \
                commands.lang children.lang correspondence.lang collection.lang boundaries.lang)
S8_NEGATIVE = $(patsubst test/%,build/%,$(wildcard test/s8/no-*.lang))
S8_FILES = $(S8_PROGRAMS) $(S8_NEGATIVE)
WASMTIME_PREFIX ?= /opt/homebrew
WASMTIME_CFLAGS ?= -isystem $(WASMTIME_PREFIX)/include
WASMTIME_LIBS ?= -L$(WASMTIME_PREFIX)/lib -lwasmtime
CASES = $(wildcard test/kernel/*.cases)
KEYS = lib/view.lang lib/base.lang lib/keys.lang lib/coverage.lang
VIEWS = $(KEYS) lib/entries.lang lib/order.lang \
        lib/increasing.lang lib/lex.lang lib/slice.lang lib/patch.lang lib/batch.lang \
        lib/partition.lang lib/effects.lang lib/input.lang lib/mode.lang lib/observe.lang \
        lib/query.lang lib/indexed.lang
VIEW_CASES = $(wildcard test/s4/*.cases)
VIEW_SUFFIXES = $(filter-out test/s4/cases.lang test/s4/bad-case-%.lang,$(wildcard test/s4/*.lang))
VIEW_FILES = $(patsubst test/s4/%.lang,build/s4/%.lang,$(VIEW_SUFFIXES))
FINITE = $(addprefix lib/finite/,sets.lang quotient.lang change.lang words.lang finite.lang \
           image.lang observer.lang retraction.lang twist.lang context.lang summary.lang)
CELLS = lib/base.lang $(FINITE) $(addprefix lib/cells/,cells.lang substitution.lang free-quotient.lang \
          free-laws.lang follow.lang dual.lang coextension.lang demand.lang machine.lang \
          dual-quotient.lang co-map.lang toggle.lang dual-tests.lang tick-entry.lang \
          drive.lang window.lang equations.lang turn.lang interact.lang maps.lang)
HISTORY = $(KEYS) $(FINITE) lib/entries.lang lib/patch.lang lib/batch.lang \
          $(addprefix lib/d3/,reflection.lang separate.lang emit.lang history.lang moving.lang \
            watch.lang stability.lang watch-hom.lang watch-observer.lang presence.lang \
            tags.lang history-view.lang forget.lang presence-entry.lang) lib/finite/binary.lang \
          lib/d3/monitor.lang lib/d3/class-ops.lang lib/d3/monitor-watch.lang \
          lib/d3/infinite.lang lib/d3/bytes-set.lang lib/d3/watch-moving.lang lib/d3/bounds.lang
INDEXED = build/views.lang lib/finite/sets.lang \
          $(addprefix lib/d3/,reflection.lang reflection-h.lang point-h.lang batch-h.lang \
            emit-h.lang bytes-set.lang cover-h.lang set-h.lang) \
          lib/finite/quotient.lang lib/finite/change.lang \
          $(addprefix lib/d3/,history-h.lang moving-h.lang watch.lang watch-h.lang)
S5_CASES = $(wildcard test/s5/*.cases)
PUBLICATION = build/views.lang $(addprefix lib/d4/,publish.lang erase.lang publish-laws.lang \
              root.lang root-laws.lang)
CHANGES = build/publication.lang lib/finite/sets.lang \
          $(addprefix lib/d5/,difference.lang difference-laws.lang cut.lang cut-laws.lang \
            cover.lang cover-laws.lang decisions.lang modes.lang mode-laws.lang \
            page.lang page-laws.lang)
S5_SOURCES = $(wildcard test/s5/cells/*.lang test/s5/history/*.lang test/s5/indexed/*.lang)
S5_FILES = build/cells.lang build/history.lang build/indexed.lang $(patsubst test/%,build/%,$(S5_SOURCES))
SAN_DIR ?= build/sanitize
SAN = $(CC) $(CFLAGS) -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer

.PHONY: build check check-kernel check-clang check-sanitize check-dashes kit kit-run clean check-db check-db-cli
.PHONY: check-records check-replay check-store check-transactions check-isolation check-rename check-corpus check-integrity
.DELETE_ON_ERROR:

build: build/langc

# Cross-compile only the fixed primitive library. TinyCC builds the
# compiler, loader and execution machine. No compiler runs at export.
build/wasm/%.o: src/bytes/%.c $(wildcard src/bytes/*.h) Makefile
	mkdir -p build/wasm
	$(WASM_CC) $(WASM_FLAGS) -c $< -o $@

build/bytes.wasm: $(WASM_OBJECTS) Makefile
	$(WASM_LD) --strip-all --compress-relocations --no-entry --export=run --export-memory \
	  --stack-first -z stack-size=40960 --initial-memory=65536 --max-memory=65536 -o $@.tmp $(WASM_OBJECTS)
	mv $@.tmp $@

build/page-wasm/%.o: src/bytes/%.c $(wildcard src/bytes/*.h) Makefile
	mkdir -p build/page-wasm
	$(WASM_CC) $(WASM_FLAGS) -DPV_PAGES -fstack-usage -c $< -o $@

build/pages.wasm: $(PAGE_OBJECTS) Makefile
	$(WASM_LD) --strip-all --compress-relocations --no-entry --export=run --export-memory \
	  --stack-first -z stack-size=40960 --initial-memory=65536 --max-memory=65536 -o $@.tmp $(PAGE_OBJECTS)
	mv $@.tmp $@

build/pages.inc: build/pages.wasm test/s8/template.sha256 gen/embed.c
	shasum -a 256 -c test/s8/template.sha256
	$(TCC) -run gen/embed.c $< $@

.PHONY: check-js-pins
check-js-pins:
	shasum -a 256 -c test/js/template.sha256

build/js-%.inc: src/target/js/%.mjs test/js/template.sha256 gen/embed.c | check-js-pins
	mkdir -p build
	$(TCC) -run gen/embed.c $< $@

build/bytes.inc: build/bytes.wasm test/s7/template.sha256 gen/embed.c
	shasum -a 256 -c test/s7/template.sha256
	$(TCC) -run gen/embed.c $< $@

# Purview checks one source in dependency order. A database can also
# add the individual files in this order. No implicit domain imports.
build/views.lang: $(VIEWS) Makefile
	mkdir -p build
	cat $(VIEWS) > $@

build/publication.lang: $(PUBLICATION) Makefile
	cat $(PUBLICATION) > $@

build/changes.lang: $(CHANGES) Makefile
	cat $(CHANGES) > $@

build/roots.lang: build/changes.lang lib/d4/entries.lang lib/d4/vectors.lang
	cat $^ > $@

build/trie.lang: build/publication.lang lib/d4/radix.lang lib/d4/compress.lang lib/d4/trie-laws.lang
	cat $^ > $@

build/encoding.lang: build/trie.lang lib/d4/encoding.lang
	cat $^ > $@

build/s7/encoding.lang build/s7/byte-lookup.lang: build/s7/%.lang: build/encoding.lang test/s7/%.lang
	mkdir -p build/s7
	cat $^ > $@

build/s7/radix.lang: build/s7/encoding.lang test/s7/radix.lang test/s7/link-data.lang test/s7/link-laws.lang
	mkdir -p build/s7
	cat $^ > $@

$(S7_EXAMPLES): build/s7/%.lang: build/changes.lang test/s7/fixtures.lang test/s7/%.lang
	mkdir -p build/s7
	cat $^ > $@

.PHONY: check-roots-db check-s7 check-s7-db-cli check-hash-reference
check-s7-db-cli: build/records build/langc build/kernel-cli
	build/records
	build/kernel-cli build/langc --database test/db/s7/cli.cases

check-roots-db: build/records build/views build/roots.lang build/s7/radix.lang
	build/records
	build/views roots
	build/views trie

check-hash-reference: build/s7-reference
	build/s7-reference

check-s7: check-hash-reference build/bytes.wasm build/langc build/kernel-cli $(S7_FILES) build/target-client build/s7-native build/s7-decode build/s7-compare
	wasm-validate build/bytes.wasm
	build/kernel-cli build/langc $(S7_CASES)
	build/s7-native
	build/s7-decode
	build/target-client build/langc --bytes
	build/s7-compare

build/s4/%.lang: build/views.lang test/s4/%.lang
	mkdir -p build/s4
	cat $^ > $@

# Each S8 bundle uses the common 11-definition prelude and at most
# 501 user slots. The command model has no byte execution limit.
S8_BASE = $(filter-out lib/lex.lang lib/increasing.lang lib/slice.lang lib/effects.lang,$(VIEWS)) \
          lib/finite/sets.lang lib/d5/difference.lang
S8_CUT = lib/d5/difference-laws.lang lib/d5/cut.lang lib/d5/cut-laws.lang
S8_D4 = lib/d4/publish.lang lib/d4/erase.lang lib/d4/root.lang
S8_VERIFY = $(S8_D4) $(addprefix lib/d6/,region.lang check.lang review.lang scheme.lang request.lang)
S8_CHANGE = $(S8_BASE) $(S8_CUT) $(S8_VERIFY) lib/d3/point-h.lang \
  $(addprefix lib/d6/,edits.lang terminals.lang change.lang)
S8_BATCH = $(addprefix lib/d3/,reflection.lang reflection-h.lang point-h.lang batch-h.lang)
S8_WORLD = lib/d7/commands.lang lib/d7/world.lang
build/s8/collection.lang: $(S8_BASE) $(S8_CUT) lib/d6/region.lang \
  lib/d6/collection.lang lib/d6/continuation.lang test/s8/plan-edges.lang
build/s8/verified.lang: build/views.lang lib/finite/sets.lang lib/d5/difference.lang $(S8_CUT) \
  $(S8_VERIFY) lib/d4/publish-laws.lang lib/d6/point.lang lib/d6/range.lang lib/d6/install.lang \
  lib/d6/reply.lang lib/d6/answer-range.lang
build/s8/changes.lang: $(S8_CHANGE) \
  $(addprefix lib/d6/,stages.lang reconstruct.lang reply.lang answer-change.lang)
build/s8/boundaries.lang: $(S8_CHANGE) \
  test/s8/edge-check.lang test/s8/empty-check.lang test/s8/boundaries.lang
build/s8/stability.lang: $(S8_BASE) $(S8_CUT) lib/d5/decisions.lang \
  lib/d7/stability.lang lib/d7/concurrent.lang
build/s8/commands.lang: $(S8_BASE) $(S8_WORLD) \
  $(addprefix lib/d7/,actions.lang lookup.lang persistence.lang registry.lang cleanup.lang decision.lang commit.lang update.lang) \
  lib/d7/reopen.lang
build/s8/children.lang: $(S8_BASE) $(S8_WORLD) $(S8_BATCH) \
  $(addprefix lib/d7/,children.lang actions.lang registry.lang construct.lang) lib/d8/world.lang \
  lib/d7/update.lang lib/d8/compose.lang
build/s8/correspondence.lang: $(S8_BASE) $(S8_CUT) lib/d7/world.lang $(S8_BATCH) \
  lib/d7/children.lang $(S8_D4) lib/d6/check.lang lib/d6/scheme.lang lib/d8/view.lang lib/d8/observe.lang
$(S8_PROGRAMS): Makefile
	mkdir -p $(@D)
	cat $(filter %.lang,$^) > $@
build/s8/no-structure.lang build/s8/no-swap.lang build/s8/no-repin.lang \
  build/s8/no-root-identity.lang build/s8/no-decoder.lang: build/s8/changes.lang
build/s8/no-owner.lang build/s8/no-revision.lang build/s8/no-right.lang \
  build/s8/no-mode.lang build/s8/no-public.lang: build/s8/commands.lang
build/s8/no-stable.lang: build/s8/stability.lang
build/s8/no-cursor.lang: build/s8/collection.lang
build/s8/no-completion.lang: build/s8/correspondence.lang
build/s8/no-collapse.lang: build/s8/children.lang
$(S8_NEGATIVE): build/s8/%.lang: test/s8/%.lang
	cat $(filter build/%.lang,$^) $(filter test/%.lang,$^) > $@

.PHONY: check-s8 check-s8-db-cli check-s8-programs
check-s8-db-cli: build/records build/langc build/kernel-cli
	build/records
	build/kernel-cli build/langc --database test/db/s8/cli.cases

# Separate from the six reference database runs in the default gate.
check-s8-programs: build/records build/views $(S8_PROGRAMS)
	build/records
	build/views verified
	build/views changes
	build/views stability
	build/views commands
	build/views children
	build/views correspondence
	build/views collection
	build/views boundaries

check-s8: build/langc build/kernel-cli $(S8_FILES) build/pages.wasm build/target-client \
          build/s8-native build/s8-manager build/s8-decode build/s8-compare
	wasm-validate build/pages.wasm
	build/kernel-cli build/langc $(S8_CASES)
	build/s8-native
	build/s8-manager
	build/s8-decode
	build/target-client build/langc --pages
	build/s8-compare

# Leave room for the reductions on the two long lists.
build/s4/length.lang: lib/view.lang test/s4/length.lang Makefile
	mkdir -p build/s4
	cat lib/view.lang test/s4/length.lang > $@

.PHONY: check-views
check-views: build/langc build/kernel-cli build/views.lang $(VIEW_FILES)
	build/kernel-cli build/langc $(VIEW_CASES)

# Each bundle is a separate program. Keep database slots and conversion
# work bounded by loading just the dependencies of that application.
build/cells.lang: $(CELLS) Makefile
build/history.lang: $(HISTORY) Makefile
build/indexed.lang: $(INDEXED) Makefile
build/cells.lang build/history.lang build/indexed.lang:
	mkdir -p build
	cat $(filter %.lang,$^) > $@

build/s5/cells/%.lang: build/cells.lang test/s5/cells/%.lang
	mkdir -p $(@D)
	cat $^ > $@
build/s5/history/%.lang: build/history.lang test/s5/history/%.lang
	mkdir -p $(@D)
	cat $^ > $@
build/s5/indexed/%.lang: build/indexed.lang test/s5/indexed/%.lang
	mkdir -p $(@D)
	cat $^ > $@

# Refuse a bad consumer only after checking its example producer.
build/s5/cells/bad-extra.lang build/s5/cells/bad-noset.lang build/s5/cells/bad-unsupported.lang: \
  build/s5/cells/bad-%.lang: build/s5/cells/drop.lang test/s5/cells/bad-%.lang
	mkdir -p $(@D)
	cat $^ > $@
build/s5/cells/bad-follow.lang build/s5/cells/bad-handler.lang: \
  build/s5/cells/bad-%.lang: build/s5/cells/follow-cases.lang test/s5/cells/bad-%.lang
	mkdir -p $(@D)
	cat $^ > $@
build/s5/history/bad-class.lang build/s5/history/bad-duplicate.lang build/s5/history/bad-unreachable.lang: \
  build/s5/history/bad-%.lang: build/s5/history/class-watch.lang test/s5/history/bad-%.lang
	mkdir -p $(@D)
	cat $^ > $@
build/s5/history/bad-coordinate.lang: build/s5/history/watch-size.lang test/s5/history/bad-coordinate.lang
	mkdir -p $(@D)
	cat $^ > $@
build/s5/history/both-orders.lang: build/history.lang lib/order.lang test/s5/history/both-orders.lang
	mkdir -p $(@D)
	cat $^ > $@
build/s5/indexed/bad-eth-prefix.lang build/s5/indexed/bad-eth-short.lang: \
  build/s5/indexed/bad-%.lang: build/s5/indexed/eth-updates.lang test/s5/indexed/bad-%.lang
	mkdir -p $(@D)
	cat $^ > $@

.PHONY: check-cells
check-cells: build/langc build/kernel-cli $(S5_FILES)
	build/kernel-cli build/langc $(S5_CASES)

build/domain.c: domain/domain.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c domain/domain.lang build/domain.c

build/prelude.c: kernel/prelude.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c $< $@

build/langc: $(KERNEL) $(AGENT) $(KH) $(DATABASE) $(DBH) $(T1) $(T1H) $(T2) $(T2H) $(T3) build/prelude.c build/sqlite3.o Makefile
	$(TCC) $(CFLAGS) $(DBFLAGS) -o $@ build/sqlite3.o $(KERNEL) $(AGENT) $(DATABASE) $(T1) $(T2) $(T3) build/prelude.c

.PHONY: check-agent
check-agent: build/langc build/agent-surface build/agent-mcp build/agent-examples
	build/agent-surface build/langc json
	build/agent-surface build/langc fmt
	build/agent-examples build/langc
	build/agent-mcp build/langc

build/agent-examples: test/agent/examples.c test/agent/driver.h build/sqlite3.o Makefile
	$(TCC) $(CFLAGS) $(DBFLAGS) -o $@ $< build/sqlite3.o

build/agent-mcp: test/agent/mcp.c test/agent/driver.h test/agent/pages.h test/s7/reference.c test/s7/checks.h build/sqlite3.o Makefile
	$(TCC) $(CFLAGS) $(DBFLAGS) -o $@ $< test/s7/reference.c build/sqlite3.o

build/agent-surface: test/agent/surface.c test/agent/driver.h build/sqlite3.o Makefile
	$(TCC) $(CFLAGS) $(DBFLAGS) -o $@ $< build/sqlite3.o

# No Wasmtime dependency in the compiler or the isolated kit.
build/target-limits build/target-decoder: build/target-%: test/target/%.c $(IR_WASM) $(T1H) $(KH) $(DBH) src/kernel/machine.c Makefile
	mkdir -p build
	$(TCC) $(CFLAGS) -DPURVIEW_KERNEL -o $@ $< $(IR_WASM) src/kernel/machine.c

build/target-client: test/target/client.c test/js/files.h test/evm/files.h Makefile
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $<

build/s7-reference: test/s7/native.c test/s7/checks.h $(S7_DATA) Makefile
	mkdir -p build
	$(TCC) $(CFLAGS) -DREFERENCE_ONLY -o $@ $< $(S7_DATA)

build/s7-native: test/s7/native.c test/s7/checks.h $(S7_DATA) $(BYTES) $(KH) Makefile
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $< $(S7_DATA) $(BYTES)

build/s7-decode: test/s7/decode.c test/s7/checks.h $(KH) $(T1H) src/target/byte-decode.c Makefile
	$(TCC) $(CFLAGS) -DPURVIEW_KERNEL -o $@ $< src/target/byte-decode.c

build/s7-compare: test/s7/compare.c test/js/vectors.h test/evm/oracle.h test/s7/checks.h $(S7_DATA) $(CORE) $(KH) $(T1) $(T1H) $(PROOFS) $(DBH) build/sqlite/sqlite3.h build/prelude.c Makefile
	$(TCC) $(CFLAGS) $(DBFLAGS) $(WASMTIME_CFLAGS) -o $@ $< $(S7_DATA) $(CORE) $(BYTE_TARGET) \
	  src/target/ir.c src/target/entry.c $(PROOFS) build/prelude.c $(WASMTIME_LIBS)

build/s8-manager: test/s8/manager.c $(BYTES) src/bytes/commands.c $(KH) Makefile
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $< $(BYTES)

build/s8-native: test/s8/native.c $(S8_DATA) $(S8_HEADERS) $(BYTES) $(PAGES) $(KH) Makefile
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $< $(S8_DATA) $(BYTES) $(PAGES)

build/s8-decode: test/s8/decode.c $(S8_HEADERS) $(KH) $(T1H) src/target/byte-decode.c Makefile
	$(TCC) $(CFLAGS) -DPURVIEW_KERNEL -o $@ $< src/target/byte-decode.c

build/s8-compare: test/s7/compare.c test/js/vectors.h test/evm/oracle.h $(S8_HEADERS) $(S8_DATA) $(CORE) $(KH) $(T1) $(T1H) $(PROOFS) $(DBH) build/sqlite/sqlite3.h build/prelude.c Makefile
	$(TCC) $(CFLAGS) $(DBFLAGS) $(WASMTIME_CFLAGS) -DTEST_PAGES -o $@ $< $(S8_DATA) $(CORE) $(BYTE_TARGET) \
	  src/target/ir.c src/target/entry.c $(PROOFS) build/prelude.c $(WASMTIME_LIBS)

build/target-compare: test/target/compare.c test/js/vectors.h test/evm/oracle.h $(CORE) $(KH) $(T1) $(T1H) $(PROOFS) $(DBH) build/sqlite/sqlite3.h build/prelude.c Makefile
	$(TCC) $(CFLAGS) $(DBFLAGS) $(WASMTIME_CFLAGS) -o $@ $< $(CORE) $(IR_WASM) src/target/entry.c $(PROOFS) build/prelude.c $(WASMTIME_LIBS)

.PHONY: check-target
check-target: build/langc build/kernel-cli build/target-decoder build/target-limits build/target-client build/target-compare build/views.lang build/cells.lang build/history.lang
	build/target-decoder
	build/target-limits
	build/kernel-cli build/langc $(T1_CASES)
	build/target-client build/langc
	build/target-compare

.PHONY: check-js check-js-files
check-js-files: build/langc build/kernel-cli build/target-client build/history.lang build/cells.lang
	build/kernel-cli build/langc $(T2_CASES)
	build/target-client build/langc --js

# The three independent Wasm suites remain callable without Node.
# In this pass each oracle also supplies the exact inputs, IR and answers.
check-js: check-js-files build/target-compare build/s7-compare build/s8-compare build/views.lang
	node test/js/compare.mjs build/langc scalar build/target-compare
	node test/js/compare.mjs build/langc rows build/s7-compare
	node test/js/compare.mjs build/langc pages build/s8-compare

build/evm-limits: $(EVM_LIMITS) test/evm/samples.h $(KH) $(T1H) $(DBH) Makefile
	$(TCC) $(CFLAGS) -DPURVIEW_KERNEL -o $@ $(EVM_LIMITS)

build/evm-scalar: test/target/compare.c $(EVM_DEPS)
	$(TCC) $(CFLAGS) $(DBFLAGS) $(WASMTIME_CFLAGS) -DTEST_EVM -o $@ $< $(EVM_DRIVER) $(WASMTIME_LIBS)

build/evm-rows: test/s7/compare.c test/s7/checks.h $(S7_DATA) $(EVM_DEPS)
	$(TCC) $(CFLAGS) $(DBFLAGS) $(WASMTIME_CFLAGS) -DTEST_EVM -o $@ $< $(S7_DATA) $(EVM_DRIVER) $(WASMTIME_LIBS)

build/evm-pages: test/s7/compare.c $(S8_HEADERS) $(S8_DATA) $(EVM_DEPS)
	$(TCC) $(CFLAGS) $(DBFLAGS) $(WASMTIME_CFLAGS) -DTEST_EVM -DTEST_PAGES -o $@ $< $(S8_DATA) $(EVM_DRIVER) $(WASMTIME_LIBS)

.PHONY: check-evm-pins check-evm-files check-evm
check-evm-pins:
	shasum -a 256 -c test/evm/engine.sha256

check-evm-files: build/langc build/kernel-cli build/target-client build/evm-limits
	build/evm-limits
	build/kernel-cli build/langc $(T3_CASES)
	build/target-client build/langc --evm

check-evm: check-evm-pins check-evm-files build/evm-scalar build/evm-rows build/evm-pages build/views.lang build/cells.lang build/history.lang
	node test/js/compare.mjs build/langc fixtures build/evm-scalar
	node test/js/compare.mjs build/langc words build/evm-scalar
	node test/js/compare.mjs build/langc scalar build/evm-scalar
	node test/js/compare.mjs build/langc rows build/evm-rows
	node test/js/compare.mjs build/langc pages build/evm-pages

build/maps: test/kernel/maps.c src/kernel/dim.c src/kernel/dim.h probe/directed.c probe/lattice.c probe/models.h
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ test/kernel/maps.c src/kernel/dim.c

build/machine: test/kernel/machine.c src/kernel/machine.c src/kernel/machine.h
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ test/kernel/machine.c src/kernel/machine.c

build/evidence: test/kernel/evidence.c $(KERNEL) $(KH) Makefile
	mkdir -p build
	$(TCC) $(CFLAGS) -DPURVIEW_KERNEL -o $@ $< $(filter-out src/kernel/main.c,$(KERNEL))

build/records: test/db/records.c $(CORE) $(KH) $(RECORDS) $(DBH) build/prelude.c Makefile
	mkdir -p build
	$(TCC) $(CFLAGS) -DPURVIEW_KERNEL -o $@ $< $(CORE) $(RECORDS) build/prelude.c

check-records: build/records
	build/records

build/replay: test/db/replay.c $(CORE) $(KH) $(PROOFS) $(DBH) Makefile
	mkdir -p build
	$(TCC) $(CFLAGS) -DPURVIEW_KERNEL -o $@ $< $(CORE) $(PROOFS)

check-replay: build/replay
	build/replay

build/sqlite/sqlite3.%: vendor/sqlite/sqlite3.%.gz
	mkdir -p build/sqlite
	gzip -dc $< > $@.tmp
	mv $@.tmp $@

build/sqlite3.o: build/sqlite/sqlite3.c build/sqlite/sqlite3.h vendor/sqlite/SHA256SUMS Makefile
	shasum -a 256 -c vendor/sqlite/SHA256SUMS
	$(TCC) $(SQLITE_FLAGS) -c -o $@ $<

build/store: test/db/store.c test/db/temp.h $(CORE) $(KH) $(STORE) $(DBH) build/sqlite3.o Makefile
	$(TCC) $(CFLAGS) $(DBFLAGS) -o $@ build/sqlite3.o $< $(CORE) $(STORE)

check-store: build/store
	build/store

DB_TESTS = transactions isolation rename corpus integrity
DB_ALL = $(DB_TESTS) views
$(addprefix build/,$(DB_ALL)): build/%: test/db/%.c test/db/temp.h $(CORE) $(KH) $(DATABASE) $(DBH) build/prelude.c build/sqlite3.o Makefile
	$(TCC) $(CFLAGS) $(DBFLAGS) -o $@ build/sqlite3.o $< $(CORE) $(DATABASE) build/prelude.c

check-transactions: build/transactions
	build/transactions

check-isolation: build/isolation
	build/isolation

check-rename: build/rename
	build/rename

check-corpus: build/corpus
	build/corpus

check-integrity: build/integrity
	build/integrity

build/kernel-cli: test/kernel/cli.c test/db/temp.h Makefile
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $<

build/kit/build/langc: $(SRC) $(HEADERS) build/domain.c Makefile
	mkdir -p build/kit/build
	$(TCC) $(CFLAGS) -o $@ $(SRC) build/domain.c

build/kit/test build/kit/examples:
	mkdir -p build/kit
	ln -s ../../$(@F) $@

kit: build/kit/build/langc build/kit/test build/kit/examples build/fronttool
	$(MAKE) -C build/kit -f ../../Makefile kit-run

build/fronttool: $(FRONT_TOOL) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/fronttool $(FRONT_TOOL)

check-clang: build/domain.c build/prelude.c build/sqlite3.o build/bytes.inc build/pages.inc $(T2H)
	$(CC) $(CLANG_FLAGS) $(DBFLAGS) $(KERNEL) $(AGENT) $(DATABASE) build/prelude.c test/kernel/*.c test/db/*.c test/agent/*.c
	$(CC) $(CLANG_FLAGS) $(DBFLAGS) $(WASMTIME_CFLAGS) $(T1) $(T2) test/target/*.c test/s7/*.c
	$(CC) $(CLANG_FLAGS) $(DBFLAGS) $(WASMTIME_CFLAGS) -DTEST_PAGES test/s8/*.c test/s7/compare.c
	$(CC) $(CLANG_FLAGS) $(DBFLAGS) $(WASMTIME_CFLAGS) -DTEST_EVM $(T3) test/evm/*.c test/target/compare.c test/s7/compare.c
	$(CC) $(CLANG_FLAGS) $(DBFLAGS) $(WASMTIME_CFLAGS) -DTEST_EVM -DTEST_PAGES test/s7/compare.c
	$(CC) $(CLANG_FLAGS) $(XFLAGS) src/execution/*.c test/execution/*.c
	$(CC) $(CLANG_FLAGS) -DREFERENCE_ONLY test/s7/native.c $(S7_DATA)
	$(CC) $(CLANG_FLAGS) $(SRC) build/domain.c
	$(CC) $(CLANG_FLAGS) $(FRONT_TOOL)

kit-run:
	sh test/gate.sh
	sh test/review.sh
	../../build/fronttool

check-kernel: build/langc build/maps build/machine build/evidence build/kernel-cli
	build/maps
	build/machine
	build/evidence
	build/kernel-cli build/langc $(CASES)

check-db-cli: build/langc build/kernel-cli
	build/kernel-cli build/langc --database test/db/cli.cases

.PHONY: check-views-db
check-views-db: build/records build/views build/views.lang
	build/records
	build/views

.PHONY: check-cells-db
check-cells-db: build/records build/views build/cells.lang build/history.lang build/indexed.lang build/kernel-cli build/langc
	build/records
	build/kernel-cli build/langc --database test/db/s5/cli.cases
	build/views cells
	build/views history
	build/views indexed

# No test opens a database until the wire vectors pass.
check-db: build/langc build/kernel-cli build/records build/replay build/store $(addprefix build/,$(DB_TESTS))
	build/records
	build/replay
	build/store
	build/transactions
	build/integrity
	build/rename
	build/isolation
	build/corpus
	build/kernel-cli build/langc --database test/db/cli.cases

check-dashes:
	@status=0; rg -n -g '!design/DESIGN.md' '\x{2013}|\x{2014}' . || status=$$?; \
	if [ "$$status" -eq 0 ]; then echo "FAIL: an em-dash or en-dash is in the repository"; exit 1; \
	elif [ "$$status" -ne 1 ]; then exit "$$status"; fi

check: check-clang check-kernel check-db check-s7-db-cli check-s8-db-cli check-views check-views-db check-cells check-cells-db check-target check-s7 check-s8 check-js check-evm check-roots-db kit check-execution check-dashes check-agent

# S11 is an offline reference experiment. No execution-proof object
# is linked into langc, the target launchers or the S1 kit.
XDIR ?= build/execution
XCC ?= $(TCC) $(CFLAGS)
XFLAGS = $(DBFLAGS) -Itest
XREADER = $(addprefix src/execution/,field.c sha.c wire.c air.c verify.c)
XPROVER = src/execution/trace.c src/execution/polynomial.c
XTEST = $(addprefix test/execution/,main.c entry.c wire.c math.c poly.c trace.c proof.c)
XIDEAL = $(addprefix test/execution/,ideal.c bounds.c simulate.c ideal-check.c)
XDRIVER = $(CORE) $(PROOFS) build/prelude.c $(IR_WASM) $(BYTE_TARGET) src/target/entry.c $(T2) $(T3)
XSTUDY = test/execution/cancun-build.c test/execution/cancun-machine.c \
         src/target/evm-gas.c src/target/ir.c src/kernel/machine.c
XHEAD = $(wildcard src/execution/*.h test/execution/*.h) src/bytes/internal.h Makefile
XBASE = $(XREADER) src/bytes/hash.c
XDEPS = $(XHEAD) $(KH) $(DBH) $(T1H) build/sqlite/sqlite3.h

$(XDIR)/test: $(XTEST) $(XREADER) $(XPROVER) src/execution/bind.c src/execution/prove.c $(XDRIVER) $(XDEPS) $(T2H)
	mkdir -p $(@D)
	$(XCC) $(XFLAGS) -o $@ $(filter %.c,$^)

$(XDIR)/replay: test/execution/replay.c $(XBASE) $(XHEAD)
	mkdir -p $(@D)
	$(XCC) -o $@ $(filter %.c,$^)

$(XDIR)/ideal: $(XIDEAL) $(XBASE) src/execution/polynomial.c $(XHEAD)
	mkdir -p $(@D)
	$(XCC) -o $@ $(filter %.c,$^)

$(XDIR)/faults: test/execution/faults.c src/execution/prove.c $(XBASE) $(XPROVER) $(XSTUDY) $(XDEPS)
	mkdir -p $(@D)
	$(XCC) $(XFLAGS) -o $@ $(filter-out src/execution/prove.c,$(filter %.c,$^))

$(XDIR)/cancun: test/execution/cancun.c $(XBASE) $(XSTUDY) $(XDEPS)
	mkdir -p $(@D)
	$(XCC) $(XFLAGS) -o $@ $(filter %.c,$^)

$(XDIR)/engine: test/execution/cancun-geth.c $(XBASE) $(XSTUDY) $(XDEPS) test/evm/engine.c test/evm/engine.h test/evm/samples.h
	mkdir -p $(@D)
	$(XCC) $(XFLAGS) -o $@ $(filter-out test/evm/engine.c,$(filter %.c,$^))

$(XDIR)/vectors.bin: $(XDIR)/test test/execution/addition.lang kernel/prelude.lang
	$(XDIR)/test vectors > $@

.PHONY: check-execution check-execution-vectors check-execution-engine check-execution-bytes
check-execution-vectors: $(XDIR)/vectors.bin
	shasum -a 256 -c test/execution/vectors.sha256 < $<

check-execution: check-execution-vectors $(XDIR)/replay $(XDIR)/ideal $(XDIR)/cancun $(XDIR)/faults
	$(XDIR)/test
	$(XDIR)/replay $(XDIR)/vectors.bin
	$(XDIR)/ideal $(XDIR)/vectors.bin
	$(XDIR)/cancun $(XDIR)/vectors.bin
	$(XDIR)/faults $(XDIR)/vectors.bin

check-execution-engine: check-evm-pins check-execution-vectors $(XDIR)/engine
	$(XDIR)/engine $(XDIR)/vectors.bin

check-execution-bytes: check-execution-vectors
	$(CC) $(CFLAGS) -O2 -o $(XDIR)/replay-fast test/execution/replay.c $(XBASE)
	$(XDIR)/replay-fast $(XDIR)/vectors.bin --each-byte

SAN_CORE = $(patsubst %.c,$(SAN_DIR)/%.o,$(CORE))
SAN_T1 = $(patsubst %.c,$(SAN_DIR)/%.o,$(T1) $(T2) $(T3))
SAN_DB = $(patsubst %.c,$(SAN_DIR)/%.o,$(DATABASE) build/prelude.c) $(SAN_DIR)/sqlite3.o
SAN_TESTS = $(addprefix $(SAN_DIR)/,records replay store $(DB_ALL))

$(SAN_DIR)/sqlite3.o: build/sqlite3.o
	mkdir -p $(SAN_DIR)
	$(SAN) -w $(SQLITE_FLAGS) -c build/sqlite/sqlite3.c -o $@

$(SAN_CORE) $(SAN_T1) $(filter-out $(SAN_DIR)/sqlite3.o,$(SAN_DB)): $(SAN_DIR)/%.o: %.c $(KH) $(DBH) $(T1H) $(T2H) build/sqlite/sqlite3.h Makefile
	mkdir -p $(@D)
	$(SAN) $(DBFLAGS) -c $< -o $@

$(SAN_TESTS): $(SAN_DIR)/%: test/db/%.c test/db/temp.h $(SAN_CORE) $(SAN_DB)
	$(SAN) $(DBFLAGS) -o $@ $< $(SAN_CORE) $(SAN_DB)

check-sanitize: check-evm-pins $(SAN_TESTS) $(SAN_T1) build/views.lang $(VIEW_FILES) $(S5_FILES) $(S7_FILES) $(S8_FILES)
	mkdir -p $(SAN_DIR)
	$(SAN) $(DBFLAGS) -o $(SAN_DIR)/langc src/kernel/main.c $(AGENT) $(SAN_CORE) $(SAN_DB) $(SAN_T1)
	$(SAN) $(DBFLAGS) -o $(SAN_DIR)/agent-surface test/agent/surface.c $(SAN_DIR)/sqlite3.o
	$(SAN_DIR)/agent-surface $(SAN_DIR)/langc json
	$(SAN_DIR)/agent-surface $(SAN_DIR)/langc fmt
	$(SAN) $(DBFLAGS) -o $(SAN_DIR)/agent-examples test/agent/examples.c $(SAN_DIR)/sqlite3.o
	$(SAN_DIR)/agent-examples $(SAN_DIR)/langc
	$(SAN) $(DBFLAGS) -o $(SAN_DIR)/agent-mcp test/agent/mcp.c test/s7/reference.c $(SAN_DIR)/sqlite3.o
	$(SAN_DIR)/agent-mcp $(SAN_DIR)/langc
	$(SAN) $(DBFLAGS) -o $(SAN_DIR)/target-decoder test/target/decoder.c $(IR_WASM) src/kernel/machine.c
	$(SAN) $(DBFLAGS) -o $(SAN_DIR)/target-limits test/target/limits.c $(IR_WASM) src/kernel/machine.c
	$(SAN) $(DBFLAGS) -o $(SAN_DIR)/target-client test/target/client.c
	$(SAN) -DPURVIEW_KERNEL -o $(SAN_DIR)/evm-limits $(EVM_LIMITS)
	$(SAN) $(DBFLAGS) $(WASMTIME_CFLAGS) -DTEST_EVM -o $(SAN_DIR)/target-compare test/target/compare.c $(EVM_ORACLE) $(SAN_CORE) $(SAN_DB) $(SAN_T1) $(WASMTIME_LIBS)
	$(SAN) -DREFERENCE_ONLY -o $(SAN_DIR)/s7-reference test/s7/native.c $(S7_DATA)
	$(SAN) -o $(SAN_DIR)/s7-native test/s7/native.c $(S7_DATA) $(BYTES)
	$(SAN) $(DBFLAGS) -o $(SAN_DIR)/s7-decode test/s7/decode.c src/target/byte-decode.c
	$(SAN) $(DBFLAGS) $(WASMTIME_CFLAGS) -DTEST_EVM -o $(SAN_DIR)/s7-compare test/s7/compare.c $(S7_DATA) $(EVM_ORACLE) $(SAN_CORE) $(SAN_DB) $(SAN_T1) $(WASMTIME_LIBS)
	$(SAN) -o $(SAN_DIR)/s8-native test/s8/native.c $(S8_DATA) $(BYTES) $(PAGES)
	$(SAN) -o $(SAN_DIR)/s8-manager test/s8/manager.c $(BYTES)
	$(SAN) $(DBFLAGS) -o $(SAN_DIR)/s8-decode test/s8/decode.c src/target/byte-decode.c
	$(SAN) $(DBFLAGS) $(WASMTIME_CFLAGS) -DTEST_EVM -DTEST_PAGES -o $(SAN_DIR)/s8-compare \
	  test/s7/compare.c $(S8_DATA) $(EVM_ORACLE) $(SAN_CORE) $(SAN_DB) $(SAN_T1) $(WASMTIME_LIBS)
	$(SAN) -DPURVIEW_KERNEL -o $(SAN_DIR)/evidence test/kernel/evidence.c $(SAN_CORE)
	$(SAN) -o $(SAN_DIR)/machine test/kernel/machine.c src/kernel/machine.c
	$(SAN) -o $(SAN_DIR)/maps test/kernel/maps.c src/kernel/dim.c
	$(SAN) -o $(SAN_DIR)/cli test/kernel/cli.c
	$(SAN_DIR)/maps
	$(SAN_DIR)/machine
	$(SAN_DIR)/evidence
	$(SAN_DIR)/cli $(SAN_DIR)/langc $(CASES)
	$(SAN_DIR)/cli $(SAN_DIR)/langc $(VIEW_CASES)
	$(SAN_DIR)/cli $(SAN_DIR)/langc $(S5_CASES)
	$(SAN_DIR)/target-decoder
	$(SAN_DIR)/target-limits
	$(SAN_DIR)/cli $(SAN_DIR)/langc $(T1_CASES)
	$(SAN_DIR)/target-client $(SAN_DIR)/langc
	node test/js/compare.mjs $(SAN_DIR)/langc scalar $(SAN_DIR)/target-compare
	$(SAN_DIR)/cli $(SAN_DIR)/langc $(S7_CASES)
	wasm-validate build/bytes.wasm
	$(SAN_DIR)/s7-reference
	$(SAN_DIR)/s7-native
	$(SAN_DIR)/s7-decode
	$(SAN_DIR)/target-client $(SAN_DIR)/langc --bytes
	node test/js/compare.mjs $(SAN_DIR)/langc rows $(SAN_DIR)/s7-compare
	$(SAN_DIR)/cli $(SAN_DIR)/langc $(S8_CASES)
	wasm-validate build/pages.wasm
	$(SAN_DIR)/s8-native
	$(SAN_DIR)/s8-manager
	$(SAN_DIR)/s8-decode
	$(SAN_DIR)/target-client $(SAN_DIR)/langc --pages
	node test/js/compare.mjs $(SAN_DIR)/langc pages $(SAN_DIR)/s8-compare
	$(SAN_DIR)/cli $(SAN_DIR)/langc $(T2_CASES)
	$(SAN_DIR)/target-client $(SAN_DIR)/langc --js
	$(SAN_DIR)/evm-limits
	$(SAN_DIR)/cli $(SAN_DIR)/langc $(T3_CASES)
	$(SAN_DIR)/target-client $(SAN_DIR)/langc --evm
	node test/js/compare.mjs $(SAN_DIR)/langc fixtures $(SAN_DIR)/target-compare
	node test/js/compare.mjs $(SAN_DIR)/langc words $(SAN_DIR)/target-compare
	$(SAN_DIR)/records
	$(SAN_DIR)/replay
	$(SAN_DIR)/store
	$(SAN_DIR)/transactions
	$(SAN_DIR)/integrity
	$(SAN_DIR)/rename
	$(SAN_DIR)/isolation
	$(SAN_DIR)/corpus
	$(SAN_DIR)/views
	$(SAN_DIR)/cli $(SAN_DIR)/langc --database test/db/cli.cases
	$(SAN_DIR)/cli $(SAN_DIR)/langc --database test/db/s5/cli.cases
	$(SAN_DIR)/cli $(SAN_DIR)/langc --database test/db/s7/cli.cases
	$(SAN_DIR)/cli $(SAN_DIR)/langc --database test/db/s8/cli.cases
	$(SAN_DIR)/views cells
	$(SAN_DIR)/views history
	$(SAN_DIR)/views indexed
	$(SAN_DIR)/views roots
	$(SAN_DIR)/views trie
	$(MAKE) XDIR=$(SAN_DIR)/execution XCC="$(SAN)" check-execution

clean:
	rm -rf build

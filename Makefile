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
KERNEL = src/front/base.c src/front/lexer.c src/front/parser.c $(wildcard src/kernel/*.c)
KH = $(wildcard src/kernel/*.h) $(HEADERS)
CORE = $(filter-out src/kernel/main.c,$(KERNEL))
RECORDS = src/db/fr.c src/db/poseidon2.c src/db/record.c
PROOFS = $(RECORDS) src/db/proof.c src/db/replay.c
STORE = $(PROOFS) src/db/store.c
DATABASE = $(STORE) src/db/program.c src/db/snapshot.c src/db/candidate.c src/db/publish.c src/db/query.c src/db/export.c
SQLITE_FLAGS = -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_DQS=0 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_DISABLE_INTRINSIC
DBFLAGS = -DPURVIEW_KERNEL -Ibuild/sqlite
DBH = $(wildcard src/db/*.h)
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
S5_SOURCES = $(wildcard test/s5/cells/*.lang test/s5/history/*.lang test/s5/indexed/*.lang)
S5_FILES = build/cells.lang build/history.lang build/indexed.lang $(patsubst test/%,build/%,$(S5_SOURCES))
SAN_DIR ?= build/sanitize
SAN = $(CC) $(CFLAGS) -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer

.PHONY: build check check-kernel check-clang check-sanitize check-dashes kit kit-run clean check-db check-db-cli
.PHONY: check-records check-replay check-store check-transactions check-isolation check-rename check-corpus check-integrity

build: build/langc

# Purview checks one source in dependency order. A database can also
# add the individual files in this order. No implicit domain imports.
build/views.lang: $(VIEWS) Makefile
	mkdir -p build
	cat $(VIEWS) > $@

build/s4/%.lang: build/views.lang test/s4/%.lang
	mkdir -p build/s4
	cat $^ > $@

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

build/langc: $(KERNEL) $(KH) $(DATABASE) $(DBH) build/prelude.c build/sqlite3.o Makefile
	$(TCC) $(CFLAGS) $(DBFLAGS) -o $@ build/sqlite3.o $(KERNEL) $(DATABASE) build/prelude.c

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

check-clang: build/domain.c build/prelude.c build/sqlite3.o
	$(CC) $(CLANG_FLAGS) $(DBFLAGS) $(KERNEL) $(DATABASE) build/prelude.c test/kernel/*.c test/db/*.c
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

check: check-clang check-kernel check-db check-views check-views-db check-cells check-cells-db kit check-dashes

SAN_CORE = $(patsubst %.c,$(SAN_DIR)/%.o,$(CORE))
SAN_DB = $(patsubst %.c,$(SAN_DIR)/%.o,$(DATABASE) build/prelude.c) $(SAN_DIR)/sqlite3.o
SAN_TESTS = $(addprefix $(SAN_DIR)/,records replay store $(DB_ALL))

$(SAN_DIR)/sqlite3.o: build/sqlite3.o
	mkdir -p $(SAN_DIR)
	$(SAN) -w $(SQLITE_FLAGS) -c build/sqlite/sqlite3.c -o $@

$(SAN_CORE) $(filter-out $(SAN_DIR)/sqlite3.o,$(SAN_DB)): $(SAN_DIR)/%.o: %.c $(KH) $(DBH) build/sqlite/sqlite3.h Makefile
	mkdir -p $(@D)
	$(SAN) $(DBFLAGS) -c $< -o $@

$(SAN_TESTS): $(SAN_DIR)/%: test/db/%.c test/db/temp.h $(SAN_CORE) $(SAN_DB)
	$(SAN) $(DBFLAGS) -o $@ $< $(SAN_CORE) $(SAN_DB)

check-sanitize: $(SAN_TESTS) build/views.lang $(VIEW_FILES) $(S5_FILES)
	mkdir -p $(SAN_DIR)
	$(SAN) $(DBFLAGS) -o $(SAN_DIR)/langc src/kernel/main.c $(SAN_CORE) $(SAN_DB)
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
	$(SAN_DIR)/views cells
	$(SAN_DIR)/views history
	$(SAN_DIR)/views indexed

clean:
	rm -rf build

# blite (BRIEF Lite) - C99 build.
#   make            native build (./blite)
#   make windows    Windows x64 and ARM64 .exe files with zig cc
#   make linux-x64    static Linux x64 build with zig cc (runs on any distribution)
#   make linux-arm64  static Linux ARM64 build with zig cc
#   make release      all four release builds in dist/
#   make install      install ./blite and nano-syntax under PREFIX (default /usr/local)
#   make test         run the regression tests against ./blite (needs Python 3 and pyte)
#   make expected     record the tests' expected output after an intended change
#   make style        check the brace style of the C source
#   make generate     regenerate builtin_syntaxes.c after editing builtin_syntaxes.nanorc
#   make unicode      regenerate the Unicode tables from your Python's Unicode version
#   make clean

CC      ?= cc
CFLAGS  ?= -O2
CFLAGS  += -std=c99 -Wall -Wextra -pedantic -Isrc -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE
LDLIBS  += -lm
ZIG     ?= python3 -m ziglang cc
PREFIX  ?= /usr/local
ZFLAGS  := -std=c99 -O2 -s -Isrc
SOURCES := $(shell find src -name '*.c' | sort)
OBJECTS := $(SOURCES:src/%.c=build/%.o)

blite: $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(OBJECTS) $(LDFLAGS) $(LDLIBS)

build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d)

windows: dist/blite-win-x64.exe dist/blite-win-arm64.exe

dist/blite-win-x64.exe: $(SOURCES)
	@mkdir -p dist
	$(ZIG) $(ZFLAGS) -target x86_64-windows-gnu -o $@ $(SOURCES) -lshell32
	llvm-strip $@
	upx -9 $@

dist/blite-win-arm64.exe: $(SOURCES)
	@mkdir -p dist
	$(ZIG) $(ZFLAGS) -target aarch64-windows-gnu -o $@ $(SOURCES) -lshell32
	llvm-strip $@

linux-x64: dist/blite-linux-x64

dist/blite-linux-x64: $(SOURCES)
	@mkdir -p dist
	$(ZIG) $(ZFLAGS) -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -target x86_64-linux-musl -static -o $@ $(SOURCES) -lm
	llvm-strip $@
	upx -9 $@

linux-arm64: dist/blite-linux-arm64

dist/blite-linux-arm64: $(SOURCES)
	@mkdir -p dist
	$(ZIG) $(ZFLAGS) -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -target aarch64-linux-musl -static -o $@ $(SOURCES) -lm
	llvm-strip $@
	upx -9 $@

release: linux-x64 linux-arm64 windows

install: blite
	install -d $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(PREFIX)/share/blite
	install -m 755 blite $(DESTDIR)$(PREFIX)/bin/blite
	cp -r nano-syntax $(DESTDIR)$(PREFIX)/share/blite/

test: blite
	tests/run_suites.sh $(CURDIR)/blite

expected: blite
	cd tests && for t in t_edit t_more t_search t_win t_session t_settings; do \
		BL_BIN=$(CURDIR)/blite python3 $$t.py > expected/$$t.out 2>&1; \
	done

style:
	python3 tests/extra/cstyle.py src

generate:
	python3 tools/gen_builtin.py src/highlighting/builtin_syntaxes.nanorc > src/highlighting/builtin_syntaxes.c

unicode:
	python3 tools/gen_unicode.py > src/characters/unicode_tables.c

clean:
	rm -rf build blite dist

.PHONY: windows linux-x64 linux-arm64 release install test expected style generate unicode clean

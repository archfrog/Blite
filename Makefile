# Blite - C99 build.
#   make                native build (./blite)
#   make windows        Windows x64 and ARM64 .exe files with zig cc
#   make linux-x64      static Linux x64 build with zig cc (runs on any distribution)
#   make linux-arm64    static Linux ARM64 build with zig cc
#   make release        all four release builds in dist/
#   make windows-tests  Windows test programs in dist/tests/ (CI runs them on Windows)
#   make vm-tests       the tests in the Windows VM (CONTRIBUTING.md; needs the VM and zig)
#   make install        install ./blite under PREFIX (default /usr/local)
#   make test           run the regression tests against ./blite (needs Python 3 and pyte)
#   make expected       record the tests' expected output after an intended change
#   make style          check the brace style of the C source
#   make generate       regenerate builtin_syntaxes.c after changing a .nanorc file, and manual_files.c after changing manual/
#   make unicode        regenerate the Unicode tables from your Python's Unicode version
#   make clean

CC      ?= cc
CFLAGS  ?= -O2
CFLAGS  += -std=c99 -Wall -Wextra -pedantic -Isrc -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE
LDLIBS  += -lm
ZIG     ?= python3 -m ziglang cc
PREFIX  ?= /usr/local
ZFLAGS  := -std=c99 -O2 -s -Isrc
SOURCES := $(shell find src -name '*.c' | sort)
# Compiled into blite.exe on Windows: its manifest, which makes it long-path aware.
WINDOWS_RESOURCES := src/resources/blite.rc src/resources/blite.manifest
OBJECTS := $(SOURCES:src/%.c=build/%.o)

blite: $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(OBJECTS) $(LDFLAGS) $(LDLIBS)

build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d)

windows: dist/blite-win-x64.exe dist/blite-win-arm64.exe

# Windows checks of what the tests in tests/ can't reach there (they need a Unix pty); CI runs them on its Windows runners.
SAVE_TEST_SOURCES := tests/windows/save_test.c src/platform/file_system.c src/platform/system_errors.c src/platform/error_reason.c \
                     src/platform/wide_text.c src/platform/windows_path.c \
                     src/foundation/memory.c src/foundation/string_builder.c \
                     src/foundation/utf8.c src/foundation/string_list.c src/foundation/rune_list.c

# Not a test but a tool for them: writes what a console window shows to a file (CONTRIBUTING.md, the Windows VM). Built for the
# GUI subsystem, so that it opens no window of its own.
CONSOLE_DUMP_SOURCES := tests/windows/console_dump.c src/foundation/string_builder.c src/foundation/utf8.c \
                        src/foundation/memory.c src/foundation/rune_list.c

# Not a test but a tool for them either: presses keys on the VM's desktop, from inside it (CONTRIBUTING.md, the Windows VM).
KEY_SENDER_SOURCES := tests/windows/key_sender.c

PASTE_TEST_SOURCES := tests/windows/paste_test.c src/terminals/paste_batch.c src/foundation/string_builder.c src/foundation/utf8.c \
                      src/foundation/memory.c src/foundation/rune_list.c

windows-tests: dist/tests/save-test-win-x64.exe dist/tests/save-test-win-arm64.exe dist/tests/paste-test-win-x64.exe \
               dist/tests/paste-test-win-arm64.exe dist/tests/console-dump-win-x64.exe dist/tests/console-dump-win-arm64.exe \
               dist/tests/key-sender-win-x64.exe dist/tests/key-sender-win-arm64.exe

dist/tests/save-test-win-x64.exe: $(SAVE_TEST_SOURCES) src/platform/file_system.h
	@mkdir -p dist/tests
	$(ZIG) $(ZFLAGS) -Wall -Wextra -pedantic -target x86_64-windows-gnu -o $@ $(SAVE_TEST_SOURCES)

dist/tests/save-test-win-arm64.exe: $(SAVE_TEST_SOURCES) src/platform/file_system.h
	@mkdir -p dist/tests
	$(ZIG) $(ZFLAGS) -Wall -Wextra -pedantic -target aarch64-windows-gnu -o $@ $(SAVE_TEST_SOURCES)

dist/tests/paste-test-win-x64.exe: $(PASTE_TEST_SOURCES) src/terminals/paste_batch.h
	@mkdir -p dist/tests
	$(ZIG) $(ZFLAGS) -Wall -Wextra -pedantic -target x86_64-windows-gnu -o $@ $(PASTE_TEST_SOURCES)

dist/tests/paste-test-win-arm64.exe: $(PASTE_TEST_SOURCES) src/terminals/paste_batch.h
	@mkdir -p dist/tests
	$(ZIG) $(ZFLAGS) -Wall -Wextra -pedantic -target aarch64-windows-gnu -o $@ $(PASTE_TEST_SOURCES)

vm-tests: dist/blite-win-x64.exe dist/tests/console-dump-win-x64.exe dist/tests/key-sender-win-x64.exe \
          dist/tests/blite-short-paths-win-x64.exe
	python3 tests/windows/vm_tests.py

# Blite without its manifest, so not long-path aware: as Blite is on a Windows without LongPathsEnabled (vm_long_paths.py).
dist/tests/blite-short-paths-win-x64.exe: $(SOURCES)
	@mkdir -p dist/tests
	$(ZIG) $(ZFLAGS) -target x86_64-windows-gnu -o $@ $(SOURCES) -lshell32 -luser32

dist/tests/console-dump-win-x64.exe: $(CONSOLE_DUMP_SOURCES) src/foundation/string_builder.h
	@mkdir -p dist/tests
	$(ZIG) $(ZFLAGS) -Wall -Wextra -pedantic -target x86_64-windows-gnu -Wl,--subsystem,windows -o $@ \
	    $(CONSOLE_DUMP_SOURCES) -lshell32

dist/tests/console-dump-win-arm64.exe: $(CONSOLE_DUMP_SOURCES) src/foundation/string_builder.h
	@mkdir -p dist/tests
	$(ZIG) $(ZFLAGS) -Wall -Wextra -pedantic -target aarch64-windows-gnu -Wl,--subsystem,windows -o $@ \
	    $(CONSOLE_DUMP_SOURCES) -lshell32

dist/tests/key-sender-win-x64.exe: $(KEY_SENDER_SOURCES)
	@mkdir -p dist/tests
	$(ZIG) $(ZFLAGS) -Wall -Wextra -pedantic -target x86_64-windows-gnu -Wl,--subsystem,windows -o $@ \
	    $(KEY_SENDER_SOURCES) -lshell32

dist/tests/key-sender-win-arm64.exe: $(KEY_SENDER_SOURCES)
	@mkdir -p dist/tests
	$(ZIG) $(ZFLAGS) -Wall -Wextra -pedantic -target aarch64-windows-gnu -Wl,--subsystem,windows -o $@ \
	    $(KEY_SENDER_SOURCES) -lshell32

dist/blite-win-x64.exe: $(SOURCES) $(WINDOWS_RESOURCES)
	@mkdir -p dist
	$(ZIG) $(ZFLAGS) -target x86_64-windows-gnu -o $@ $(SOURCES) src/resources/blite.rc -lshell32 -luser32

dist/blite-win-arm64.exe: $(SOURCES) $(WINDOWS_RESOURCES)
	@mkdir -p dist
	$(ZIG) $(ZFLAGS) -target aarch64-windows-gnu -o $@ $(SOURCES) src/resources/blite.rc -lshell32 -luser32

linux-x64: dist/blite-linux-x64

dist/blite-linux-x64: $(SOURCES)
	@mkdir -p dist
	$(ZIG) $(ZFLAGS) -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -target x86_64-linux-musl -static -o $@ $(SOURCES) -lm

linux-arm64: dist/blite-linux-arm64

dist/blite-linux-arm64: $(SOURCES)
	@mkdir -p dist
	$(ZIG) $(ZFLAGS) -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -target aarch64-linux-musl -static -o $@ $(SOURCES) -lm

release: linux-x64 linux-arm64 windows

install: blite
	install -d $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(PREFIX)/share/doc/blite
	install -m 755 blite $(DESTDIR)$(PREFIX)/bin/blite
	install -m 644 README.md LICENSE LICENSE-SYNTAXES.md $(DESTDIR)$(PREFIX)/share/doc/blite/

# The manual's checks against a manual of their own with one of each problem (tests/manual/check_test.c), without manual_files.c.
MANUAL_TEST_OBJECTS := $(filter-out build/main.o build/help/manual_files.o,$(OBJECTS))

build/tests/manual-check-test: tests/manual/check_test.c $(MANUAL_TEST_OBJECTS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ tests/manual/check_test.c $(MANUAL_TEST_OBJECTS) $(LDFLAGS) $(LDLIBS)

# Every theme's colors readable, in 16 colors under several palettes and in 256 colors (tests/themes/contrast_test.c).
THEME_TEST_OBJECTS := $(filter-out build/main.o,$(OBJECTS))

build/tests/theme-contrast-test: tests/themes/contrast_test.c $(THEME_TEST_OBJECTS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ tests/themes/contrast_test.c $(THEME_TEST_OBJECTS) $(LDFLAGS) $(LDLIBS)

test: blite build/tests/manual-check-test build/tests/theme-contrast-test
	build/tests/manual-check-test > build/tests/manual-check-test.out || { cat build/tests/manual-check-test.out; exit 1; }
	build/tests/theme-contrast-test > build/tests/theme-contrast-test.out || { cat build/tests/theme-contrast-test.out; exit 1; }
	tests/run_suites.sh $(CURDIR)/blite

expected: blite
	tests/run_suites.sh --record $(CURDIR)/blite

# The C layout: astyle with .astylerc (make format applies it), and the braces, which astyle can't check (tests/extra/cstyle.py).
ASTYLE = astyle --options=.astylerc --recursive --exclude=characters/unicode_tables.c --exclude=highlighting/builtin_syntaxes.c \
	--exclude=help/manual_files.c 'src/*.c' 'src/*.h'

style:
	@changed=$$($(ASTYLE) --dry-run | grep '^Formatted'); \
	if [ -n "$$changed" ]; then echo "$$changed"; echo "astyle would change these files: make format"; exit 1; fi
	python3 tests/extra/cstyle.py src

format:
	$(ASTYLE) --quiet

generate:
	python3 tools/gen_builtin.py
	python3 tools/gen_manual.py
	python3 tools/gen_test_counts.py

unicode:
	python3 tools/gen_unicode.py > src/characters/unicode_tables.c

clean:
	rm -rf build blite dist

.PHONY: windows windows-tests vm-tests linux-x64 linux-arm64 release install test expected style format generate unicode clean

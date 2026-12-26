#!/bin/sh
# Runs the regression suites against one blite, all at the same time (they mostly wait for the screen), and compares their output
# with expected/ (recorded from the current version). Everything a run writes is in a folder of its own, /tmp/blite-XXXXXX, so
# that two runs (two users, two checkouts) don't disturb each other: removed when all is well, kept to look at when not.
#   ./run_suites.sh                     uses "blite" from PATH
#   ./run_suites.sh ./path/blite
#   ./run_suites.sh --record [blite]    records the output in expected/ instead, except for a suite that failed to finish
# A suite that runs longer than BL_SUITE_TIMEOUT seconds (default 300; a run takes about 30 on two cores, more with the
# sanitizers) is stopped and reported.
suites="t_edit t_saving t_empty_lines t_status t_buffers t_borders t_reload t_watch t_more t_search t_blocks t_marks t_columns t_sort t_reform t_tabs t_words t_line t_complete t_clipboard t_win t_session t_settings t_setting_names t_below_end t_cursor t_safe_save t_recovery t_undo t_help t_system_errors t_keys"

# Root may write everything, so the suites that test files and folders Blite can't write would fail without saying why.
if [ "$(id -u)" = 0 ]; then
    echo "run_suites.sh: the tests can't run as root, as root can write files that the tests make read-only; run them as an" >&2
    echo "ordinary user." >&2
    exit 2
fi

record=0
if [ "$1" = "--record" ]; then
    record=1
    shift
fi
BL_BIN="${1:-blite}"
case "$BL_BIN" in
    /*) ;;
    */*) BL_BIN="$PWD/$BL_BIN" ;;
esac
export BL_BIN
cd "$(dirname "$0")" || exit 1

# Always in /tmp, not $TMPDIR: the harness writes /tmp/blite-XXXXXX in place of the folder in what the suites print, which must
# be as long as the folder itself, as paths are on the screen.
BL_TESTS=$(mktemp -d /tmp/blite-XXXXXX) || exit 1
export BL_TESTS
limit="${BL_SUITE_TIMEOUT:-300}"
if command -v timeout > /dev/null; then
    in_time="timeout -k 10 $limit"
else
    in_time="" # macOS and the BSDs may lack it: no limit then
fi

for t in $suites; do
    ( $in_time python3 "$t.py" > "$BL_TESTS/$t.actual" 2>&1; echo $? > "$BL_TESTS/$t.status" ) &
done
wait

failed=0
for t in $suites; do
    status=$(cat "$BL_TESTS/$t.status" 2>/dev/null)
    if [ -n "$in_time" ] && { [ "$status" = 124 ] || [ "$status" = 137 ]; }; then  # timeout's TERM, or the KILL after it
        diff -u "expected/$t.out" "$BL_TESTS/$t.actual" > "$BL_TESTS/$t.diff"
        echo "$t: TIMED OUT after $limit seconds (see $BL_TESTS/$t.actual); it ended with:"; failed=1
        tail -n 12 "$BL_TESTS/$t.actual" | sed 's/^/    /'
    elif [ "$status" != 0 ]; then
        diff -u "expected/$t.out" "$BL_TESTS/$t.actual" > "$BL_TESTS/$t.diff"
        echo "$t: FAILED to finish (see $BL_TESTS/$t.actual); it ended with:"; failed=1
        tail -n 12 "$BL_TESTS/$t.actual" | sed 's/^/    /'
    elif [ -f "expected/$t.skipped.out" ] && cmp -s "expected/$t.skipped.out" "$BL_TESTS/$t.actual"; then
        echo "$t: $(cat "$BL_TESTS/$t.actual")" # it can't run with this blite, as its expected/*.skipped.out says
    elif [ $record = 1 ]; then
        cp "$BL_TESTS/$t.actual" "expected/$t.out"
        echo "$t: recorded"
    elif diff -u "expected/$t.out" "$BL_TESTS/$t.actual" > "$BL_TESTS/$t.diff"; then
        echo "$t: ok"
    else
        echo "$t: DIFFERENT (see $BL_TESTS/$t.diff):"; failed=1
        head -n 40 "$BL_TESTS/$t.diff" | sed 's/^/    /'
    fi
done

if [ $failed = 0 ]; then
    # Folders that a test made read-only must be writable again before they can be removed.
    chmod -R u+w "$BL_TESTS" 2> /dev/null
    rm -r "$BL_TESTS"
else
    echo "The output, the differences and the suites' folders are in $BL_TESTS."
fi
exit $failed

#!/bin/sh
# Runs the regression suites against one blite, all at the same time (they mostly wait for the screen, and each has its own
# folder in /tmp), and compares their output with expected/ (recorded from the current version).
#   ./run_suites.sh                     uses "blite" from PATH
#   ./run_suites.sh ./path/blite
#   ./run_suites.sh --record [blite]    records the output in expected/ instead, except for a suite that failed to finish
suites="t_edit t_saving t_empty_lines t_status t_buffers t_borders t_reload t_watch t_more t_search t_blocks t_marks t_columns t_sort t_reform t_tabs t_words t_line t_complete t_clipboard t_win t_session t_settings t_setting_names t_below_end t_cursor t_safe_save t_recovery t_undo t_help t_system_errors t_keys"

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

for t in $suites; do
    rm -f "/tmp/$t.status"
    ( python3 "$t.py" > "/tmp/$t.actual" 2>&1; echo $? > "/tmp/$t.status" ) &
done
wait

failed=0
for t in $suites; do
    status=$(cat "/tmp/$t.status" 2>/dev/null)
    if [ "$status" != 0 ]; then
        diff -u "expected/$t.out" "/tmp/$t.actual" > "/tmp/$t.diff"
        echo "$t: FAILED to finish (see /tmp/$t.actual); it ended with:"; failed=1
        tail -n 12 "/tmp/$t.actual" | sed 's/^/    /'
    elif [ -f "expected/$t.skipped.out" ] && cmp -s "expected/$t.skipped.out" "/tmp/$t.actual"; then
        echo "$t: $(cat "/tmp/$t.actual")" # it can't run with this blite, as its expected/*.skipped.out says
    elif [ $record = 1 ]; then
        cp "/tmp/$t.actual" "expected/$t.out"
        echo "$t: recorded"
    elif diff -u "expected/$t.out" "/tmp/$t.actual" > "/tmp/$t.diff"; then
        echo "$t: ok"
    else
        echo "$t: DIFFERENT (see /tmp/$t.diff):"; failed=1
        head -n 40 "/tmp/$t.diff" | sed 's/^/    /'
    fi
done
exit $failed

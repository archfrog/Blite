#!/bin/sh
# Runs the six regression suites against one blite and compares the output
# with expected/ (recorded from the current version).
#   ./run_suites.sh               uses "blite" from PATH
#   ./run_suites.sh ./path/blite
cd "$(dirname "$0")"
BL_BIN="${1:-blite}"; export BL_BIN
failed=0
for t in t_edit t_more t_search t_win t_session t_settings; do
    python3 "$t.py" > "/tmp/$t.actual" 2>&1
    if diff -u "expected/$t.out" "/tmp/$t.actual" > "/tmp/$t.diff"; then
        echo "$t: ok"
    else
        echo "$t: DIFFERENT (see /tmp/$t.diff)"; failed=1
    fi
done
exit $failed

#!/bin/sh
# Start the graphical interface on a virtual display and make sure it runs without errors
# (skipped if there is no GUI or no xvfb-run)
ELFRES="${ELFRES:-../src/elfres}"
[ "$GUI_ENABLED" = "yes" ] || exit 77
command -v xvfb-run > /dev/null 2>&1 || exit 77
tmp=$(mktemp -d "${TMPDIR:-/tmp}/elfres-gui.XXXXXX")
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp "$ELFRES" "$tmp/elfres"
# (TERM is cleared, as when it is started from a desktop launcher: no arguments run the GUI)
env -u TERM xvfb-run -a timeout 4 "$tmp/elfres" > "$tmp/out" 2> "$tmp/err"
rc=$?
cat "$tmp/err"
# 124: still running when the timeout stopped it
[ "$rc" -eq 124 ] || { echo "the GUI exited with status $rc"; exit 1; }
grep -qE 'CRITICAL \*\*|WARNING \*\*|Gtk-(WARNING|CRITICAL)|Gdk-(WARNING|CRITICAL)' "$tmp/err" && { echo "the GUI printed warnings"; exit 1; }
# and with a file given on the command line, started through PATH lookup like a launcher does
mkdir "$tmp/bin"; mv "$tmp/elfres" "$tmp/bin/elfres"
cp /bin/true "$tmp/victim"
PATH="$tmp/bin:$PATH" env -u TERM xvfb-run -a timeout 4 elfres -i "$tmp/victim" > "$tmp/out" 2> "$tmp/err"
rc=$?
cat "$tmp/err"
[ "$rc" -eq 124 ] || { echo "the GUI exited with status $rc"; exit 1; }
grep -qE 'CRITICAL \*\*|WARNING \*\*|Gtk-(WARNING|CRITICAL)|Gdk-(WARNING|CRITICAL)' "$tmp/err" && { echo "the GUI printed warnings"; exit 1; }
exit 0

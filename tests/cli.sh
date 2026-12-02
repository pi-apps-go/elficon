#!/bin/sh
# Tests of the elfres/elficon command line (run with ELFRES=/path/to/elfres)
ELFRES="${ELFRES:-../src/elfres}"
failures=0
tmp=$(mktemp -d "${TMPDIR:-/tmp}/elfres-test.XXXXXX")
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
# expect_rc EXPECTED COMMAND...
expect_rc() {
	expected="$1"; shift
	"$@" > "$tmp/out" 2> "$tmp/err"
	rc=$?
	[ "$rc" -eq "$expected" ] || fail "'$*' returned $rc, expected $expected ($(cat "$tmp/err"))"
}
expect_ok() { expect_rc 0 "$@"; }
expect_fail() {
	"$@" > "$tmp/out" 2> "$tmp/err"
	[ $? -ne 0 ] || fail "'$*' should have failed"
}

# "elficon" is the same program under another name
ln -s "$ELFRES" "$tmp/elficon"
ELFICON="$tmp/elficon"
export TERM="${TERM:-dumb}"

comma_locale=""

# a victim ELF file (a system program, it has no resources), and the input files
victim_src=/bin/true
[ -f "$victim_src" ] || victim_src=/bin/sh
cp "$victim_src" "$tmp/victim"
orig="$tmp/victim.orig"
cp "$tmp/victim" "$orig"
printf 'hello resource\nwith two lines\n' > "$tmp/res.txt"
: > "$tmp/empty.txt"
head -c 50000 /dev/urandom > "$tmp/random.bin"
cat > "$tmp/icon.svg" <<'SVG'
<svg xmlns="http://www.w3.org/2000/svg" width="48" height="48"><rect width="48" height="48" fill="red"/></svg>
SVG

# --- general
expect_ok "$ELFRES" --version
grep -q 'Version' "$tmp/out" || fail "--version output: $(cat "$tmp/out")"
expect_ok "$ELFICON" -v
expect_rc 64 "$ELFRES"                       # usage
expect_rc 64 "$ELFRES" -a "$tmp/victim"      # missing arguments
expect_rc 64 "$ELFRES" --nonsense
expect_rc 64 "$ELFICON" -f "$tmp/victim" abc "$tmp/o.svg"
expect_fail "$ELFRES" -l /nonexistent/file
expect_fail "$ELFRES" -l "$tmp/res.txt"      # not an ELF file

# --- resources
expect_ok "$ELFRES" -l "$tmp/victim"
grep -q 'no libr-compatible' "$tmp/out" || fail "expected no resources: $(cat "$tmp/out")"
expect_ok "$ELFRES" -a "$tmp/victim" "test/res.txt" "$tmp/res.txt"
expect_ok "$ELFRES" -a "$tmp/victim" "empty" "$tmp/empty.txt"
expect_ok "$ELFRES" -a "$tmp/victim" "random" "$tmp/random.bin"
expect_ok "$ELFRES" -l "$tmp/victim"
grep -q 'test/res.txt' "$tmp/out" || fail "list does not show the resource: $(cat "$tmp/out")"
grep -q '3 resource' "$tmp/out" || fail "expected 3 resources: $(cat "$tmp/out")"
expect_ok "$ELFRES" -r "$tmp/victim" "test/res.txt" "$tmp/got.txt"
cmp -s "$tmp/res.txt" "$tmp/got.txt" || fail "retrieved resource differs"
expect_ok "$ELFRES" -r "$tmp/victim" "empty" "$tmp/got.empty"
cmp -s "$tmp/empty.txt" "$tmp/got.empty" || fail "retrieved empty resource differs"
expect_ok "$ELFRES" -r "$tmp/victim" "random" "$tmp/got.bin"
cmp -s "$tmp/random.bin" "$tmp/got.bin" || fail "retrieved binary resource differs"
# the modified program still works
"$tmp/victim" --version > /dev/null 2>&1 || "$tmp/victim" > /dev/null 2>&1 || fail "the modified program does not run"
# failures: exit codes and the file stays as it is
cp "$tmp/victim" "$tmp/victim.before"
expect_fail "$ELFRES" -r "$tmp/victim" "missing" "$tmp/x"
expect_fail "$ELFRES" -a "$tmp/victim" "x" "$tmp/does-not-exist"
expect_fail "$ELFRES" -c "$tmp/victim" "missing"
expect_fail "$ELFRES" -c "$tmp/victim" ".text"
expect_fail "$ELFRES" -a "$tmp/victim" ".text" "$tmp/res.txt"
cmp -s "$tmp/victim" "$tmp/victim.before" || fail "a failed operation modified the file"
expect_ok "$ELFRES" -c "$tmp/victim" "random"
expect_ok "$ELFRES" -c "$tmp/victim" "empty"
expect_ok "$ELFRES" -c "$tmp/victim" "test/res.txt"
expect_ok "$ELFRES" -l "$tmp/victim"
grep -q 'no libr-compatible' "$tmp/out" || fail "resources are still listed: $(cat "$tmp/out")"
# only a few bytes of growth are acceptable after removing everything again
size_orig=$(wc -c < "$orig"); size_now=$(wc -c < "$tmp/victim")
[ $((size_now - size_orig)) -lt 4096 ] || fail "file grew from $size_orig to $size_now bytes"

# --- icons
expect_fail "$ELFICON" -g "$tmp/victim"      # no UUID yet
expect_ok "$ELFICON" -s "$tmp/victim" "0123abcd-4567-89ab-cdef-0123456789ab"
expect_ok "$ELFICON" -g "$tmp/victim"
[ "$(cat "$tmp/out")" = "0123abcd-4567-89ab-cdef-0123456789ab" ] || fail "UUID: $(cat "$tmp/out")"
expect_fail "$ELFICON" -s "$tmp/victim" "not-a-uuid"
expect_ok "$ELFICON" -a "$tmp/victim" "icon.svg" "$tmp/icon.svg"
expect_ok "$ELFICON" -f "$tmp/victim" 48 "$tmp/found.svg"
cmp -s "$tmp/icon.svg" "$tmp/found.svg" || fail "found icon differs"
expect_ok "$ELFICON" -r "$tmp/victim" "icon.svg" "$tmp/retrieved.svg"
cmp -s "$tmp/icon.svg" "$tmp/retrieved.svg" || fail "retrieved icon differs"
expect_fail "$ELFICON" -r "$tmp/victim" "missing.svg" "$tmp/x.svg"
expect_ok "$ELFICON" -c "$tmp/victim"
expect_fail "$ELFICON" -f "$tmp/victim" 48 "$tmp/none.svg"

# --- the binary carries its own resources (not when cross compiling or with --disable-embed)
if "$ELFRES" -l "$ELFRES" | grep -q '\.ui'; then
	"$ELFRES" -r "$ELFRES" ".ui" "$tmp/own.ui" && grep -q 'GtkWindow' "$tmp/own.ui" || fail "embedded .ui"
	expect_ok "$ELFICON" -g "$ELFRES"
	[ "$(cat "$tmp/out")" = "1d5481ac-052c-11dd-9a75-7751c40e021a" ] || fail "own UUID: $(cat "$tmp/out")"
	expect_ok "$ELFICON" -f "$ELFRES" 48 "$tmp/own.svg"

	# The icon of every size is cut out of the "one canvas" document (one-canvas.svg) that is embedded: the
	# viewBox has to be the area of that size on the canvas (this is the real canvas, a modern edit of it
	# must not break this: see libr/tests/test-onecanvas.c for the many ways a canvas can be written).
	viewbox_of() {
		"$ELFICON" -f "$ELFRES" "$1" "$tmp/canvas-$1-$2.svg" 2> /dev/null && grep -o 'viewBox="[^"]*"' "$tmp/canvas-$1-$2.svg" | head -n 1
	}
	check_canvas() {
		size="$1"; want="viewBox=\"$2\""
		got=$(viewbox_of "$size" C)
		[ "$got" = "$want" ] || fail "icon $size: $got (expected $want)"
		# elficon/elfres use the language of the user, in a language with a decimal comma
		# numbers must still be written with a point (the viewBox was broken in such a language)
		if [ -n "$comma_locale" ]; then
			got=$(LC_ALL="$comma_locale" viewbox_of "$size" comma)
			[ "$got" = "$want" ] || fail "icon $size in $comma_locale: $got (expected $want)"
		fi
	}
	for candidate in de_DE.UTF-8 de_DE.utf8 pl_PL.UTF-8 pl_PL.utf8 fr_FR.UTF-8 fr_FR.utf8; do
		if LC_ALL="$candidate" sh -c 'exit 0' 2> /dev/null && locale -a 2> /dev/null | grep -qix "$candidate"; then
			comma_locale="$candidate"
			break
		fi
	done
	check_canvas 16 "139.233340 289.804660 35.668266 35.668270"
	check_canvas 24 "139.233340 222.926670 53.502407 53.502407"
	check_canvas 32 "139.233340 133.756000 71.336540 71.336540"
	check_canvas 48 "139.233340 11.146297 107.004840 107.004840"
	check_canvas 96 "-128.278670 55.731670 214.009540 214.009600"
	check_canvas 128 "-128.278670 55.731670 214.009540 214.009600"   # (above the largest: the largest is used)
fi

# --- elficon -k: check a canvas (SVG with the icons of all sizes)
srcdir_tests="${TESTS_SRCDIR:-$(dirname "$0")}"
canvas_src="${ONECANVAS_SVG:-}"
if [ -n "$canvas_src" ] && [ -f "$canvas_src" ]; then
	expect_ok "$ELFICON" -k "$canvas_src"
	grep -q '5 icon area(s) found' "$tmp/out" || fail "-k on the canvas of elfres: $(cat "$tmp/out")"
fi
# what Figma writes by default: no names, so no areas (the advice has to say what to do)
expect_rc 65 "$ELFICON" -k "$srcdir_tests/figma-no-ids.svg"
grep -q 'Include "id" attribute' "$tmp/err" || fail "-k without names: no advice: $(cat "$tmp/err")"
grep -q 'iconlayer-WIDTHxHEIGHT' "$tmp/err" || fail "-k without names: the name format is not shown"
# the same with the names (export setting "Include id attribute"): the areas of <path>s are found
expect_ok "$ELFICON" -k "$srcdir_tests/figma-with-ids.svg"
grep -q '5 icon area(s) found' "$tmp/out" || fail "-k with names: $(cat "$tmp/out")"
grep -q '96x96: the part of the canvas at x=15.000000 y=26.000000, 96.000000 wide and 96.000000 high' "$tmp/out" || fail "-k with names: wrong area: $(cat "$tmp/out")"
# ...also in a language with a decimal comma
if [ -n "$comma_locale" ]; then
	LC_ALL="$comma_locale" "$ELFICON" -k "$srcdir_tests/figma-with-ids.svg" > "$tmp/out" 2> /dev/null
	grep -q 'x=15.000000 y=26.000000' "$tmp/out" || fail "-k in $comma_locale: $(cat "$tmp/out")"
fi
expect_rc 65 "$ELFICON" -k "$ELFRES"                 # not an SVG file
expect_rc 66 "$ELFICON" -k /nonexistent/file.svg
expect_rc 64 "$ELFICON" -k
expect_rc 64 "$ELFICON" -k a b
# the canvas (with names) can be embedded in a program as its icon, and the icons are cut out of it
cp "$victim_src" "$tmp/with-canvas"
expect_ok "$ELFICON" -s "$tmp/with-canvas" "0123abcd-4567-89ab-cdef-0123456789ab"
expect_ok "$ELFICON" -a "$tmp/with-canvas" "one-canvas.svg" "$srcdir_tests/figma-with-ids.svg"
expect_ok "$ELFICON" -f "$tmp/with-canvas" 48 "$tmp/cut48.svg"
grep -q 'viewBox="135.000000 6.000000 48.000000 48.000000"' "$tmp/cut48.svg" || fail "icon cut out of the Figma canvas: $(grep -o 'viewBox="[^"]*"' "$tmp/cut48.svg")"
expect_ok "$ELFICON" -f "$tmp/with-canvas" 16 "$tmp/cut16.svg"
grep -q 'viewBox="135.000000 131.000000 16.000000 16.000000"' "$tmp/cut16.svg" || fail "icon 16 cut out of the Figma canvas"

[ "$failures" -eq 0 ] && echo "all CLI tests passed"
[ "$failures" -eq 0 ]

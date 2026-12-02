#!/bin/sh
# Embed the resources of elfres (UUID/icon, user interface, images and the
# translations) in the binary that was just built.
#
#   embed-resources.sh ELFRES-BINARY SOURCE-DIR PO-DIR  (the directory with the compiled *.gmo catalogs)
set -e

elfres="$1"
srcdir="$2"
podir="$3"
uuid="1d5481ac-052c-11dd-9a75-7751c40e021a"

tmp=$(mktemp -d "${TMPDIR:-/tmp}/elfres-embed.XXXXXX")
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

# The tools are copies of the binary (the binary itself is replaced while it is edited),
# the program name selects the mode: "elficon" works with icons, "elfres" with resources.
cp "$elfres" "$tmp/elfres"
cp "$elfres" "$tmp/elficon"

# The canvas has to have the areas of the icons (the names of the layers get lost easily when an editor
# exports the file, and then every icon would be the whole canvas): do not build with a broken one.
if ! "$tmp/elficon" -k "$srcdir/one-canvas.svg" > /dev/null 2> "$tmp/canvas-report"; then
	echo "one-canvas.svg is not a usable \"one canvas\" file:" >&2
	cat "$tmp/canvas-report" >&2
	exit 1
fi

echo "Setting icon for 'elfres'..."
"$tmp/elficon" -s "$elfres" "$uuid"
"$tmp/elficon" -a "$elfres" "one-canvas.svg" "$srcdir/one-canvas.svg"
"$tmp/elfres" -a "$elfres" ".ui" "$srcdir/elfres.ui"
"$tmp/elfres" -a "$elfres" "gears.svg" "$srcdir/gears.svg"

echo "Adding translations for 'elfres'..."
for mo in "$podir"/*.gmo; do
	[ -f "$mo" ] || continue
	lang=$(basename "$mo" .gmo)
	"$tmp/elfres" -a "$elfres" "$lang/LC_MESSAGES/elfres.mo" "$mo"
done
echo "Post-compile complete."

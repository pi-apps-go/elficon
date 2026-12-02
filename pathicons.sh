#!/bin/sh
# Embed the icons of the installed applications in their binaries (ELFIconSpec demo).
#
#   pathicons.sh            show what would be done (nothing is modified)
#   pathicons.sh --apply    modify the binaries (a backup "<binary>.bak" is made first)
#
# WARNING: This replaces system binaries.  Some programs verify a checksum of
# themselves (or are checked by your package manager) and stop working when they
# are modified.  Only use this on a system you can repair.
set -u

APPLY=0
case "${1-}" in
	--apply) APPLY=1 ;;
	"") ;;
	*) echo "usage: $0 [--apply]" >&2; exit 64 ;;
esac

command -v elficon > /dev/null 2>&1 || { echo "elficon was not found in PATH" >&2; exit 69; }

data_dirs="${XDG_DATA_HOME:-$HOME/.local/share}:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"

# print the path of the scalable (SVG) icon with this name (or nothing)
find_icon()
{
	case "$1" in
		/*.svg) [ -f "$1" ] && printf '%s\n' "$1"; return ;;
		/*) return ;;
	esac
	old_ifs=$IFS; IFS=:
	for dir in $data_dirs; do
		IFS=$old_ifs
		for candidate in "$dir"/icons/*/scalable/apps/"$1".svg "$dir"/icons/*/scalable/*/"$1".svg "$dir"/pixmaps/"$1".svg; do
			if [ -f "$candidate" ]; then printf '%s\n' "$candidate"; return; fi
		done
		IFS=:
	done
	IFS=$old_ifs
}

is_elf()
{
	[ -f "$1" ] && [ "$(head -c 4 "$1" 2> /dev/null | od -An -tx1 | tr -d ' ')" = "7f454c46" ]
}

new_uuid()
{
	if command -v uuidgen > /dev/null 2>&1; then uuidgen; else cat /proc/sys/kernel/random/uuid; fi
}

old_ifs=$IFS; IFS=:
for dir in $data_dirs; do
	IFS=$old_ifs
	for desktop in "$dir"/applications/*.desktop; do
		[ -f "$desktop" ] || continue
		icon=$(sed -n 's/^Icon=//p' "$desktop" | head -n 1)
		exec_line=$(sed -n 's/^Exec=//p' "$desktop" | head -n 1)
		[ -n "$icon" ] && [ -n "$exec_line" ] || continue
		# the program is the first word, without field codes such as %U
		program=${exec_line%% *}
		binary=$(command -v -- "$program" 2> /dev/null) || continue
		binary=$(readlink -f -- "$binary")
		is_elf "$binary" || continue
		iconfile=$(find_icon "$icon")
		[ -n "$iconfile" ] || continue
		if [ "$APPLY" -eq 0 ]; then
			echo "would add $iconfile to $binary"
			continue
		fi
		[ -w "$binary" ] || { echo "skipping $binary (not writable)"; continue; }
		if [ -e "$binary.bak" ]; then echo "skipping $binary ($binary.bak exists)"; continue; fi
		cp -p -- "$binary" "$binary.bak" || continue
		echo "adding $iconfile to $binary"
		elficon -s "$binary" "$(new_uuid)" && elficon -a "$binary" "$icon" "$iconfile" || echo "failed for $binary (restore it from $binary.bak)"
	done
	IFS=:
done
IFS=$old_ifs

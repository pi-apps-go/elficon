#!/bin/sh
# Validate the desktop entry (skipped if desktop-file-validate is not installed)
[ -n "$DESKTOP_FILE_VALIDATE" ] || exit 77
"$DESKTOP_FILE_VALIDATE" "$DESKTOP_FILE"

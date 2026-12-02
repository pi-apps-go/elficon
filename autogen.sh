#!/bin/sh
# Regenerate the (untracked) autotools and gettext build files.
set -e
cd "$(dirname "$0")"
mkdir -p m4 build-aux
exec autoreconf --force --install --verbose

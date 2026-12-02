#!/bin/sh
# Run a command with another language, to try the translations:
#
#   languagetest.sh [language] command [arguments...]       (the default language is "de")
#
# The locale of that language has to be generated (on Debian: dpkg-reconfigure locales).
case "${1-}" in
	[a-z][a-z]) lang="$1"; shift ;;
	*) lang=de ;;
esac
[ "$#" -gt 0 ] || { echo "usage: $0 [language] command [arguments...]" >&2; exit 64; }
locale=$(locale -a | grep -i "^${lang}_[A-Za-z]*\.utf-\?8$" | head -n 1)
if [ -z "$locale" ]; then
	echo "No UTF-8 locale for the language \"${lang}\" is installed (see locale -a)." >&2
	exit 69
fi
LC_ALL="$locale" LANGUAGE="$lang" exec "$@"

ACLOCAL_AMFLAGS = -I m4
SUBDIRS = po src man tests

EXTRA_DIST = pathicons.sh languagetest.sh README.md

# Pass the update request up to the i18n makefile
update-po:
	cd po; $(MAKE) update-po

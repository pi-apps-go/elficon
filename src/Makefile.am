bin_PROGRAMS = elfres

elfres_SOURCES = \
	elfres.c \
	elfres.h

if GUI_ENABLED
elfres_SOURCES += elfres-gui.c
endif

elfres_CPPFLAGS = \
	-DLOCALEDIR=\"$(localedir)\" \
	-DPKGDATADIR=\"$(pkgdatadir)\" \
	$(LIBELFRES_CFLAGS) \
	$(GTK_CFLAGS) \
	$(LIBELFRES_GTK_CFLAGS)

elfres_LDADD = \
	$(LIBELFRES_GTK_LIBS) \
	$(GTK_LIBS) \
	$(LIBELFRES_LIBS) \
	$(LIBINTL)

# The user interface and images are embedded in the binary (see below), these
# copies are used by the binary when that was not possible (cross compiling).
dist_pkgdata_DATA = \
	elfres.ui \
	gears.svg

# Desktop and icon installation
desktopdir = $(datadir)/applications
dist_desktop_DATA = elfres.desktop

hicolordir = $(datadir)/icons/hicolor/scalable/apps
dist_hicolor_DATA = elfres.svg

EXTRA_DIST = \
	embed-resources.sh \
	gears.png \
	one-canvas.svg

# "elficon" is the same program (it works on icons when called with that name)
install-exec-hook:
	cd "$(DESTDIR)$(bindir)" && rm -f elficon && $(LN_S) elfres elficon

uninstall-hook:
	rm -f "$(DESTDIR)$(bindir)/elficon"

# Refresh the caches when installing into the real system (the packaging tools
# take care of this for packages)
install-data-hook:
	@if test -z "$(DESTDIR)"; then \
		if test -n "$(GTK_UPDATE_ICON_CACHE)"; then $(GTK_UPDATE_ICON_CACHE) -q -t -f "$(datadir)/icons/hicolor" || :; fi; \
		if test -n "$(UPDATE_DESKTOP_DATABASE)"; then $(UPDATE_DESKTOP_DATABASE) -q "$(datadir)/applications" || :; fi; \
	fi

# Add the icon, UI file, and "gears image" and the translations to our binary
if EMBED_RESOURCES
all-local: embed-stamp

embed-stamp: elfres$(EXEEXT) embed-resources.sh elfres.ui gears.svg one-canvas.svg $(top_srcdir)/po/LINGUAS
	$(AM_V_GEN)$(SHELL) $(srcdir)/embed-resources.sh ./elfres$(EXEEXT) $(srcdir) $(top_srcdir)/po && touch $@

CLEANFILES = embed-stamp
endif

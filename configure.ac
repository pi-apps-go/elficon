AC_PREREQ([2.69])
AC_INIT([elfres],[0.7.0],[],[elfres])
AC_CONFIG_SRCDIR([src/elfres.c])
AC_CONFIG_AUX_DIR([build-aux])
AC_CONFIG_MACRO_DIRS([m4])
AC_CONFIG_HEADERS([config.h])
AM_INIT_AUTOMAKE([foreign subdir-objects -Wall])
AM_SILENT_RULES([yes])

AC_USE_SYSTEM_EXTENSIONS
AC_PROG_CC
AC_PROG_INSTALL
AC_PROG_LN_S
PKG_PROG_PKG_CONFIG

## Internationalization
AM_GNU_GETTEXT([external])
AM_GNU_GETTEXT_VERSION([0.19])

## The libelfres library (it provides the libr API)
PKG_CHECK_MODULES([LIBELFRES], [libelfres >= 0.7.0])

## Handle GUI configuration
AC_ARG_ENABLE([gui],
	[AS_HELP_STRING([--disable-gui], [disable the elfres GTK+ 3 graphical interface])],
	[enable_gui=$enableval], [enable_gui=yes])
AS_IF([test "x$enable_gui" = "xyes"], [
	PKG_CHECK_MODULES([GTK], [gtk+-3.0 >= 3.20])
	PKG_CHECK_MODULES([LIBELFRES_GTK], [libelfres-gtk >= 0.7.0])
	AC_DEFINE([GUI_ENABLED], [1], [Build the graphical interface])
], [
	AC_DEFINE([GUI_ENABLED], [0], [Build the graphical interface])
])
AM_CONDITIONAL([GUI_ENABLED], [test "x$enable_gui" = "xyes"])
AC_SUBST([enable_gui])

## Embedding of the resources (user interface, icon, translations) into the elfres binary
# The binary that was just built has to be run to do this, which is not possible
# when cross compiling (the installed data files are used as fallback then).
AC_ARG_ENABLE([embed],
	[AS_HELP_STRING([--disable-embed], [do not embed the resources into the elfres binary])],
	[enable_embed=$enableval], [enable_embed=yes])
AS_IF([test "x$cross_compiling" = "xyes" -a "x$enable_embed" = "xyes"], [
	AC_MSG_NOTICE([cross compiling: the resources are not embedded in the binary])
	enable_embed=no
])
AM_CONDITIONAL([EMBED_RESOURCES], [test "x$enable_embed" = "xyes"])

## Desktop integration
AC_PATH_PROG([GTK_UPDATE_ICON_CACHE], [gtk-update-icon-cache])
AC_PATH_PROG([UPDATE_DESKTOP_DATABASE], [update-desktop-database])
AC_PATH_PROG([DESKTOP_FILE_VALIDATE], [desktop-file-validate])

AC_CONFIG_FILES([
	Makefile
	po/Makefile.in
	src/Makefile
	man/Makefile
	tests/Makefile
])
AC_OUTPUT

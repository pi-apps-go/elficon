# elfres / elficon - manage application resources in ELF binaries

`elfres` adds, retrieves, lists and removes resources (icons, translations,
user interface files, any data) in ELF executables and shared libraries, using
the [libelfres](https://github.com/pi-apps-go/libr) library (the `libr` API).
`elficon` is the same program working on icons (it behaves that way when it is
called by that name).  Binaries of any architecture can be modified, including
stripped and PIE programs, and `elfres` embeds its own user interface, icon
and translations in itself.

This is a modernised version of the original elfres/elficon (unmaintained since
2011): GTK 3, a native file based resource backend, correct exit codes and
nothing is written to a file when an operation fails.

> [!NOTE]
> This application is a technology demonstration, at this point please DO NOT
> consider this implementation to be a specification for how ELF icons will be
> supported by desktop environments.  With that said, this application and the
> associated "libelfres" resource library provide a solid mechanism for managing
> application resources that you are free to use in your own applications.
> See https://wiki.ubuntu.com/ELFIconSpec for a detailed proposal.

## Usage

```sh
elfres -l program                        # list the resources
elfres -a program name file              # add (or replace) a resource
elfres -r program name file              # save a resource to a file
elfres -c program name                   # remove a resource
elfres -i [program]                      # graphical interface

elficon -s program "$(uuidgen)"          # an icon needs a UUID first
elficon -a program icon-name icon.svg    # add an SVG icon
elficon -f program 48 out.svg            # find the icon that fits a size best
elficon -g program                       # show the UUID
elficon -k one-canvas.svg                # check an SVG with the icons of all sizes (see below)
```

See `man elfres` and `man elficon`.  The exit status is 0 on success, 64 for a
wrong command line, 70 when the operation failed and 74 when the changes could
not be written.

### The icon canvas

`elfres` carries its own icon as a "one canvas" SVG: one document with the icon of every size, where a
rectangle called `iconlayer-48x48` (and so on) marks the part of the canvas for each size.  When you edit
`src/one-canvas.svg` in another editor, run `elficon -k yourfile.svg`: it lists the areas that were found, or
explains what is missing.  The most common reason is that the editor did not write the names of the layers:
**Figma** only writes them when *Include "id" attribute* is turned on in the SVG export settings (it is off by
default), and does not export layers that are hidden.  The build checks `src/one-canvas.svg` the same way
and stops if there are no areas.  The format is described in libelfres' `doc/one-canvas.md`.

`pathicons.sh` is a demonstration that embeds the icons of the installed
applications in their binaries (dry run unless `--apply` is given, read the
warning in the script first).

## Building

libelfres has to be installed first (`libelfres-dev`, `libelfres-gtk-dev`).

```sh
sudo apt-get install build-essential autoconf automake libtool pkgconf gettext autopoint \
     libelfres-dev libelfres-gtk-dev libgtk-3-dev desktop-file-utils
./autogen.sh
./configure --prefix=/usr          # --disable-gui builds the command line tool only
make
make check
sudo make install
```

The build runs the new binary to embed its resources (see
`src/embed-resources.sh`).  That is skipped when cross compiling or with
`--disable-embed`, the program then uses the installed copies in
`$(pkgdatadir)` and the installed translations.

## Building the Debian package

```sh
sudo apt-get install build-essential debhelper dpkg-dev autopoint gettext \
     libelfres-dev libelfres-gtk-dev libgtk-3-dev pkgconf desktop-file-utils
dpkg-buildpackage -us -uc -b      # the .deb is written to the parent directory
```

(libelfres comes from the `libr` source package, which builds
`libelfres0`, `libelfres-dev`, `libelfres-gtk0` and `libelfres-gtk-dev`.)

## License

MIT/X/Expat, see `COPYING`.

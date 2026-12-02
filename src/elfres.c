/*
 *
 *  Copyright (c) 2008-2011 Erich E. Hoover
 *
 *  elfres - Adds resources into ELF files
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 * To provide feedback, report bugs, or otherwise contact me:
 * ehoover at mines dot edu
 *
 */


#include "config.h"

/* Obtaining command-line options */
#include <getopt.h>

/* Internationalization support */
#include <libr-i18n.h>
#include <locale.h>

#include <errno.h>
#include <stdarg.h>
#include <limits.h>

#include "elfres.h"

/* Set when the GUI is running */
int gui_running = FALSE;

typedef enum {
	PARAM_PROGNAME      = 0,
	PARAM_OPTIONS       = 1,
	PARAM_ELF_FILE      = 2,
	PARAM_UUID          = 3,
	PARAM_RESOURCE_NAME = 3,
	PARAM_ICON_NAME     = 3,
	PARAM_ICON_SIZE     = 3,
	PARAM_RESOURCE_FILE = 4,
	PARAM_ICON_FILE     = 4,
} eParams;

typedef struct {
	const char *short_options;
	const struct option *long_options;
	const char *const *descriptions;
	int count;
} Options;

static const struct option elficon_long_options[] = {
	{"add-icon", 0, 0, 'a'},
	{"clear-icons", 0, 0, 'c'},
	{"find-icon", 0, 0, 'f'},
	{"get-uuid", 0, 0, 'g'},
	{"check-canvas", 0, 0, 'k'},
	{"retrieve-icon", 0, 0, 'r'},
	{"set-uuid", 0, 0, 's'},
	{"version", 0, 0, 'v'},
	{NULL, 0, 0, 0}
};

static const char *const elficon_descriptions[] = {
	N_("add an icon to the ELF file"),
	N_("clear the file's ELF icon"),
	N_("find an ELF icon in the file by closest size"),
	N_("get the icon UUID for the file"),
	N_("check an SVG file that holds the icons of all sizes (a \"one canvas\" file)"),
	N_("retrieve an icon from the ELF file"),
	N_("set the icon UUID for the ELF file"),
	N_("display the current application revision"),
};

static const Options elficon_options = {"acfgkrsv", elficon_long_options, elficon_descriptions, 8};

static const struct option elfres_long_options[] = {
	{"add", 0, 0, 'a'},
	{"clear", 0, 0, 'c'},
#if GUI_ENABLED
	{"interface", 0, 0, 'i'},
#endif /* GUI_ENABLED */
	{"list", 0, 0, 'l'},
	{"retrieve", 0, 0, 'r'},
	{"version", 0, 0, 'v'},
	{NULL, 0, 0, 0}
};

static const char *const elfres_descriptions[] = {
	N_("add a resource to the ELF file"),
	N_("clear an ELF file resource"),
#if GUI_ENABLED
	N_("open the elfres graphic interface"),
#endif /* GUI_ENABLED */
	N_("list libr-compatible resources"),
	N_("retrieve a resource from the ELF file"),
	N_("display the current application revision"),
};

static const Options elfres_options = {
#if GUI_ENABLED
	"acilrv", elfres_long_options, elfres_descriptions, 6
#else /* GUI_ENABLED=0 */
	"aclrv", elfres_long_options, elfres_descriptions, 5
#endif /* GUI_ENABLED */
};

typedef enum {
	MODE_NONE,
	MODE_ADD_RESOURCE,
	MODE_CLEAR_RESOURCE,
	MODE_RETRIEVE_RESOURCE,
	MODE_LIST_RESOURCES,
	MODE_ADD_ICON,
	MODE_RETRIEVE_ICON,
	MODE_CLEAR_ICON,
	MODE_SET_UUID,
	MODE_GET_UUID,
	MODE_FIND_ICON,
	MODE_CHECK_CANVAS,
	MODE_LAUNCH_GUI
} eMode;

typedef enum {
	ARGS_OK,      /* run the requested mode */
	ARGS_DONE,    /* nothing left to do (for example the version was printed) */
	ARGS_USAGE    /* invalid arguments, the usage was printed */
} eArgs;

/*
 * Report an error on the console
 */
void con_err(const char *format, ...)
{
	va_list args;

	va_start(args, format);
	vfprintf(stderr, format, args);
	va_end(args);
	fputc('\n', stderr);
}

#if !GUI_ENABLED
void gui_err(const char *format, ...)
{
	va_list args;

	va_start(args, format);
	vfprintf(stderr, format, args);
	va_end(args);
	fputc('\n', stderr);
}
#endif /* GUI_ENABLED */

/*
 * The name of the program (without the path it was called with)
 */
static const char *program_name(const char *argv0)
{
	const char *slash = strrchr(argv0, '/');

	return slash ? slash + 1 : argv0;
}

/*
 * When the program is called "elficon" it works on icons
 */
static int icon_mode(const char *argv0)
{
	return strncmp(program_name(argv0), "elficon", 7) == 0;
}

/*
 * Return the size of the file represented by the file handle
 */
static off_t file_size(FILE *file)
{
	struct stat file_stat;

	if(fstat(fileno(file), &file_stat) == ERROR)
		return ERROR;
	return file_stat.st_size;
}

/*
 * Output the application version
 */
static void output_version(const char *progname)
{
	printf(_("%s: Version %s\n"), progname, VERSION);
}

/*
 * Print the list of options
 */
static void print_options(const Options *options)
{
	int i;

	for(i = 0; i < options->count; i++)
	{
		fprintf(stderr, "\t-%c, --%s\t= %s\n", options->short_options[i],
			options->long_options[i].name, gettext(options->descriptions[i]));
	}
}

/*
 * Use command-line arguments to set the appropriate data mode
 */
static eArgs handle_arguments(int argc, char **argv, eMode *mode)
{
	int required_params = 0;
	int c;

	opterr = 0;  /* Prevent automatic getopt() error message */
	*mode = MODE_NONE;
	/*
	 * Normal mode of operation is for general resources, if the application
	 * is named "elficon" then it is specifically for icons
	 */
	if(icon_mode(argv[PARAM_PROGNAME]))
	{
		while((c = getopt_long(argc, argv, elficon_options.short_options, elficon_options.long_options, NULL)) != EOF)
		{
			switch(c)
			{
				case 'a':
					*mode = MODE_ADD_ICON;
					required_params = 5;
					break;
				case 'c':
					*mode = MODE_CLEAR_ICON;
					required_params = 3;
					break;
				case 'f':
					*mode = MODE_FIND_ICON;
					required_params = 5;
					break;
				case 'g':
					*mode = MODE_GET_UUID;
					required_params = 3;
					break;
				case 'k':
					*mode = MODE_CHECK_CANVAS;
					required_params = 3;
					break;
				case 'r':
					*mode = MODE_RETRIEVE_ICON;
					required_params = 5;
					break;
				case 's':
					*mode = MODE_SET_UUID;
					required_params = 4;
					break;
				case 'v':
					output_version(program_name(argv[PARAM_PROGNAME]));
					return ARGS_DONE;
				default:
					goto print_icon_usage;
			}
		}
		if(*mode == MODE_NONE || argc != required_params)
			goto print_icon_usage;
	}
	else
	{
		while((c = getopt_long(argc, argv, elfres_options.short_options, elfres_options.long_options, NULL)) != EOF)
		{
			switch(c)
			{
				case 'a':
					*mode = MODE_ADD_RESOURCE;
					required_params = 5;
					break;
				case 'c':
					*mode = MODE_CLEAR_RESOURCE;
					required_params = 4;
					break;
#if GUI_ENABLED
				case 'i':
					*mode = MODE_LAUNCH_GUI;
					required_params = -1;
					break;
#endif /* GUI_ENABLED */
				case 'l':
					*mode = MODE_LIST_RESOURCES;
					required_params = 3;
					break;
				case 'r':
					*mode = MODE_RETRIEVE_RESOURCE;
					required_params = 5;
					break;
				case 'v':
					output_version(program_name(argv[PARAM_PROGNAME]));
					return ARGS_DONE;
				default:
					goto print_rc_usage;
			}
		}
		if(*mode == MODE_NONE || (required_params != -1 && argc != required_params))
			goto print_rc_usage;
	}
	return ARGS_OK;
print_rc_usage:
	fprintf(stderr, _("usage: %s [options] elf-file-name section-name resource-file-name\n"), program_name(argv[PARAM_PROGNAME]));
	print_options(&elfres_options);
	return ARGS_USAGE;
print_icon_usage:
	fprintf(stderr, _("usage: %s [-a|-r] elf-file-name icon-name svg-file-name\n"), program_name(argv[PARAM_PROGNAME]));
	fprintf(stderr, _("usage: %s [-c|-g] elf-file-name\n"), program_name(argv[PARAM_PROGNAME]));
	fprintf(stderr, _("usage: %s [-k] svg-file-name\n"), program_name(argv[PARAM_PROGNAME]));
	fprintf(stderr, _("usage: %s [-s] elf-file-name uuid\n"), program_name(argv[PARAM_PROGNAME]));
	print_options(&elficon_options);
	return ARGS_USAGE;
}

/*
 * Add a resource to an ELF file
 */
int add_resource(libr_file *libr_handle, const char *resource_name, const char *input_file)
{
	char *buffer = NULL;
	FILE *handle = NULL;
	off_t size;
	size_t len;
	int ret = FALSE;

	if((handle = fopen(input_file, "rb")) == NULL)
	{
		errorf(_("open \"%s\" failed: %m"), input_file);
		return FALSE;
	}
	/* Get the size of the file */
	if((size = file_size(handle)) == ERROR || size < 0)
	{
		errorf(_("failed to obtain file size: %m"));
		goto done_handle;
	}
	/* Allocate the buffer for the uncompressed data (an empty file is a valid resource) */
	buffer = (char *) malloc(size > 0 ? (size_t) size : 1);
	if(buffer == NULL)
	{
		errorf(_("failed to create buffer: %m"));
		goto done_handle;
	}
	/* Read the uncompressed data from the disk */
	len = fread(buffer, 1, (size_t) size, handle);
	if(len != (size_t) size)
	{
		if(ferror(handle))
			errorf(_("failed to read input file: %m"));
		else
			errorf(_("failed to read entire file."));
		goto done_buffer;
	}
	/* Compress the data */
	if(!libr_write(libr_handle, (char *) resource_name, buffer, (size_t) size, LIBR_COMPRESSED, LIBR_OVERWRITE))
	{
		errorf(_("failed to write ELF resource: %s"), libr_errmsg());
		goto done_buffer;
	}

	ret = TRUE;
	/* Close remaining resources */
done_buffer:
	free(buffer);
done_handle:
	fclose(handle);
	return ret;
}

/*
 * Get a resource stored in an ELF file
 */
int get_resource(libr_file *handle, const char *section_name, const char *output_file)
{
	size_t buffer_size = 0;
	char *buffer = NULL;
	FILE *file = NULL;
	int ret = FALSE;

	/* Get the resource from the ELF binary */
	if(!libr_size(handle, (char *) section_name, &buffer_size))
	{
		errorf(_("failed to obtain ELF resource size: %s"), libr_errmsg());
		return FALSE;
	}
	/* Get the resource from the ELF file */
	buffer = (char *) malloc(buffer_size > 0 ? buffer_size : 1);
	if(buffer == NULL)
	{
		errorf(_("failed to create buffer: %m"));
		return FALSE;
	}
	if(!libr_read(handle, (char *) section_name, buffer))
	{
		errorf(_("failed to obtain ELF resource: %s"), libr_errmsg());
		goto fail;
	}
	/* Store the resource to the disk */
	if((file = fopen(output_file, "wb")) == NULL)
	{
		errorf(_("open \"%s\" failed: %m"), output_file);
		goto fail;
	}
	if(buffer_size > 0 && fwrite(buffer, 1, buffer_size, file) != buffer_size)
	{
		errorf(_("failed to write output file: %m"));
		goto fail;
	}
	ret = TRUE;

fail:
	/* Close remaining resources */
	if(file != NULL && fclose(file) != 0 && ret)
	{
		errorf(_("failed to write output file: %m"));
		ret = FALSE;
	}
	free(buffer);
	return ret;
}

/*
 * Clear a resource stored in an ELF file
 */
static int clear_resource(libr_file *handle, const char *resource_name)
{
	if(!libr_clear(handle, (char *) resource_name))
	{
		errorf(_("failed to remove resource: %s"), libr_errmsg());
		return FALSE;
	}
	return TRUE;
}

/*
 * List all libr-compatible resources
 */
static int list_resources(libr_file *handle)
{
	unsigned int i, res = libr_resources(handle);
	int ret = TRUE;

	if(res == 0)
	{
		printf(_("The file contains no libr-compatible resources.\n"));
		return TRUE;
	}
	printf(_("%u resource(s):\n"), res);
	for(i = 0; i < res; i++)
	{
		char *name = libr_list(handle, i);

		if(name == NULL)
		{
			errorf(_("failed to list resource %u: %s"), i, libr_errmsg());
			ret = FALSE;
			continue;
		}
		printf(_("resource %u: %s\n"), i, name);
		free(name);
	}
	return ret;
}

/*
 * Check an SVG file that holds the icons of all sizes: what are the areas of the icons, or why are there none
 */
static int check_canvas(const char *file)
{
	const size_t max_size = 64 * 1024 * 1024;
	char *buffer = NULL, *report = NULL;
	FILE *handle;
	off_t size;
	int areas, ret = EX_DATAERR;

	if((handle = fopen(file, "rb")) == NULL)
	{
		errorf(_("open \"%s\" failed: %m"), file);
		return EX_NOINPUT;
	}
	if((size = file_size(handle)) == ERROR || size < 0 || (size_t) size > max_size)
	{
		errorf(_("failed to obtain file size: %m"));
		fclose(handle);
		return EX_DATAERR;
	}
	buffer = (char *) malloc((size_t) size + 1);
	report = (char *) malloc(65536);
	if(buffer == NULL || report == NULL)
	{
		errorf(_("failed to create buffer: %m"));
		ret = EX_OSERR;
		goto done;
	}
	if(fread(buffer, 1, (size_t) size, handle) != (size_t) size)
	{
		errorf(_("failed to read input file: %m"));
		goto done;
	}
	buffer[size] = '\0';
	areas = libr_icon_canvas_check(buffer, report, 65536);
	/* (the explanation is in English, like the messages of the library) */
	fputs(report, areas > 0 ? stdout : stderr);
	if(areas > 0)
		ret = EX_OK;
done:
	free(buffer);
	free(report);
	fclose(handle);
	return ret;
}

/*
 * Started from console
 */
static int main_console(int argc, char **argv)
{
	libr_access_t access = LIBR_READ;
	libr_file *handle = NULL;
	int ret = EX_OK;
	eArgs args;
	eMode mode;

	/* Process command-line arguments */
	args = handle_arguments(argc, argv, &mode);
	if(args == ARGS_DONE)
		return EX_OK;
	if(args == ARGS_USAGE)
		return EX_USAGE;
#if GUI_ENABLED
	if(mode == MODE_LAUNCH_GUI)
		return main_gui(argc, argv);
#endif /* GUI_ENABLED */

	/* (this works on an SVG file, not on an ELF file) */
	if(mode == MODE_CHECK_CANVAS)
		return check_canvas(argv[PARAM_ELF_FILE]);

	/* Open the ELF file to be edited */
	if(mode == MODE_CLEAR_ICON || mode == MODE_CLEAR_RESOURCE
	 || mode == MODE_ADD_ICON || mode == MODE_ADD_RESOURCE
	 || mode == MODE_SET_UUID)
	{
		access = LIBR_READ_WRITE;
	}
	if((handle = libr_open(argv[PARAM_ELF_FILE], access)) == NULL)
	{
		errorf(_("failed to open file \"%s\": %s"), argv[PARAM_ELF_FILE], libr_errmsg());
		return EX_SOFTWARE;
	}

	/* Perform the requested user operation */
	switch(mode)
	{
		case MODE_FIND_ICON:
		{
			unsigned long icon_size;
			libr_icon *icon = NULL;
			char *end = NULL;

			errno = 0;
			icon_size = strtoul(argv[PARAM_ICON_SIZE], &end, 10);
			if(*argv[PARAM_ICON_SIZE] == '\0' || *end != '\0' || errno != 0 || icon_size == 0 || icon_size > UINT_MAX)
			{
				errorf(_("invalid icon size \"%s\""), argv[PARAM_ICON_SIZE]);
				ret = EX_USAGE;
				break;
			}
			icon = libr_icon_geticon_bysize(handle, (unsigned int) icon_size);
			if(icon == NULL)
			{
				errorf(_("failed to obtain ELF icon: %s"), libr_errmsg());
				ret = EX_SOFTWARE;
				break;
			}
			if(!libr_icon_save(icon, argv[PARAM_ICON_FILE]))
			{
				errorf(_("failed to save the icon to a file: %s"), libr_errmsg());
				ret = EX_SOFTWARE;
			}
			libr_icon_close(icon);
		}	break;
		case MODE_GET_UUID:
		{
			char uuid[UUIDSTR_LENGTH];

			if(!libr_icon_getuuid(handle, uuid))
			{
				errorf(_("Failed to get UUID: %s"), libr_errmsg());
				ret = EX_SOFTWARE;
				break;
			}
			printf("%s\n", uuid);
		}	break;
		case MODE_SET_UUID:
			if(!libr_icon_setuuid(handle, argv[PARAM_UUID]))
			{
				errorf(_("Failed to set UUID: %s"), libr_errmsg());
				ret = EX_SOFTWARE;
			}
			break;
		case MODE_LIST_RESOURCES:
			if(!list_resources(handle))
				ret = EX_SOFTWARE;
			break;
		case MODE_CLEAR_ICON:
			if(!clear_resource(handle, ICON_SECTION))
				ret = EX_SOFTWARE;
			break;
		case MODE_CLEAR_RESOURCE:
			if(!clear_resource(handle, argv[PARAM_RESOURCE_NAME]))
				ret = EX_SOFTWARE;
			break;
		case MODE_ADD_ICON:
		{
			libr_icon *icon = NULL;

			icon = libr_icon_newicon_byfile(LIBR_SVG, 0, argv[PARAM_ICON_FILE]);
			if(icon == NULL)
			{
				errorf(_("failed to open icon file \"%s\": %s"), argv[PARAM_ICON_FILE], libr_errmsg());
				ret = EX_SOFTWARE;
				break;
			}
			if(!libr_icon_write(handle, icon, argv[PARAM_ICON_NAME], LIBR_OVERWRITE))
			{
				errorf(_("failed to add icon to ELF file: %s"), libr_errmsg());
				ret = EX_SOFTWARE;
			}
			libr_icon_close(icon);
		}	break;
		case MODE_ADD_RESOURCE:
			if(!add_resource(handle, argv[PARAM_RESOURCE_NAME], argv[PARAM_RESOURCE_FILE]))
				ret = EX_SOFTWARE;
			break;
		case MODE_RETRIEVE_ICON:
		{
			libr_icon *icon = NULL;

			icon = libr_icon_geticon_byname(handle, argv[PARAM_ICON_NAME]);
			if(icon == NULL)
			{
				errorf(_("failed to get icon named \"%s\": %s"), argv[PARAM_ICON_NAME], libr_errmsg());
				ret = EX_SOFTWARE;
				break;
			}
			if(!libr_icon_save(icon, argv[PARAM_ICON_FILE]))
			{
				errorf(_("failed to save the icon to a file: %s"), libr_errmsg());
				ret = EX_SOFTWARE;
			}
			libr_icon_close(icon);
		}	break;
		case MODE_RETRIEVE_RESOURCE:
			if(!get_resource(handle, argv[PARAM_RESOURCE_NAME], argv[PARAM_RESOURCE_FILE]))
				ret = EX_SOFTWARE;
			break;
		default:
			errorf(_("Unhandled operation code."));
			ret = EX_SOFTWARE;
			break;
	}

	/* Close file handle and exit (the changes are only written when everything worked) */
	if(ret != EX_OK && access == LIBR_READ_WRITE)
		libr_discard(handle);
	else
	{
		libr_close(handle);
		if(access == LIBR_READ_WRITE && libr_errno() != LIBR_OK)
		{
			errorf(_("failed to write the changes: %s"), libr_errmsg());
			ret = EX_IOERR;
		}
	}
	return ret;
}

/*
 * Main execution routine
 */
int main(int argc, char **argv)
{
	/* The translations are installed, the ones embedded in the binary take preference */
	setlocale(LC_ALL, "");
	bindtextdomain(PACKAGE, LOCALEDIR);
	textdomain(PACKAGE);
	libr_i18n_autoload(PACKAGE);
#if GUI_ENABLED
	/* Check to see if the application was launched from the command-line
	 * NOTE: Also allow GUI applications to call the "console version if there are parameters.
	 */
	if(icon_mode(argv[PARAM_PROGNAME]) || getenv("TERM") != NULL || argc != 1)
		return main_console(argc, argv);
	else
		return main_gui(argc, argv);
#else /* GUI_ENABLED=0 */
	return main_console(argc, argv);
#endif /* GUI_ENABLED */
}

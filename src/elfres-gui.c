/*
 *
 *  Copyright (c) 2008-2011 Erich Hoover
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

#if GUI_ENABLED

/* Handle GTK 3 and GtkBuilder */
#include <gtk/gtk.h>

/* Use libelfres GTK+ convenience routines */
#include <libr-gtk.h>

/* Internationalization support */
#include <libr-i18n.h>

#include <stdarg.h>

#include "elfres.h"

#define UI_SECTION      ".ui"
#define UI_FILE         "elfres.ui"
#define GEARS_SECTION   "gears.svg"
#define GEARS_SIZE      64

/* The state of the graphical interface */
typedef struct {
	GtkBuilder *builder;
	GtkWindow *window;
	GtkTreeView *list;
	GtkListStore *store;
	GtkLabel *activefile;
	GtkWidget *getfile, *add, *save, *remove, *apply;
	libr_file *handle;   /* the open ELF file (NULL if there is none) */
	char *path;          /* the full path of the open file */
	gboolean writable;   /* the file can be modified */
	gboolean dirty;      /* there are changes that were not written yet */
} Gui;

static Gui gui;

/* Forward declarations */
static gboolean gui_apply(void);

/*
 * Return the requested widget from GtkBuilder
 */
static GtkWidget *get_widget(const char *name)
{
	return GTK_WIDGET(gtk_builder_get_object(gui.builder, name));
}

static void on_message_response(GtkWidget *dialog, gint response, gpointer user_data)
{
	(void) response;
	(void) user_data;
	gtk_widget_destroy(dialog);
}

/*
 * Open a gui error dialog for problems
 * NOTE: call errorf() and it will choose to use this function if appropriate.
 */ 
void gui_err(const char *format, ...)
{
	GtkWidget *dialog;
	va_list args;
	char *message;
	
	va_start(args, format);
	message = g_strdup_vprintf(format, args);
	va_end(args);
	dialog = gtk_message_dialog_new(gui.window, GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, "%s", message);
	g_signal_connect(dialog, "response", G_CALLBACK(on_message_response), NULL);
	gtk_widget_show(dialog);
	g_free(message);
}

/*
 * Update which of the buttons can be used
 */
static void gui_update_buttons(void)
{
	GtkTreeSelection *selection = gtk_tree_view_get_selection(gui.list);
	gboolean selected = gtk_tree_selection_get_selected(selection, NULL, NULL);
	gboolean open = (gui.handle != NULL);
	
	gtk_widget_set_sensitive(GTK_WIDGET(gui.list), open);
	gtk_widget_set_sensitive(gui.add, open && gui.writable);
	gtk_widget_set_sensitive(gui.save, open && selected);
	gtk_widget_set_sensitive(gui.remove, open && gui.writable && selected);
	gtk_widget_set_sensitive(gui.apply, open && gui.writable && gui.dirty);
}

/*
 * Return the name of the selected resource (to be freed by the caller)
 */
static char *gui_selected_resource(void)
{
	GtkTreeSelection *selection = gtk_tree_view_get_selection(gui.list);
	GtkTreeModel *model = NULL;
	GtkTreeIter iter;
	char *resource = NULL;
	
	if(!gtk_tree_selection_get_selected(selection, &model, &iter))
	{
		errorf(_("No resource selected."));
		return NULL;
	}
	gtk_tree_model_get(model, &iter, 0, &resource, -1);
	return resource;
}

/*
 * Is the resource in the list?
 */
static gboolean gui_list_contains(const char *name)
{
	GtkTreeModel *model = GTK_TREE_MODEL(gui.store);
	GtkTreeIter iter;
	gboolean found = FALSE;
	gboolean more = gtk_tree_model_get_iter_first(model, &iter);
	
	while(more && !found)
	{
		char *item = NULL;
		
		gtk_tree_model_get(model, &iter, 0, &item, -1);
		found = (item != NULL && strcmp(item, name) == 0);
		g_free(item);
		more = gtk_tree_model_iter_next(model, &iter);
	}
	return found;
}

/*
 * Fill the list with the resources of the open file
 */
static void gui_fill_list(void)
{
	unsigned int i, res;
	
	gtk_list_store_clear(gui.store);
	if(gui.handle == NULL)
		return;
	res = libr_resources(gui.handle);
	for(i = 0; i < res; i++)
	{
		char *name = libr_list(gui.handle, i);
		GtkTreeIter iter;
		
		if(name == NULL)
		{
			errorf(_("failed to list resource %u: %s"), i, libr_errmsg());
			continue;
		}
		gtk_list_store_append(gui.store, &iter);
		gtk_list_store_set(gui.store, &iter, 0, name, -1);
		free(name);
	}
}

/*
 * Show the name of the open file
 */
static void gui_update_title(void)
{
	char *base, *text;
	
	if(gui.path == NULL)
	{
		gtk_label_set_text(gui.activefile, _("No File Open"));
		return;
	}
	base = g_path_get_basename(gui.path);
	text = g_strdup_printf("%s%s", base, gui.writable ? "" : _(" (read-only)"));
	gtk_label_set_text(gui.activefile, text);
	gtk_widget_set_tooltip_text(GTK_WIDGET(gui.activefile), gui.path);
	g_free(text);
	g_free(base);
}

/*
 * Open the ELF file (for editing if the file permissions allow that, otherwise read-only)
 * and show its resources
 */
static gboolean gui_open_path(const char *path)
{
	libr_file *handle;
	gboolean writable = TRUE;
	
	handle = libr_open((char *) path, LIBR_READ_WRITE);
	if(handle == NULL && libr_errno() == LIBR_ERROR_WRITEPERM)
	{
		writable = FALSE;
		handle = libr_open((char *) path, LIBR_READ);
	}
	if(handle == NULL)
	{
		errorf(_("failed to open the executable (%s) for resources: %s"), path, libr_errmsg());
		return FALSE;
	}
	/* Everything is fine, the previous file is not needed any more */
	if(gui.handle != NULL)
		libr_discard(gui.handle);
	g_free(gui.path);
	gui.handle = handle;
	gui.path = g_strdup(path);
	gui.writable = writable;
	gui.dirty = FALSE;
	gui_fill_list();
	gui_update_title();
	gui_update_buttons();
	return TRUE;
}

/*
 * Write the changes to the ELF file and show what it looks like now
 */
static gboolean gui_apply(void)
{
	char *path = g_strdup(gui.path);
	gboolean ok = TRUE;
	
	/* Write changes to disk */
	libr_close(gui.handle);
	gui.handle = NULL;
	if(libr_errno() != LIBR_OK)
	{
		errorf(_("failed to write the changes: %s"), libr_errmsg());
		ok = FALSE;
	}
	gui.dirty = FALSE;
	/* Re-open the file (so the list shows what really is in the file) */
	if(!gui_open_path(path))
	{
		g_free(gui.path);
		gui.path = NULL;
		gui_fill_list();
		gui_update_title();
		gui_update_buttons();
		ok = FALSE;
	}
	g_free(path);
	return ok;
}

/*
 * Ask the user what to do with changes that were not written, returns TRUE if
 * it is fine to continue (the changes were saved or are to be discarded).
 */
static gboolean gui_confirm_discard(void)
{
	GtkWidget *dialog;
	gint response;
	
	if(!gui.dirty || gui.handle == NULL)
		return TRUE;
	dialog = gtk_message_dialog_new(gui.window, GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, "%s", _("Save the changes to the ELF file?"));
	gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", _("The changes are lost if they are not saved."));
	gtk_dialog_add_buttons(GTK_DIALOG(dialog), _("_Discard Changes"), GTK_RESPONSE_REJECT,
		_("_Cancel"), GTK_RESPONSE_CANCEL, _("_Save"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
	response = gtk_dialog_run(GTK_DIALOG(dialog));
	gtk_widget_destroy(dialog);
	if(response == GTK_RESPONSE_ACCEPT)
		return gui_apply();
	return (response == GTK_RESPONSE_REJECT);
}

/*
 * Create a (native) file chooser and show it, the handler is called with the response.
 */
static GtkFileChooserNative *gui_run_chooser(const char *title, GtkFileChooserAction action, const char *accept,
	GCallback handler)
{
	GtkFileChooserNative *native;
	
	native = gtk_file_chooser_native_new(title, gui.window, action, accept, _("_Cancel"));
	gtk_native_dialog_set_modal(GTK_NATIVE_DIALOG(native), TRUE);
	g_signal_connect(native, "response", handler, NULL);
	gtk_native_dialog_show(GTK_NATIVE_DIALOG(native));
	return native;
}

/*
 * Handle response from the add resource dialog
 */
static void on_addresource_response(GtkNativeDialog *dialog, gint response_id, gpointer user_data)
{
	(void) user_data;
	if(response_id == GTK_RESPONSE_ACCEPT && gui.handle != NULL)
	{
		char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
		
		if(filename != NULL)
		{
			char *name = g_path_get_basename(filename);
			
			/* Add the file to the binary */
			if(add_resource(gui.handle, name, filename))
			{
				/* Add the file to the GUI list */
				if(!gui_list_contains(name))
				{
					GtkTreeIter iter;
					
					gtk_list_store_append(gui.store, &iter);
					gtk_list_store_set(gui.store, &iter, 0, name, -1);
				}
				gui.dirty = TRUE;
				gui_update_buttons();
			}
			g_free(name);
			g_free(filename);
		}
	}
	g_object_unref(dialog);
}

/*
 * Handle response from the open file dialog
 */
static void on_openfile_response(GtkNativeDialog *dialog, gint response_id, gpointer user_data)
{
	(void) user_data;
	if(response_id == GTK_RESPONSE_ACCEPT)
	{
		char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
		
		if(filename != NULL)
		{
			if(gui_confirm_discard())
				gui_open_path(filename);
			g_free(filename);
		}
	}
	g_object_unref(dialog);
}

/*
 * Handle response from the save resource dialog
 */
static void on_saveresource_response(GtkNativeDialog *dialog, gint response_id, gpointer user_data)
{
	(void) user_data;
	if(response_id == GTK_RESPONSE_ACCEPT && gui.handle != NULL)
	{
		const char *resource = g_object_get_data(G_OBJECT(dialog), "resource");
		char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
		
		if(filename != NULL && resource != NULL)
			get_resource(gui.handle, resource, filename);
		g_free(filename);
	}
	g_object_unref(dialog);
}

/*
 * Allow the user to choose an ELF binary to edit
 */
static void on_getfile_clicked(GtkWidget *widget, gpointer user_data)
{
	(void) widget;
	(void) user_data;
	gui_run_chooser(_("Open ELF File"), GTK_FILE_CHOOSER_ACTION_OPEN, _("_Open"), G_CALLBACK(on_openfile_response));
}

/*
 * Allow the user to choose a resource to add to the ELF binary
 */
static void on_add_clicked(GtkWidget *widget, gpointer user_data)
{
	(void) widget;
	(void) user_data;
	gui_run_chooser(_("Add Resource"), GTK_FILE_CHOOSER_ACTION_OPEN, _("_Add"), G_CALLBACK(on_addresource_response));
}

/*
 * Allow the user to extract the selected resource from the ELF binary
 */
static void on_save_clicked(GtkWidget *widget, gpointer user_data)
{
	GtkFileChooserNative *native;
	char *resource = gui_selected_resource(), *base;
	
	(void) widget;
	(void) user_data;
	if(resource == NULL)
		return;
	native = gui_run_chooser(_("Save Resource"), GTK_FILE_CHOOSER_ACTION_SAVE, _("_Save"), G_CALLBACK(on_saveresource_response));
	/* (resource names can contain directories) */
	base = g_path_get_basename(resource);
	gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(native), base);
	gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(native), TRUE);
	g_object_set_data_full(G_OBJECT(native), "resource", resource, g_free);
	g_free(base);
}

/*
 * Remove the selected resource from the ELF binary
 */
static void on_remove_clicked(GtkWidget *widget, gpointer user_data)
{
	GtkTreeSelection *selection = gtk_tree_view_get_selection(gui.list);
	GtkTreeModel *model = NULL;
	GtkTreeIter iter;
	char *resource = NULL;
	
	(void) widget;
	(void) user_data;
	if(!gtk_tree_selection_get_selected(selection, &model, &iter))
	{
		errorf(_("No resource selected."));
		return;
	}
	gtk_tree_model_get(model, &iter, 0, &resource, -1);
	if(!libr_clear(gui.handle, resource))
	{
		errorf(_("failed to remove resource: %s"), libr_errmsg());
	}
	else
	{
		gtk_list_store_remove(gui.store, &iter);
		gui.dirty = TRUE;
	}
	g_free(resource);
	gui_update_buttons();
}

/*
 * Re-save the ELF binary with the requested changes
 */
static void on_apply_clicked(GtkWidget *widget, gpointer user_data)
{
	(void) widget;
	(void) user_data;
	gui_apply();
}

/*
 * The selection changed, enable the save and remove options
 */
static void on_selection_changed(GtkTreeSelection *selection, gpointer user_data)
{
	(void) selection;
	(void) user_data;
	gui_update_buttons();
}

/*
 * The window is being closed
 */
static gboolean on_window_delete_event(GtkWidget *widget, GdkEvent *event, gpointer user_data)
{
	(void) widget;
	(void) event;
	(void) user_data;
	/* returning TRUE keeps the window open */
	return !gui_confirm_discard();
}

static void on_quit_clicked(GtkWidget *widget, gpointer user_data)
{
	(void) widget;
	(void) user_data;
	if(gui_confirm_discard())
		gtk_widget_destroy(GTK_WIDGET(gui.window));
}

/* The handlers that are referenced by name in the user interface file */
static const struct {
	const char *name;
	GCallback handler;
} gui_handlers[] = {
	{"on_window_delete_event", G_CALLBACK(on_window_delete_event)},
	{"on_getfile_clicked", G_CALLBACK(on_getfile_clicked)},
	{"on_add_clicked", G_CALLBACK(on_add_clicked)},
	{"on_save_clicked", G_CALLBACK(on_save_clicked)},
	{"on_remove_clicked", G_CALLBACK(on_remove_clicked)},
	{"on_apply_clicked", G_CALLBACK(on_apply_clicked)},
	{"on_quit_clicked", G_CALLBACK(on_quit_clicked)},
};

static void gui_connect_signal(GtkBuilder *builder, GObject *object, const gchar *signal_name,
	const gchar *handler_name, GObject *connect_object, GConnectFlags flags, gpointer user_data)
{
	size_t i;
	
	(void) builder;
	(void) user_data;
	for(i = 0; i < G_N_ELEMENTS(gui_handlers); i++)
	{
		if(strcmp(gui_handlers[i].name, handler_name) == 0)
		{
			if(connect_object != NULL)
				g_signal_connect_object(object, signal_name, gui_handlers[i].handler, connect_object, flags);
			else
				g_signal_connect_data(object, signal_name, gui_handlers[i].handler, NULL, NULL, flags);
			return;
		}
	}
	g_warning("unknown signal handler \"%s\" in the user interface", handler_name);
}

/*
 * Load the user interface: from the resources embedded in the binary, if there are none (for
 * example, when cross compiling) then from the installed data file or from the current directory.
 */
static gboolean gui_load_interface(void)
{
	static const char *const files[] = {PKGDATADIR "/" UI_FILE, UI_FILE};
	GList *icons = NULL;
	GError *error = NULL;
	size_t i;
	
	if(libr_gtk_autoload(&gui.builder, &icons, TRUE) && icons != NULL)
	{
		/* the embedded icons are the default window icons now */
		g_list_free_full(icons, g_object_unref);
		return TRUE;
	}
	/* no embedded icon: use the icon of the icon theme */
	gtk_window_set_default_icon_name("elfres");
	if(gui.builder != NULL)
		return TRUE;
	for(i = 0; i < G_N_ELEMENTS(files); i++)
	{
		gui.builder = gtk_builder_new();
		if(gtk_builder_add_from_file(gui.builder, files[i], &error))
			return TRUE;
		g_clear_error(&error);
		g_object_unref(gui.builder);
		gui.builder = NULL;
	}
	errorf(_("failed to load the user interface (embedded in the binary, or \"%s\")"), PKGDATADIR "/" UI_FILE);
	return FALSE;
}

/*
 * Load the image shown in the window (embedded in the binary, or an installed file)
 */
static void gui_load_image(void)
{
	GtkImage *image = GTK_IMAGE(get_widget("image2"));
	GdkPixbuf *pixbuf = NULL;
	libr_file *handle;
	
	if(image == NULL)
		return;
	if((handle = libr_open(NULL, LIBR_READ)) != NULL)
	{
		size_t size = 0;
		char *data = libr_malloc(handle, GEARS_SECTION, &size);
		
		if(data != NULL && size > 0)
		{
			/* (the stream releases the data) */
			GInputStream *stream = g_memory_input_stream_new_from_data(data, (gssize) size, free);
			
			pixbuf = gdk_pixbuf_new_from_stream_at_scale(stream, GEARS_SIZE, GEARS_SIZE, TRUE, NULL, NULL);
			g_object_unref(stream);
		}
		else
			free(data);
		libr_close(handle);
	}
	if(pixbuf == NULL)
		pixbuf = gdk_pixbuf_new_from_file_at_size(PKGDATADIR "/" GEARS_SECTION, GEARS_SIZE, GEARS_SIZE, NULL);
	if(pixbuf != NULL)
	{
		gtk_image_set_from_pixbuf(image, pixbuf);
		g_object_unref(pixbuf);
	}
	else
		gtk_image_set_from_icon_name(image, "preferences-system", GTK_ICON_SIZE_DIALOG);
}

/*
 * Started from desktop
 */
int main_gui(int argc, char **argv)
{
	GtkCellRenderer *renderer;
	const char *filename = NULL;
	int i;
	
	/* Initialize GTK 3 */
	if(!gtk_init_check(&argc, &argv))
	{
		errorf(_("failed to open the display, the graphical interface cannot be used"));
		return EX_UNAVAILABLE;
	}
	g_set_prgname("elfres");
	
	/* Create GtkBuilder and load UI */
	if(!gui_load_interface())
		return EX_SOFTWARE;
	gui.window = GTK_WINDOW(get_widget("elfres"));
	gui.list = GTK_TREE_VIEW(get_widget("resourcelist"));
	gui.activefile = GTK_LABEL(get_widget("activefile"));
	gui.getfile = get_widget("getfile");
	gui.add = get_widget("add");
	gui.save = get_widget("save");
	gui.remove = get_widget("remove");
	gui.apply = get_widget("apply");
	if(!gui.window || !gui.list || !gui.activefile || !gui.getfile || !gui.add || !gui.save || !gui.remove || !gui.apply)
	{
		errorf(_("failed to get the widgets from the user interface"));
		return EX_SOFTWARE;
	}
	
	/* The list of resources */
	gui.store = gtk_list_store_new(1, G_TYPE_STRING);
	renderer = gtk_cell_renderer_text_new();
	gtk_tree_view_insert_column_with_attributes(gui.list, -1, _("Resource"), renderer, "text", 0, NULL);
	gtk_tree_view_set_model(gui.list, GTK_TREE_MODEL(gui.store));
	g_signal_connect(gtk_tree_view_get_selection(gui.list), "changed", G_CALLBACK(on_selection_changed), NULL);
	
	/* Connect signals */
	gtk_builder_connect_signals_full(gui.builder, gui_connect_signal, NULL);
	g_signal_connect(gui.window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
	
	gui_load_image();
	gui_update_title();
	gui_update_buttons();
	
	/* Show the window */
	gtk_widget_show_all(GTK_WIDGET(gui.window));
	gui_running = TRUE;
	
	/* Check if a file was specified on the command line (for -i filename usage) */
	for(i = 1; i < argc; i++)
	{
		if(argv[i][0] != '-' && argv[i][0] != '\0')
		{
			filename = argv[i];
			break;
		}
	}
	if(filename != NULL)
		gui_open_path(filename);
	
	/* Wait for and respond to user operations */
	gtk_main();
	
	/* Cleanup (changes that were not written have been dealt with already) */
	if(gui.handle != NULL)
		libr_discard(gui.handle);
	gui.handle = NULL;
	g_free(gui.path);
	if(gui.store != NULL)
		g_object_unref(gui.store);
	g_object_unref(gui.builder);
	gui_running = FALSE;
	return EX_OK;
}

#endif /* GUI_ENABLED */

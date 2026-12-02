#ifndef __ELFRES_H
#define __ELFRES_H

/* Handle ELF Resources */
#include <libr.h>
#include <libr-icons.h>

/* Handle strings */
#include <string.h>

/* Obtain file information */
#include <sys/stat.h>
#include <stdlib.h>
#include <stdio.h>

/* Handle exit cases and errors */
#include <sysexits.h>

#ifndef FALSE
	#define FALSE 0
#endif
#ifndef TRUE
	#define TRUE 1
#endif

#define ERROR           -1
#define ERROR_BUF        1024
#define ICON_SECTION     ".icon"

#if defined(__GNUC__)
	#define PRINTF_FN(f,a)  __attribute__ ((format (printf, f, a)))
#else
	#define PRINTF_FN(f,a)
#endif

/* Set while the graphical interface is running (errors are then shown in a dialog) */
extern int gui_running;

void gui_err(const char *format, ...) PRINTF_FN(1, 2);
void con_err(const char *format, ...) PRINTF_FN(1, 2);
#define errorf(...)      do { if(gui_running) gui_err(__VA_ARGS__); else con_err(__VA_ARGS__); } while(0)

/* in elfres-gui.c */
int main_gui(int argc, char **argv);

/* Functions shared by both GUI and console execution */
int get_resource(libr_file *handle, const char *section_name, const char *output_file);
int add_resource(libr_file *libr_handle, const char *resource_name, const char *input_file);

#endif /* __ELFRES_H */

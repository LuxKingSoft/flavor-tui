#include <stdio.h>
#include "widget/widget.h"

/*
 * Captura de ratón global.
 *
 * Se define aquí (y no en el header) para tener una única instancia
 * en el proceso. ncurses ya es global y no thread-safe, así que un
 * estático encaja con el resto de la arquitectura.
 */
static flv_widget *g_mouse_capture = NULL;

flv_widget *flv_widget_mouse_capture(void)
{
	return g_mouse_capture;
}

void flv_widget_set_mouse_capture(flv_widget *w)
{
	g_mouse_capture = w;
}

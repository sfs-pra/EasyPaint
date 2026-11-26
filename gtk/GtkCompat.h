/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * Small helpers for the GTK 4 API: the dialog runners that GTK 4 removed,
 * the old single "margin" property and destroying a toplevel widget.
 */
#ifndef GTK_COMPAT_H
#define GTK_COMPAT_H

#include <gtk/gtk.h>


inline void
SetMargin(GtkWidget* widget, int margin)
{
	gtk_widget_set_margin_top(widget, margin);
	gtk_widget_set_margin_bottom(widget, margin);
	gtk_widget_set_margin_start(widget, margin);
	gtk_widget_set_margin_end(widget, margin);
}


// gtk_dialog_run() is gone in GTK 4.20; run the dialog's own main loop until
// it answers, as gtk_dialog_run() did.
inline int
RunDialog(GtkWidget* dialog)
{
	struct State {
		int			response;
		GMainLoop*	loop;
	};
	State state = { GTK_RESPONSE_NONE, g_main_loop_new(NULL, FALSE) };
	gulong handler = g_signal_connect(dialog, "response", G_CALLBACK(
		+[](GtkDialog*, int response, gpointer data) {
			State* state = (State*)data;
			state->response = response;
			g_main_loop_quit(state->loop);
		}), &state);
	gtk_widget_show(dialog);
	g_main_loop_run(state.loop);
	gtk_widget_hide(dialog);
	g_signal_handler_disconnect(dialog, handler);
	g_main_loop_unref(state.loop);
	return state.response;
}


// The same for GtkNativeDialog, whose gtk_native_dialog_run() is gone too.
inline int
RunNativeDialog(GtkNativeDialog* dialog)
{
	struct State {
		int			response;
		GMainLoop*	loop;
	};
	State state = { GTK_RESPONSE_NONE, g_main_loop_new(NULL, FALSE) };
	gulong handler = g_signal_connect(dialog, "response", G_CALLBACK(
		+[](GtkNativeDialog*, int response, gpointer data) {
			State* state = (State*)data;
			state->response = response;
			g_main_loop_quit(state->loop);
		}), &state);
	gtk_native_dialog_show(dialog);
	g_main_loop_run(state.loop);
	gtk_native_dialog_hide(dialog);
	g_signal_handler_disconnect(dialog, handler);
	g_main_loop_unref(state.loop);
	return state.response;
}


// gtk_widget_destroy() is gone: toplevels are destroyed through their
// window, everything else by unparenting it.
inline void
DestroyWidget(GtkWidget* widget)
{
	if (widget == NULL)
		return;
	if (GTK_IS_WINDOW(widget))
		gtk_window_destroy(GTK_WINDOW(widget));
	else if (gtk_widget_get_parent(widget) != NULL)
		gtk_widget_unparent(widget);
}

#endif	// GTK_COMPAT_H

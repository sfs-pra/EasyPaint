/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "TextWindow.h"

#include <glib/gi18n.h>

#include "CanvasView.h"
#include "GtkCompat.h"
#include "Settings.h"


TextWindow::TextWindow(CanvasView* canvas, const char* text,
	GtkWindow* parent)
	:
	fCanvas(canvas),
	fFinished(false)
{
	fWindow = gtk_window_new();
	// The window can go away before this object does.
	g_object_add_weak_pointer(G_OBJECT(fWindow), (gpointer*)&fWindow);
	gtk_window_set_title(GTK_WINDOW(fWindow), _("Text"));
	if (parent != NULL)
		gtk_window_set_transient_for(GTK_WINDOW(fWindow), parent);

	GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	SetMargin(box, 8);
	gtk_window_set_child(GTK_WINDOW(fWindow), box);

	GtkWidget* scroller = gtk_scrolled_window_new();
	gtk_widget_set_size_request(scroller, 300, 120);
	fView = gtk_text_view_new();
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(fView), GTK_WRAP_NONE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), fView);
	gtk_widget_set_vexpand(scroller, TRUE);
	gtk_box_append(GTK_BOX(box), scroller);

	fFontButton = gtk_font_button_new_with_font(gSettings->TextFont());
	gtk_box_append(GTK_BOX(box), fFontButton);

	GtkWidget* buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	GtkWidget* ok = gtk_button_new_with_label(_("OK"));
	GtkWidget* cancel = gtk_button_new_with_label(_("Cancel"));
	// Cancel, then OK, at the right, as in the GTK 3 port and the dialogs.
	gtk_widget_set_halign(buttons, GTK_ALIGN_END);
	gtk_box_append(GTK_BOX(buttons), cancel);
	gtk_box_append(GTK_BOX(buttons), ok);
	gtk_box_append(GTK_BOX(box), buttons);

	GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(fView));
	g_signal_connect(buffer, "changed", G_CALLBACK(
		+[](GtkTextBuffer*, gpointer self) {
			((TextWindow*)self)->_SendText();
		}), this);
	g_signal_connect(fFontButton, "font-set", G_CALLBACK(
		+[](GtkFontButton* button, gpointer self) {
			gchar* font = gtk_font_chooser_get_font(
				GTK_FONT_CHOOSER(button));
			gSettings->SetTextFont(font);
			g_free(font);
			((TextWindow*)self)->_SendText();
		}), this);
	g_signal_connect(ok, "clicked", G_CALLBACK(
		+[](GtkButton*, gpointer self) {
			((TextWindow*)self)->Finish(false);
		}), this);
	g_signal_connect(cancel, "clicked", G_CALLBACK(
		+[](GtkButton*, gpointer self) {
			((TextWindow*)self)->Finish(true);
		}), this);
	g_signal_connect(fWindow, "close-request", G_CALLBACK(
		+[](GtkWindow*, gpointer self) -> gboolean {
			((TextWindow*)self)->Finish(false);
			return TRUE;
		}), this);

	SetText(text);
	gtk_widget_grab_focus(fView);
}


TextWindow::~TextWindow()
{
	if (fWindow != NULL) {
		g_object_remove_weak_pointer(G_OBJECT(fWindow),
			(gpointer*)&fWindow);
		gtk_window_destroy(GTK_WINDOW(fWindow));
		fWindow = NULL;
	}
}


void
TextWindow::SetText(const char* text)
{
	gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(fView)),
		text != NULL ? text : "", -1);
}


void
TextWindow::_SendText()
{
	GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(fView));
	GtkTextIter start, end;
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	gchar* text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
	fCanvas->SetText(text);
	g_free(text);
}


void
TextWindow::Finish(bool cancel)
{
	if (fFinished)
		return;
	fFinished = true;
	fCanvas->TextDone(cancel);
}

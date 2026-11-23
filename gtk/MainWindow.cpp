/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "MainWindow.h"

#include <glib/gi18n.h>

#include "App.h"
#include "CanvasView.h"
#include "Settings.h"


MainWindow::MainWindow(GtkApplication* application, Bitmap* image,
	const char* path)
	:
	fPath(path != NULL ? path : ""),
	fTool(gSettings->Tool())
{
	fWindow = gtk_application_window_new(application);
	gtk_window_set_default_size(GTK_WINDOW(fWindow),
		gSettings->WindowWidth(), gSettings->WindowHeight());

	fCanvas = new CanvasView(image);
	fCanvas->OnChanged = [this]() {
		_UpdateTitle();
		_UpdateStatus();
	};
	fCanvas->OnPointer = [this](bool inside, Point where, bool, rgb_color) {
		gchar* text = inside
			? g_strdup_printf("%d,%d", (int)where.x, (int)where.y)
			: g_strdup("");
		gtk_label_set_text(GTK_LABEL(fPositionLabel), text);
		g_free(text);
	};

	fScroller = gtk_scrolled_window_new(NULL, NULL);
	gtk_widget_set_size_request(fScroller, 200, 150);
	gtk_container_add(GTK_CONTAINER(fScroller), fCanvas->Widget());

	GtkWidget* rows = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_pack_start(GTK_BOX(rows), fScroller, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(rows), _BuildStatusBar(), FALSE, FALSE, 0);
	gtk_container_add(GTK_CONTAINER(fWindow), rows);

	// The window is gone: so are we.
	g_signal_connect(fWindow, "destroy", G_CALLBACK(
		+[](GtkWidget*, gpointer self) {
			delete (MainWindow*)self;
		}), this);

	_UpdateTitle();
	_UpdateStatus();
	gtk_widget_show_all(fWindow);
	gtk_widget_grab_focus(fCanvas->Widget());
}


MainWindow::~MainWindow()
{
	App::WindowClosed(this);
	delete fCanvas;
}


void
MainWindow::UpdateState()
{
	tool_id tool = gSettings->Tool();
	if (tool != fTool) {
		fTool = tool;
		fCanvas->ToolChanged();
	} else
		fCanvas->UpdateCursor();
}


GtkWidget*
MainWindow::_BuildStatusBar()
{
	fSizeLabel = gtk_label_new("");
	fPositionLabel = gtk_label_new("");
	fZoomLabel = gtk_label_new("");
	// Wide enough that the labels after them don't jump about.
	gtk_label_set_width_chars(GTK_LABEL(fSizeLabel), 11);
	gtk_label_set_width_chars(GTK_LABEL(fPositionLabel), 9);
	gtk_label_set_xalign(GTK_LABEL(fSizeLabel), 0);
	gtk_label_set_xalign(GTK_LABEL(fPositionLabel), 0);

	GtkWidget* bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	g_object_set(bar, "margin", 4, NULL);
	gtk_box_pack_start(GTK_BOX(bar), fSizeLabel, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(bar), fPositionLabel, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(bar), fZoomLabel, FALSE, FALSE, 0);
	return bar;
}


void
MainWindow::_UpdateTitle()
{
	gchar* name = fPath.empty() ? g_strdup(_("Untitled"))
		: g_path_get_basename(fPath.c_str());
	gtk_window_set_title(GTK_WINDOW(fWindow), name);
	g_free(name);
}


void
MainWindow::_UpdateStatus()
{
	gchar* size = g_strdup_printf("%d x %d", fCanvas->ImageWidth(),
		fCanvas->ImageHeight());
	gtk_label_set_text(GTK_LABEL(fSizeLabel), size);
	g_free(size);

	gchar* zoom = g_strdup_printf("%g%%", fCanvas->Zoom() * 100);
	gtk_label_set_text(GTK_LABEL(fZoomLabel), zoom);
	g_free(zoom);
}

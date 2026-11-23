/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * One image in one window: menus, tool box, palette, status bar, saving
 * and printing. It deletes itself when its window is destroyed.
 */
#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <gtk/gtk.h>

#include <string>

#include "Constants.h"

class Bitmap;
class CanvasView;


class MainWindow {
public:
								// Takes ownership of image. path is NULL
								// for a new image.
								MainWindow(GtkApplication* application,
									Bitmap* image, const char* path);
								~MainWindow();

			GtkWidget*			Window() const { return fWindow; }
			CanvasView*			Canvas() const { return fCanvas; }

			// The shared drawing state (tool, colours, pen size) changed.
			void				UpdateState();

private:
								MainWindow(const MainWindow&);
			MainWindow&			operator=(const MainWindow&);

			GtkWidget*			_BuildStatusBar();
			void				_UpdateTitle();
			void				_UpdateStatus();

			GtkWidget*			fWindow;
			GtkWidget*			fScroller;
			CanvasView*			fCanvas;

			GtkWidget*			fSizeLabel;
			GtkWidget*			fPositionLabel;
			GtkWidget*			fZoomLabel;

			// Empty for an image that has never been saved.
			std::string			fPath;
			tool_id				fTool;
};

#endif	// MAIN_WINDOW_H

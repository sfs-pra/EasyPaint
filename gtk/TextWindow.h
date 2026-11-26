/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#ifndef TEXT_WINDOW_H
#define TEXT_WINDOW_H

#include <gtk/gtk.h>

class CanvasView;


class TextWindow {
public:
								TextWindow(CanvasView* canvas,
									const char* text, GtkWindow* parent);
								~TextWindow();

	GtkWidget*					Window() const { return fWindow; }
	bool						Finished() const { return fFinished; }
	void						SetText(const char* text);
	void						Finish(bool cancel);

private:
								TextWindow(const TextWindow&);
	TextWindow&					operator=(const TextWindow&);

	void						_SendText();

	GtkWidget*					fWindow;
	CanvasView*					fCanvas;
	GtkWidget*					fView;
	GtkWidget*					fFontButton;
	bool						fFinished;
};

#endif	// TEXT_WINDOW_H

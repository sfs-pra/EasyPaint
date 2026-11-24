/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * The tool box: the tool buttons, the two colour swatches and the pen size.
 * It owns a GtkGrid but is not a widget itself.
 */
#ifndef TOOL_BOX_H
#define TOOL_BOX_H

#include <gtk/gtk.h>

#include "Constants.h"


GdkRGBA		ToGdkColor(rgb_color color);
rgb_color	FromGdkColor(const GdkRGBA& color);


class PaletteBar {
public:
								PaletteBar();

			GtkWidget*			Widget() const { return fWidget; }
			// What a left or right click on a palette sample would do.
			void				Choose(int index, bool secondary);

private:
								PaletteBar(const PaletteBar&);
			PaletteBar&			operator=(const PaletteBar&);

			GtkWidget*			fWidget;
};


class ToolBox {
public:
								ToolBox();
								~ToolBox();

			GtkWidget*			Widget() const { return fWidget; }
			GtkWidget*			Button(tool_id tool) const
									{ return fButtons[tool]; }
			// 0: primary colour, 1: secondary colour
			GtkWidget*			Swatch(int which) const
									{ return fSwatches[which]; }
			int32				PenSize() const;

			// Shows the shared drawing state. Signal handlers do nothing
			// while fUpdating is set, otherwise they would feed it back.
			void				Update();

private:
								ToolBox(const ToolBox&);
			ToolBox&			operator=(const ToolBox&);

			GtkWidget*			fWidget;
			GtkWidget*			fButtons[TOOL_COUNT];
			GtkWidget*			fSwatches[2];
			GtkWidget*			fPenSpin;
			bool				fUpdating;
};


#endif	// TOOL_BOX_H

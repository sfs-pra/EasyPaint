/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * The mouse pointers over the canvas: system pointers, the original's
 * tool pointers (PNG resources), and the round brush outline for the pen
 * and the eraser. They are made on first use and kept; the caller must
 * not unref them. Any of them may be NULL (no display, or a cursor theme
 * without that pointer), which means the default pointer.
 */
#ifndef CURSORS_H
#define CURSORS_H

#include "Compat.h"

typedef struct _GdkCursor GdkCursor;


namespace Cursors {

enum system_cursor {
	CURSOR_CROSS_HAIR,
	CURSOR_MOVE,
	CURSOR_RESIZE
};

GdkCursor*	System(system_cursor id);
GdkCursor*	FromResource(const char* name);
GdkCursor*	Brush(float diameter, rgb_color fill);

}	// namespace Cursors

#endif	// CURSORS_H

/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#ifndef CONSTANTS_H
#define CONSTANTS_H

#include "Compat.h"


#define APP_NAME		"EasyPaint"
#define APP_ID			"org.easypaint.EasyPaintGtk"
#define APP_VERSION		"0.2.0"


// The tools, in the order of the original's Instruments menu.
enum tool_id {
	TOOL_SELECTION = 0,
	TOOL_ERASER,
	TOOL_COLOR_PICKER,
	TOOL_MAGNIFIER,
	TOOL_PEN,
	TOOL_LINE,
	TOOL_SPRAY,
	TOOL_FILL,
	TOOL_RECTANGLE,
	TOOL_ELLIPSE,
	TOOL_CURVE,
	TOOL_TEXT,

	TOOL_COUNT
};

enum effect_id {
	EFFECT_GRAY = 0,
	EFFECT_NEGATIVE,
	EFFECT_BINARIZATION,
	EFFECT_GAUSSIAN_BLUR,
	EFFECT_GAMMA,
	EFFECT_SHARPEN,
	EFFECT_CUSTOM,

	EFFECT_COUNT
};

enum size_dialog_mode {
	SIZE_NEW_IMAGE = 0,
	SIZE_IMAGE,
	SIZE_CANVAS
};


// The colour used by the eraser and to fill the hole a moved selection
// leaves behind, as in the original.
static const rgb_color kBackgroundWhite = { 255, 255, 255, 255 };

#endif	// CONSTANTS_H

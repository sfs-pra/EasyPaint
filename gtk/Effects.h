/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * The convolution effects with settings, without any widgets.
 */
#ifndef EFFECTS_H
#define EFFECTS_H

#include "Bitmap.h"
#include "Constants.h"


namespace Effects {

// Returns a new image, or NULL if there isn't enough memory.
Bitmap*		Apply(effect_id effect, const Bitmap* source, int intensity,
				const double custom[9]);

}	// namespace Effects

#endif	// EFFECTS_H

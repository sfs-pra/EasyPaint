/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "Effects.h"

#include <algorithm>

#include "ImageIO.h"
#include "ImageOps.h"


Bitmap*
Effects::Apply(effect_id effect, const Bitmap* source, int intensity,
	const double custom[9])
{
	double kernel[9];
	int passes = 1;
	switch (effect) {
		case EFFECT_GAUSSIAN_BLUR:
			// The blur kernel is normalised; the intensity is the number
			// of passes, as in the Haiku port.
			ImageOps::BlurKernel(kernel);
			passes = std::max(1, intensity);
			break;
		case EFFECT_SHARPEN:
			ImageOps::SharpenKernel(std::max(1, intensity), kernel);
			break;
		case EFFECT_CUSTOM:
		default:
			for (int i = 0; i < 9; i++)
				kernel[i] = custom != NULL ? custom[i] : (i == 4 ? 1 : 0);
			break;
	}

	Bitmap* image = ImageIO::Copy(source);
	if (image == NULL)
		return NULL;

	for (int pass = 0; pass < passes; pass++) {
		Bitmap* result = ImageIO::Copy(image);
		if (result == NULL) {
			delete image;
			return NULL;
		}

		// Convolve does arithmetic on colours, which is wrong on
		// premultiplied pixels.
		ImageIO::Unpremultiply(image);
		ImageIO::Unpremultiply(result);
		ImageOps::Convolve(image->Pixels(), result->Pixels(), kernel);
		ImageIO::Premultiply(result);

		delete image;
		image = result;
	}
	return image;
}

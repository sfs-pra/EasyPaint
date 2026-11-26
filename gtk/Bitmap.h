/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * An image in memory: a cairo ARGB32 image surface. Its pixels are
 * 0xAARRGGBB in native byte order, which is what ImageOps works on, but
 * premultiplied by alpha as cairo wants them. Opaque pixels are the same
 * either way.
 */
#ifndef BITMAP_H
#define BITMAP_H

#include <cairo.h>

#include "Compat.h"
#include "ImageOps.h"


class Bitmap {
public:
	// The pixels are zero (transparent). Check IsValid().
	Bitmap(int32 width, int32 height)
	{
		fSurface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width,
			height);
	}
	~Bitmap() { cairo_surface_destroy(fSurface); }

	bool IsValid() const
		{ return cairo_surface_status(fSurface) == CAIRO_STATUS_SUCCESS; }
	int32 Width() const { return cairo_image_surface_get_width(fSurface); }
	int32 Height() const { return cairo_image_surface_get_height(fSurface); }
	Rect Bounds() const { return Rect(0, 0, Width() - 1, Height() - 1); }

	// For cairo. Whatever was written through Pixels() is taken into
	// account.
	cairo_surface_t* Surface() const
	{
		// cairo may keep a snapshot of the surface (a print surface does);
		// marking it dirty with a snapshot attached aborts the program.
		// The flush detaches the snapshot first.
		cairo_surface_flush(fSurface);
		cairo_surface_mark_dirty(fSurface);
		return fSurface;
	}

	// For ImageOps. Whatever cairo has drawn is taken into account.
	ImageOps::Pixels Pixels() const
	{
		cairo_surface_flush(fSurface);
		ImageOps::Pixels pixels;
		pixels.bits = (uint32_t*)cairo_image_surface_get_data(fSurface);
		pixels.width = Width();
		pixels.height = Height();
		pixels.stride = cairo_image_surface_get_stride(fSurface) / 4;
		return pixels;
	}

private:
	Bitmap(const Bitmap&);
	Bitmap& operator=(const Bitmap&);

	cairo_surface_t*	fSurface;
};

#endif	// BITMAP_H

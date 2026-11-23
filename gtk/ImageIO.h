/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#ifndef IMAGE_IO_H
#define IMAGE_IO_H

#include <string>

#include "Bitmap.h"


namespace ImageIO {

// NULL if there isn't enough memory.
Bitmap*		NewImage(int32 width, int32 height,
				rgb_color fill = make_color(255, 255, 255));
Bitmap*		Copy(const Bitmap* source);
// Pixels outside the source come out transparent.
Bitmap*		CopyRect(const Bitmap* source, Rect rect);

// NULL if the file isn't an image gdk-pixbuf can read.
Bitmap*		Load(const char* path);
// Picks the format from the name's extension; PNG if it isn't one
// gdk-pixbuf can write.
bool		Save(const Bitmap* bitmap, const char* path, std::string* error);

void		CopyToClipboard(const Bitmap* bitmap);
Bitmap*		PasteFromClipboard();
bool		ClipboardImageSize(int32& width, int32& height);

// Turn premultiplied pixels into plain ones and back, around the ImageOps
// functions that do arithmetic on colours.
void		Unpremultiply(const Bitmap* bitmap);
void		Premultiply(const Bitmap* bitmap);

}	// namespace ImageIO

#endif	// IMAGE_IO_H

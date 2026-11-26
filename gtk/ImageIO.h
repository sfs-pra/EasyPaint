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

// NULL if the file isn't an image gdk-pixbuf or libwebp can read.
Bitmap*		Load(const char* path);
// The formats Save() writes, in the order the save dialog lists them.
struct FileType {
	const char*	name;			// "PNG", as the save dialog shows it
	const char*	extensions[4];	// NULL after the last; Save as adds the first
};
extern const FileType	kFileTypes[];
extern const int		kFileTypeCount;

// The index in kFileTypes of the type the file name's extension stands for
// (in any case), or -1.
int			FileTypeFor(const char* path);
// The name with the extension of the type: one of another type is
// replaced, any other is kept and the type's added ("a.b" -> "a.b.png").
std::string	WithExtension(const char* name, int type);
// True if saving to this name loses quality each time (JPEG): such a file
// isn't saved automatically.
bool		IsLossy(const char* path);

// Writes the format the name's extension stands for; any other name gets
// PNG, as in the Haiku version. So does an image too big for an icon. JPEG,
// BMP and PPM have no transparency: the image is put on white.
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

/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "ImageIO.h"

#include <gtk/gtk.h>

#include <string.h>


namespace ImageIO {


static uint32
PremultipliedPixel(rgb_color color)
{
	uint32 alpha = color.alpha;
	return ImageOps::MakePixel(color.red * alpha / 255,
		color.green * alpha / 255, color.blue * alpha / 255, alpha);
}


Bitmap*
NewImage(int32 width, int32 height, rgb_color fill)
{
	if (width < 1 || height < 1)
		return NULL;
	Bitmap* bitmap = new Bitmap(width, height);
	if (!bitmap->IsValid()) {
		delete bitmap;
		return NULL;
	}
	ImageOps::FillRect(bitmap->Pixels(), 0, 0, width, height,
		PremultipliedPixel(fill));
	return bitmap;
}


Bitmap*
Copy(const Bitmap* source)
{
	return CopyRect(source, source->Bounds());
}


Bitmap*
CopyRect(const Bitmap* source, Rect rect)
{
	int32 width = rect.IntegerWidth() + 1;
	int32 height = rect.IntegerHeight() + 1;
	Bitmap* bitmap = NewImage(width, height, make_color(0, 0, 0, 0));
	if (bitmap == NULL)
		return NULL;
	ImageOps::Blit(source->Pixels(), (int32)rect.left, (int32)rect.top,
		width, height, bitmap->Pixels(), 0, 0);
	return bitmap;
}


// cairo premultiplies and puts the bytes in its own order.
static Bitmap*
FromPixbuf(GdkPixbuf* pixbuf)
{
	Bitmap* bitmap = NewImage(gdk_pixbuf_get_width(pixbuf),
		gdk_pixbuf_get_height(pixbuf), make_color(0, 0, 0, 0));
	if (bitmap == NULL)
		return NULL;
	cairo_t* context = cairo_create(bitmap->Surface());
	gdk_cairo_set_source_pixbuf(context, pixbuf, 0, 0);
	cairo_set_operator(context, CAIRO_OPERATOR_SOURCE);
	cairo_paint(context);
	cairo_destroy(context);
	return bitmap;
}


static GdkPixbuf*
ToPixbuf(const Bitmap* bitmap)
{
	return gdk_pixbuf_get_from_surface(bitmap->Surface(), 0, 0,
		bitmap->Width(), bitmap->Height());
}


Bitmap*
Load(const char* path)
{
	GdkPixbuf* pixbuf = gdk_pixbuf_new_from_file(path, NULL);
	if (pixbuf == NULL)
		return NULL;
	Bitmap* bitmap = FromPixbuf(pixbuf);
	g_object_unref(pixbuf);
	return bitmap;
}


// The gdk-pixbuf format name ("png", "jpeg", ...) for the file's
// extension, if this gdk-pixbuf can write it.
static std::string
WritableTypeFor(const char* path)
{
	const char* dot = strrchr(path, '.');
	if (dot == NULL)
		return "png";
	std::string type = "png";
	GSList* formats = gdk_pixbuf_get_formats();
	for (GSList* item = formats; item != NULL; item = item->next) {
		GdkPixbufFormat* format = (GdkPixbufFormat*)item->data;
		if (!gdk_pixbuf_format_is_writable(format))
			continue;
		gchar** extensions = gdk_pixbuf_format_get_extensions(format);
		for (int i = 0; extensions[i] != NULL; i++) {
			if (g_ascii_strcasecmp(extensions[i], dot + 1) == 0) {
				gchar* name = gdk_pixbuf_format_get_name(format);
				type = name;
				g_free(name);
			}
		}
		g_strfreev(extensions);
	}
	g_slist_free(formats);
	return type;
}


bool
Save(const Bitmap* bitmap, const char* path, std::string* error)
{
	std::string type = WritableTypeFor(path);

	// Formats without transparency get the image on white, the colour
	// the canvas starts with.
	Bitmap* flat = NULL;
	if (type != "png" && type != "tiff" && type != "ico") {
		flat = NewImage(bitmap->Width(), bitmap->Height());
		if (flat != NULL) {
			cairo_t* context = cairo_create(flat->Surface());
			cairo_set_source_surface(context, bitmap->Surface(), 0, 0);
			cairo_paint(context);
			cairo_destroy(context);
		}
	}

	GdkPixbuf* pixbuf = ToPixbuf(flat != NULL ? flat : bitmap);
	delete flat;
	if (pixbuf == NULL) {
		if (error != NULL)
			*error = "out of memory";
		return false;
	}
	GError* gerror = NULL;
	bool saved = gdk_pixbuf_save(pixbuf, path, type.c_str(), &gerror, NULL);
	g_object_unref(pixbuf);
	if (!saved) {
		if (error != NULL)
			*error = gerror != NULL ? gerror->message : "unknown error";
		g_clear_error(&gerror);
	}
	return saved;
}


void
CopyToClipboard(const Bitmap* bitmap)
{
	if (bitmap == NULL || gdk_display_get_default() == NULL)
		return;
	GdkPixbuf* pixbuf = ToPixbuf(bitmap);
	if (pixbuf == NULL)
		return;
	gtk_clipboard_set_image(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD),
		pixbuf);
	g_object_unref(pixbuf);
}


Bitmap*
PasteFromClipboard()
{
	if (gdk_display_get_default() == NULL)
		return NULL;
	GdkPixbuf* pixbuf = gtk_clipboard_wait_for_image(
		gtk_clipboard_get(GDK_SELECTION_CLIPBOARD));
	if (pixbuf == NULL)
		return NULL;
	Bitmap* bitmap = FromPixbuf(pixbuf);
	g_object_unref(pixbuf);
	return bitmap;
}


bool
ClipboardImageSize(int32& width, int32& height)
{
	// shortcut: fetches the whole image just to measure it, fine for the
	// one "New" dialog that asks.
	Bitmap* bitmap = PasteFromClipboard();
	if (bitmap == NULL)
		return false;
	width = bitmap->Width();
	height = bitmap->Height();
	delete bitmap;
	return true;
}


void
Unpremultiply(const Bitmap* bitmap)
{
	ImageOps::Pixels pixels = bitmap->Pixels();
	for (int32 y = 0; y < pixels.height; y++) {
		for (int32 x = 0; x < pixels.width; x++) {
			uint32& p = pixels.At(x, y);
			uint32 alpha = ImageOps::Alpha(p);
			if (alpha == 255 || alpha == 0)
				continue;
			p = ImageOps::MakePixel(
				std::min(255u, ImageOps::Red(p) * 255 / alpha),
				std::min(255u, ImageOps::Green(p) * 255 / alpha),
				std::min(255u, ImageOps::Blue(p) * 255 / alpha), alpha);
		}
	}
}


void
Premultiply(const Bitmap* bitmap)
{
	ImageOps::Pixels pixels = bitmap->Pixels();
	for (int32 y = 0; y < pixels.height; y++) {
		for (int32 x = 0; x < pixels.width; x++) {
			uint32& p = pixels.At(x, y);
			uint32 alpha = ImageOps::Alpha(p);
			if (alpha == 255)
				continue;
			p = ImageOps::MakePixel(ImageOps::Red(p) * alpha / 255,
				ImageOps::Green(p) * alpha / 255,
				ImageOps::Blue(p) * alpha / 255, alpha);
		}
	}
}

}	// namespace ImageIO

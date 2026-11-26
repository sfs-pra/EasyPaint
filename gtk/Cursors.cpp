/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "Cursors.h"

#include <gdk/gdk.h>

#include <math.h>

#include <map>
#include <string>


namespace Cursors {

static std::map<int, GdkCursor*> sSystem;
static std::map<std::string, GdkCursor*> sResources;
static GdkCursor* sBrush = NULL;
static float sBrushDiameter = -1;
static rgb_color sBrushFill;


static inline void
SetPixel(GdkPixbuf* pixbuf, int32 x, int32 y, rgb_color color)
{
	if (x < 0 || y < 0 || x >= gdk_pixbuf_get_width(pixbuf)
		|| y >= gdk_pixbuf_get_height(pixbuf)) {
		return;
	}
	guchar* pixel = gdk_pixbuf_get_pixels(pixbuf)
		+ y * gdk_pixbuf_get_rowstride(pixbuf) + x * 4;
	pixel[0] = color.red;
	pixel[1] = color.green;
	pixel[2] = color.blue;
	pixel[3] = color.alpha;
}


// The original's dotted cross hair, around the middle of the pixbuf.
static void
DrawCrossHair(GdkPixbuf* pixbuf, int32 center)
{
	rgb_color black = make_color(0, 0, 0);
	rgb_color white = make_color(255, 255, 255);
	static const int32 kDots[] = { 10, 8, -8, -10 };
	SetPixel(pixbuf, center, center, black);
	for (int32 offset : kDots) {
		SetPixel(pixbuf, center + offset, center, black);
		SetPixel(pixbuf, center, center + offset, black);
		int32 between = offset > 0 ? offset - 1 : offset + 1;
		SetPixel(pixbuf, center + between, center, white);
		SetPixel(pixbuf, center, center + between, white);
	}
	SetPixel(pixbuf, center - 1, center, white);
	SetPixel(pixbuf, center + 1, center, white);
	SetPixel(pixbuf, center, center - 1, white);
	SetPixel(pixbuf, center, center + 1, white);
}


static GdkPixbuf*
TransparentPixbuf(int32 size)
{
	GdkPixbuf* pixbuf = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, size,
		size);
	if (pixbuf != NULL)
		gdk_pixbuf_fill(pixbuf, 0);
	return pixbuf;
}


// GDK 4 makes cursors from textures, not pixbufs.
static GdkCursor*
CursorFromPixbuf(GdkPixbuf* pixbuf, int32 hotX, int32 hotY)
{
	GdkTexture* texture = gdk_texture_new_for_pixbuf(pixbuf);
	if (texture == NULL)
		return NULL;
	GdkCursor* cursor = gdk_cursor_new_from_texture(texture, hotX, hotY,
		NULL);
	g_object_unref(texture);
	return cursor;
}


// A plain cross hair, for cursor themes that have none.
static GdkCursor*
DrawnCrossHair(GdkDisplay* display)
{
	const int32 size = 21;
	const int32 center = size / 2;
	GdkPixbuf* pixbuf = TransparentPixbuf(size);
	if (pixbuf == NULL)
		return NULL;
	rgb_color black = make_color(0, 0, 0);
	rgb_color white = make_color(255, 255, 255);
	for (int32 i = 0; i < size; i++) {
		if (abs(i - center) < 2)
			continue;
		SetPixel(pixbuf, i, center, black);
		SetPixel(pixbuf, center, i, black);
		SetPixel(pixbuf, i, center - 1, white);
		SetPixel(pixbuf, i, center + 1, white);
		SetPixel(pixbuf, center - 1, i, white);
		SetPixel(pixbuf, center + 1, i, white);
	}
	GdkCursor* cursor = CursorFromPixbuf(pixbuf, center, center);
	g_object_unref(pixbuf);
	return cursor;
}


GdkCursor*
System(system_cursor id)
{
	GdkDisplay* display = gdk_display_get_default();
	if (display == NULL)
		return NULL;
	std::map<int, GdkCursor*>::iterator found = sSystem.find(id);
	if (found != sSystem.end())
		return found->second;

	// Not every cursor theme has every name, so try a few.
	static const char* const kCrossHair[] = { "crosshair", "cross", NULL };
	static const char* const kMove[] = { "move", "all-scroll", "fleur",
		NULL };
	static const char* const kResize[] = { "nwse-resize", "se-resize",
		"bottom_right_corner", NULL };
	const char* const* names = id == CURSOR_CROSS_HAIR ? kCrossHair
		: id == CURSOR_MOVE ? kMove : kResize;
	GdkCursor* cursor = NULL;
	for (int i = 0; cursor == NULL && names[i] != NULL; i++)
		cursor = gdk_cursor_new_from_name(names[i], NULL);
	if (cursor == NULL && id == CURSOR_CROSS_HAIR)
		cursor = DrawnCrossHair(display);
	sSystem[id] = cursor;
	return cursor;
}


GdkCursor*
FromResource(const char* name)
{
	GdkDisplay* display = gdk_display_get_default();
	if (display == NULL)
		return NULL;
	std::map<std::string, GdkCursor*>::iterator found
		= sResources.find(name);
	if (found != sResources.end())
		return found->second;

	std::string path = std::string("/org/easypaint/icons/") + name + ".png";
	GdkPixbuf* pixbuf = gdk_pixbuf_new_from_resource(path.c_str(), NULL);
	GdkCursor* cursor;
	if (pixbuf == NULL)
		cursor = System(CURSOR_CROSS_HAIR);
	else {
		// The original used Qt's default hot spot, the middle.
		cursor = CursorFromPixbuf(pixbuf,
			gdk_pixbuf_get_width(pixbuf) / 2,
			gdk_pixbuf_get_height(pixbuf) / 2);
		g_object_unref(pixbuf);
	}
	sResources[name] = cursor;
	return cursor;
}


// A filled circle the size of the brush, with the original's dotted
// cross hair through the middle.
GdkCursor*
Brush(float diameter, rgb_color fill)
{
	GdkDisplay* display = gdk_display_get_default();
	if (display == NULL)
		return NULL;
	diameter = std::min(std::max(diameter, 1.0f), 63.0f);
	if (sBrush != NULL && diameter == sBrushDiameter && fill == sBrushFill)
		return sBrush;

	int32 size = std::max((int32)ceilf(diameter) + 2, (int32)25);
	if (size % 2 == 0)
		size++;
	int32 center = size / 2;
	GdkPixbuf* pixbuf = TransparentPixbuf(size);
	if (pixbuf == NULL)
		return NULL;

	rgb_color outline = make_color(0, 0, 0);
	fill.alpha = 255;
	float radius = diameter / 2;
	for (int32 y = 0; y < size; y++) {
		for (int32 x = 0; x < size; x++) {
			float distance = hypotf(x - center, y - center);
			if (distance <= radius - 0.5f)
				SetPixel(pixbuf, x, y, fill);
			else if (distance <= radius + 0.5f)
				SetPixel(pixbuf, x, y, outline);
		}
	}
	DrawCrossHair(pixbuf, center);

	// A window that still shows the old brush keeps its own reference.
	if (sBrush != NULL)
		g_object_unref(sBrush);
	sBrush = CursorFromPixbuf(pixbuf, center, center);
	g_object_unref(pixbuf);
	sBrushDiameter = diameter;
	sBrushFill = fill;
	return sBrush;
}

}	// namespace Cursors

/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "Painter.h"

#include <pango/pangocairo.h>

#include "Bitmap.h"


Painter::Painter(Bitmap* target)
	:
	fContext(cairo_create(target->Surface())),
	fOwnsContext(true)
{
	_Init();
}


Painter::Painter(cairo_t* context)
	:
	fContext(context),
	fOwnsContext(false)
{
	cairo_save(fContext);
	_Init();
}


Painter::~Painter()
{
	if (fOwnsContext)
		cairo_destroy(fContext);
	else
		cairo_restore(fContext);
}


void
Painter::_Init()
{
	fHigh = make_color(0, 0, 0);
	fLow = make_color(255, 255, 255);
	fPenSize = 1;
	// Without this cairo blends the edges, and the fill tool then leaves
	// a halo around every shape.
	cairo_set_antialias(fContext, CAIRO_ANTIALIAS_NONE);
	cairo_set_line_cap(fContext, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join(fContext, CAIRO_LINE_JOIN_ROUND);
}


void
Painter::_UseHighColor()
{
	cairo_set_source_rgba(fContext, fHigh.red / 255.0, fHigh.green / 255.0,
		fHigh.blue / 255.0, fHigh.alpha / 255.0);
	cairo_set_line_width(fContext, fPenSize);
	cairo_set_dash(fContext, NULL, 0, 0);
}


void
Painter::SetHighColor(rgb_color color)
{
	fHigh = color;
}


void
Painter::SetHighColor(uint8 red, uint8 green, uint8 blue)
{
	fHigh = make_color(red, green, blue);
}


void
Painter::SetLowColor(uint8 red, uint8 green, uint8 blue)
{
	fLow = make_color(red, green, blue);
}


void
Painter::SetPenSize(float size)
{
	fPenSize = size;
}


void
Painter::FillRect(Rect rect)
{
	if (!rect.IsValid())
		return;
	_UseHighColor();
	cairo_rectangle(fContext, rect.left, rect.top, rect.Width() + 1,
		rect.Height() + 1);
	cairo_fill(fContext);
}


void
Painter::StrokeRect(Rect rect)
{
	if (!rect.IsValid())
		return;
	// A rectangle with no width or height is a line; cairo strokes
	// nothing for such a closed path.
	if (rect.Width() == 0 || rect.Height() == 0) {
		StrokeLine(Point(rect.left, rect.top), Point(rect.right, rect.bottom));
		return;
	}
	_UseHighColor();
	cairo_rectangle(fContext, rect.left + 0.5, rect.top + 0.5, rect.Width(),
		rect.Height());
	cairo_stroke(fContext);
}


void
Painter::StrokeRectDashed(Rect rect)
{
	if (!rect.IsValid())
		return;
	static const double kDashes[] = { 4, 4 };
	cairo_set_line_width(fContext, 1);
	cairo_set_line_cap(fContext, CAIRO_LINE_CAP_BUTT);
	cairo_rectangle(fContext, rect.left + 0.5, rect.top + 0.5, rect.Width(),
		rect.Height());
	cairo_set_dash(fContext, NULL, 0, 0);
	cairo_set_source_rgb(fContext, fLow.red / 255.0, fLow.green / 255.0,
		fLow.blue / 255.0);
	cairo_stroke_preserve(fContext);
	cairo_set_dash(fContext, kDashes, 2, 0);
	cairo_set_source_rgb(fContext, fHigh.red / 255.0, fHigh.green / 255.0,
		fHigh.blue / 255.0);
	cairo_stroke(fContext);
	cairo_set_dash(fContext, NULL, 0, 0);
	cairo_set_line_cap(fContext, CAIRO_LINE_CAP_ROUND);
}


void
Painter::StrokeLine(Point from, Point to)
{
	_UseHighColor();
	cairo_move_to(fContext, from.x + 0.5, from.y + 0.5);
	cairo_line_to(fContext, to.x + 0.5, to.y + 0.5);
	cairo_stroke(fContext);
}


void
Painter::FillEllipse(Point center, float xRadius, float yRadius)
{
	if (xRadius <= 0 || yRadius <= 0)
		return;
	_UseHighColor();
	// cairo_scale() by zero would put the context in an error state for
	// good, hence the check above.
	cairo_save(fContext);
	cairo_translate(fContext, center.x + 0.5, center.y + 0.5);
	cairo_scale(fContext, xRadius, yRadius);
	cairo_arc(fContext, 0, 0, 1, 0, 2 * M_PI);
	cairo_restore(fContext);
	cairo_fill(fContext);
}


void
Painter::FillEllipse(Rect rect)
{
	if (!rect.IsValid())
		return;
	_UseHighColor();
	cairo_save(fContext);
	cairo_translate(fContext, (rect.left + rect.right + 1) / 2,
		(rect.top + rect.bottom + 1) / 2);
	cairo_scale(fContext, (rect.Width() + 1) / 2, (rect.Height() + 1) / 2);
	cairo_arc(fContext, 0, 0, 1, 0, 2 * M_PI);
	cairo_restore(fContext);
	cairo_fill(fContext);
}


void
Painter::StrokeEllipse(Rect rect)
{
	if (!rect.IsValid())
		return;
	if (rect.Width() == 0 || rect.Height() == 0) {
		StrokeLine(Point(rect.left, rect.top), Point(rect.right, rect.bottom));
		return;
	}
	_UseHighColor();
	cairo_save(fContext);
	cairo_translate(fContext, (rect.left + rect.right) / 2 + 0.5,
		(rect.top + rect.bottom) / 2 + 0.5);
	cairo_scale(fContext, rect.Width() / 2, rect.Height() / 2);
	cairo_arc(fContext, 0, 0, 1, 0, 2 * M_PI);
	// Back to the unscaled matrix before stroking, or the pen is scaled
	// too.
	cairo_restore(fContext);
	cairo_stroke(fContext);
}


void
Painter::StrokeBezier(const Point* points)
{
	_UseHighColor();
	cairo_move_to(fContext, points[0].x + 0.5, points[0].y + 0.5);
	cairo_curve_to(fContext, points[1].x + 0.5, points[1].y + 0.5,
		points[2].x + 0.5, points[2].y + 0.5, points[3].x + 0.5,
		points[3].y + 0.5);
	cairo_stroke(fContext);
}


void
Painter::DrawBitmap(const Bitmap* bitmap, Rect source, Rect target)
{
	if (bitmap == NULL || !source.IsValid() || !target.IsValid())
		return;
	cairo_save(fContext);
	cairo_rectangle(fContext, target.left, target.top, target.Width() + 1,
		target.Height() + 1);
	cairo_clip(fContext);
	cairo_translate(fContext, target.left, target.top);
	cairo_scale(fContext, (target.Width() + 1) / (source.Width() + 1),
		(target.Height() + 1) / (source.Height() + 1));
	cairo_set_source_surface(fContext, bitmap->Surface(), -source.left,
		-source.top);
	cairo_pattern_set_filter(cairo_get_source(fContext), CAIRO_FILTER_NEAREST);
	cairo_paint(fContext);
	cairo_restore(fContext);
}


void
Painter::DrawText(const char* text, Rect rect, const char* font)
{
	if (!rect.IsValid())
		return;
	cairo_save(fContext);
	cairo_rectangle(fContext, rect.left, rect.top, rect.Width() + 1,
		rect.Height() + 1);
	cairo_clip(fContext);
	cairo_set_antialias(fContext, CAIRO_ANTIALIAS_DEFAULT);
	_UseHighColor();

	PangoLayout* layout = pango_cairo_create_layout(fContext);
	PangoFontDescription* description = pango_font_description_from_string(
		font);
	pango_layout_set_font_description(layout, description);
	pango_font_description_free(description);
	pango_layout_set_text(layout, text, -1);
	cairo_move_to(fContext, rect.left, rect.top);
	pango_cairo_show_layout(fContext, layout);
	g_object_unref(layout);
	cairo_restore(fContext);
}

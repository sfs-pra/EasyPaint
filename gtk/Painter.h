/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * Draws with cairo the way the tools expect from Haiku's BView: whole
 * pixels, no antialiasing, a Rect covering left..right and top..bottom
 * inclusive, and a line running through the middle of its end pixels.
 */
#ifndef PAINTER_H
#define PAINTER_H

#include <cairo.h>

#include "Compat.h"

class Bitmap;


class Painter {
public:
	// Draws into the bitmap.
	explicit Painter(Bitmap* target);
	// Draws with a context the caller keeps (the canvas widget's).
	explicit Painter(cairo_t* context);
	~Painter();

	void SetHighColor(rgb_color color);
	void SetHighColor(uint8 red, uint8 green, uint8 blue);
	void SetLowColor(uint8 red, uint8 green, uint8 blue);
	void SetPenSize(float size);

	void FillRect(Rect rect);
	void StrokeRect(Rect rect);
	// One pixel wide, high and low colours alternating: the frame of a
	// selection.
	void StrokeRectDashed(Rect rect);
	void StrokeLine(Point from, Point to);
	void FillEllipse(Point center, float xRadius, float yRadius);
	void FillEllipse(Rect rect);
	void StrokeEllipse(Rect rect);
	// points: start, control 1, control 2, end
	void StrokeBezier(const Point* points);
	// Scales the source rectangle to the target one and blends it in.
	void DrawBitmap(const Bitmap* bitmap, Rect source, Rect target);
	// Antialiased text in the high colour, clipped to the rectangle and
	// starting at its top left; "\n" starts a new line. The font is a
	// Pango description such as "Sans 12".
	void DrawText(const char* text, Rect rect, const char* font);

private:
	Painter(const Painter&);
	Painter& operator=(const Painter&);

	void _Init();
	void _UseHighColor();

	cairo_t*	fContext;
	bool		fOwnsContext;
	rgb_color	fHigh;
	rgb_color	fLow;
	float		fPenSize;
};

#endif	// PAINTER_H

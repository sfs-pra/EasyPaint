/*
 * EasyPaint for GTK - host-side tests of Painter: every primitive must
 * colour the exact pixels the Haiku version does, with no blended edges.
 */
#include <stdio.h>

#include <set>

#include "Bitmap.h"
#include "Painter.h"

static int sFailures = 0;

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, \
				#condition); \
			sFailures++; \
		} \
	} while (0)

static const uint32 kWhite = 0xffffffff;
static const uint32 kBlack = 0xff000000;
static const uint32 kRed = 0xffff0000;


static Bitmap*
WhiteBitmap(int32 width, int32 height)
{
	Bitmap* bitmap = new Bitmap(width, height);
	ImageOps::FillRect(bitmap->Pixels(), 0, 0, width, height, kWhite);
	return bitmap;
}


static int
Count(const Bitmap* bitmap, uint32 color)
{
	ImageOps::Pixels pixels = bitmap->Pixels();
	int count = 0;
	for (int32 y = 0; y < pixels.height; y++) {
		for (int32 x = 0; x < pixels.width; x++) {
			if (pixels.At(x, y) == color)
				count++;
		}
	}
	return count;
}


static int
Colors(const Bitmap* bitmap)
{
	ImageOps::Pixels pixels = bitmap->Pixels();
	std::set<uint32> colors;
	for (int32 y = 0; y < pixels.height; y++) {
		for (int32 x = 0; x < pixels.width; x++)
			colors.insert(pixels.At(x, y));
	}
	return (int)colors.size();
}


int
main()
{
	{
		// A one-pixel line covers both end pixels.
		Bitmap* bitmap = WhiteBitmap(40, 30);
		{
			Painter painter(bitmap);
			painter.StrokeLine(Point(2, 5), Point(7, 5));
		}
		CHECK(Count(bitmap, kBlack) == 6);
		CHECK(bitmap->Pixels().At(2, 5) == kBlack);
		CHECK(bitmap->Pixels().At(7, 5) == kBlack);
		CHECK(bitmap->Pixels().At(1, 5) == kWhite);
		CHECK(bitmap->Pixels().At(8, 5) == kWhite);
		CHECK(Colors(bitmap) == 2);
		delete bitmap;
	}
	{
		Bitmap* bitmap = WhiteBitmap(40, 30);
		{
			Painter painter(bitmap);
			painter.SetPenSize(3);
			painter.StrokeLine(Point(4, 5), Point(12, 5));
		}
		CHECK(Count(bitmap, kBlack) == 33);
		CHECK(Colors(bitmap) == 2);
		delete bitmap;
	}
	{
		Bitmap* bitmap = WhiteBitmap(40, 30);
		{
			Painter painter(bitmap);
			painter.SetHighColor(255, 0, 0);
			painter.FillRect(Rect(3, 4, 8, 9));
		}
		CHECK(Count(bitmap, kRed) == 36);
		CHECK(bitmap->Pixels().At(3, 4) == kRed);
		CHECK(bitmap->Pixels().At(8, 9) == kRed);
		CHECK(bitmap->Pixels().At(9, 9) == kWhite);
		// A point is a rectangle one pixel big.
		{
			Painter painter(bitmap);
			painter.FillRect(Rect(Point(20, 20), Point(20, 20)));
		}
		CHECK(Count(bitmap, kBlack) == 1);
		CHECK(bitmap->Pixels().At(20, 20) == kBlack);
		delete bitmap;
	}
	{
		Bitmap* bitmap = WhiteBitmap(40, 30);
		{
			Painter painter(bitmap);
			painter.StrokeRect(Rect(3, 4, 12, 9));
		}
		CHECK(Count(bitmap, kBlack) == 28);
		CHECK(bitmap->Pixels().At(3, 4) == kBlack);
		CHECK(bitmap->Pixels().At(12, 9) == kBlack);
		CHECK(bitmap->Pixels().At(4, 5) == kWhite);
		CHECK(Colors(bitmap) == 2);
		delete bitmap;
	}
	{
		// Flat shapes are lines, and never break the context.
		Bitmap* bitmap = WhiteBitmap(40, 30);
		{
			Painter painter(bitmap);
			painter.StrokeRect(Rect(3, 4, 3, 9));
			painter.StrokeEllipse(Rect(10, 4, 20, 4));
			painter.FillEllipse(Point(30, 20), 0, 3);
			painter.StrokeLine(Point(2, 20), Point(5, 20));
		}
		CHECK(Count(bitmap, kBlack) == 6 + 11 + 4);
		delete bitmap;
	}
	{
		Bitmap* bitmap = WhiteBitmap(40, 30);
		{
			Painter painter(bitmap);
			painter.StrokeEllipse(Rect(3, 4, 22, 15));
		}
		CHECK(Count(bitmap, kBlack) == 48);
		CHECK(Colors(bitmap) == 2);
		// The fill tool must stay inside the outline.
		int64 filled = ImageOps::FloodFill(bitmap->Pixels(), 12, 9, kRed);
		CHECK(filled > 0 && filled < 20 * 12);
		CHECK(bitmap->Pixels().At(0, 0) == kWhite);
		delete bitmap;
	}
	{
		Bitmap* bitmap = WhiteBitmap(40, 30);
		{
			Painter painter(bitmap);
			painter.FillEllipse(Rect(3, 4, 22, 15));
		}
		CHECK(Count(bitmap, kBlack) == 192);
		CHECK(Colors(bitmap) == 2);
		delete bitmap;
	}
	{
		// The dot the pen leaves on a click.
		Bitmap* bitmap = WhiteBitmap(40, 30);
		{
			Painter painter(bitmap);
			painter.FillEllipse(Point(10, 10), 2.5f, 2.5f);
		}
		CHECK(Count(bitmap, kBlack) == 21);
		CHECK(bitmap->Pixels().At(10, 10) == kBlack);
		delete bitmap;
	}
	{
		Bitmap* bitmap = WhiteBitmap(40, 30);
		Point points[4] = { Point(2, 20), Point(10, 2), Point(20, 28),
			Point(36, 8) };
		{
			Painter painter(bitmap);
			painter.SetPenSize(2);
			painter.StrokeBezier(points);
		}
		CHECK(Count(bitmap, kBlack) > 40);
		CHECK(Colors(bitmap) == 2);
		delete bitmap;
	}
	{
		// Printing: a print surface keeps a snapshot of the image it was
		// given. Using the bitmap again afterwards (the canvas redraws it)
		// must not trip cairo's "has snapshots" assertion and abort.
		Bitmap* bitmap = WhiteBitmap(4, 4);
		cairo_surface_t* recording = cairo_recording_surface_create(
			CAIRO_CONTENT_COLOR_ALPHA, NULL);
		cairo_t* context = cairo_create(recording);
		cairo_set_source_surface(context, bitmap->Surface(), 0, 0);
		cairo_paint(context);
		cairo_set_source_surface(context, bitmap->Surface(), 0, 0);
		cairo_paint(context);
		cairo_destroy(context);
		cairo_surface_destroy(recording);
		CHECK(bitmap->Pixels().At(0, 0) == kWhite);
		delete bitmap;
	}
	{
		// A 2 x 2 bitmap drawn four times as big, with hard edges.
		Bitmap* source = new Bitmap(2, 2);
		source->Pixels().At(0, 0) = kRed;
		source->Pixels().At(1, 0) = kBlack;
		source->Pixels().At(0, 1) = kBlack;
		source->Pixels().At(1, 1) = kRed;
		Bitmap* bitmap = WhiteBitmap(40, 30);
		{
			Painter painter(bitmap);
			painter.DrawBitmap(source, source->Bounds(), Rect(10, 10, 17, 17));
		}
		CHECK(Count(bitmap, kRed) == 32);
		CHECK(Count(bitmap, kBlack) == 32);
		CHECK(bitmap->Pixels().At(10, 10) == kRed);
		CHECK(bitmap->Pixels().At(13, 13) == kRed);
		CHECK(bitmap->Pixels().At(14, 13) == kBlack);
		CHECK(bitmap->Pixels().At(18, 18) == kWhite);
		// Transparent pixels leave what is under them.
		Bitmap* hole = new Bitmap(4, 4);
		{
			Painter painter(bitmap);
			painter.DrawBitmap(hole, hole->Bounds(), Rect(10, 10, 13, 13));
		}
		CHECK(bitmap->Pixels().At(10, 10) == kRed);
		delete hole;
		delete source;
		delete bitmap;
	}
	{
		Bitmap* bitmap = WhiteBitmap(120, 60);
		{
			Painter painter(bitmap);
			painter.DrawText("hello\nworld wide web", Rect(10, 10, 69, 49),
				"Sans 12");
		}
		ImageOps::Pixels pixels = bitmap->Pixels();
		int inside = 0, outside = 0;
		for (int32 y = 0; y < pixels.height; y++) {
			for (int32 x = 0; x < pixels.width; x++) {
				if (pixels.At(x, y) == kWhite)
					continue;
				if (x >= 10 && x <= 69 && y >= 10 && y <= 49)
					inside++;
				else
					outside++;
			}
		}
		CHECK(inside > 100);
		CHECK(outside == 0);
		delete bitmap;
	}

	if (sFailures == 0)
		printf("all Painter tests passed\n");
	return sFailures == 0 ? 0 : 1;
}

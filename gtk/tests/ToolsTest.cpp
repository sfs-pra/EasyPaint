/*
 * EasyPaint for GTK - host-side tests of the tools and the canvas, with no
 * display: the canvas gets the mouse events a widget would send it.
 */
#include <glib.h>
#include <stdio.h>
#include <string.h>

#include "App.h"
#include "Bitmap.h"
#include "CanvasView.h"
#include "Effects.h"
#include "ImageIO.h"
#include "Settings.h"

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
static const uint32 kGreen = 0xff00ff00;


// The application isn't linked into the tests; this is all of it the
// tools use.
namespace App {

void
SetTool(tool_id tool)
{
	gSettings->SetTool(tool);
}

void
SetColor(int32 which, rgb_color color)
{
	gSettings->SetColor(which, color);
}

void
SetPenSize(int32 size)
{
	gSettings->SetPenSize(size);
}

}	// namespace App


static int
Count(CanvasView& canvas, uint32 color)
{
	ImageOps::Pixels pixels = canvas.Pixels();
	int count = 0;
	for (int32 y = 0; y < pixels.height; y++) {
		for (int32 x = 0; x < pixels.width; x++) {
			if (pixels.At(x, y) == color)
				count++;
		}
	}
	return count;
}


// Press at one point, move to the other and let go there.
static void
Drag(CanvasView& canvas, Point from, Point to, uint32 buttons)
{
	canvas.MouseDown(from, buttons);
	canvas.MouseMoved(to, true);
	canvas.MouseUp(to);
}


static void
Reset()
{
	delete gSettings;
	gSettings = new Settings();
}


int
main()
{
	{
		// Pen: a click leaves a dot, a drag a line, and each is one undo
		// step.
		Reset();
		CanvasView canvas(ImageIO::NewImage(40, 30));
		gSettings->SetTool(TOOL_PEN);
		Drag(canvas, Point(5, 5), Point(5, 5), B_PRIMARY_MOUSE_BUTTON);
		CHECK(Count(canvas, kBlack) == 1);
		CHECK(canvas.Pixels().At(5, 5) == kBlack);
		Drag(canvas, Point(10, 10), Point(15, 10), B_PRIMARY_MOUSE_BUTTON);
		CHECK(Count(canvas, kBlack) == 7);
		CHECK(canvas.IsModified());
		canvas.Undo();
		CHECK(Count(canvas, kBlack) == 1);
		canvas.Undo();
		CHECK(Count(canvas, kBlack) == 0);
		CHECK(!canvas.CanUndo() && canvas.CanRedo());
		canvas.Redo();
		canvas.Redo();
		CHECK(Count(canvas, kBlack) == 7);

		// The secondary button draws in the secondary colour.
		gSettings->SetColor(1, make_color(255, 0, 0));
		Drag(canvas, Point(10, 20), Point(15, 20), B_SECONDARY_MOUSE_BUTTON);
		CHECK(Count(canvas, kRed) == 6);

		// The eraser is a white pen.
		gSettings->SetTool(TOOL_ERASER);
		Drag(canvas, Point(10, 20), Point(15, 20), B_PRIMARY_MOUSE_BUTTON);
		CHECK(Count(canvas, kRed) == 0);
	}
	{
		// The undo history keeps to its memory limit as well as to its
		// number of steps, but always keeps the last step.
		Reset();
		gSettings->SetHistoryMemory(16);	// MB; each copy below is 4 MB
		CanvasView canvas(ImageIO::NewImage(1000, 1000));
		gSettings->SetTool(TOOL_PEN);
		for (int i = 0; i < 10; i++)
			Drag(canvas, Point(i, 5), Point(i, 5), B_PRIMARY_MOUSE_BUTTON);
		int steps = 0;
		while (canvas.CanUndo()) {
			canvas.Undo();
			steps++;
		}
		CHECK(steps == 4);

		CanvasView huge(ImageIO::NewImage(3000, 2000));	// 24 MB
		Drag(huge, Point(5, 5), Point(5, 5), B_PRIMARY_MOUSE_BUTTON);
		Drag(huge, Point(9, 5), Point(9, 5), B_PRIMARY_MOUSE_BUTTON);
		steps = 0;
		while (huge.CanUndo()) {
			huge.Undo();
			steps++;
		}
		CHECK(steps == 1);
	}
	{
		// Line: only the last position of the drag stays.
		Reset();
		CanvasView canvas(ImageIO::NewImage(40, 30));
		gSettings->SetTool(TOOL_LINE);
		canvas.MouseDown(Point(2, 5), B_PRIMARY_MOUSE_BUTTON);
		canvas.MouseMoved(Point(30, 25), true);
		canvas.MouseMoved(Point(7, 5), true);
		canvas.MouseUp(Point(7, 5));
		CHECK(Count(canvas, kBlack) == 6);
		CHECK(canvas.Pixels().At(2, 5) == kBlack);
		CHECK(canvas.Pixels().At(7, 5) == kBlack);
		CHECK(canvas.Pixels().At(20, 18) == kWhite);
	}
	{
		// Rectangle: the primary button outlines, the secondary one also
		// fills with the secondary colour. Then the fill tool.
		Reset();
		CanvasView canvas(ImageIO::NewImage(40, 30));
		gSettings->SetTool(TOOL_RECTANGLE);
		Drag(canvas, Point(3, 4), Point(12, 9), B_PRIMARY_MOUSE_BUTTON);
		CHECK(Count(canvas, kBlack) == 28);
		CHECK(canvas.Pixels().At(5, 6) == kWhite);

		gSettings->SetColor(1, make_color(255, 0, 0));
		Drag(canvas, Point(20, 4), Point(29, 9), B_SECONDARY_MOUSE_BUTTON);
		CHECK(Count(canvas, kBlack) == 56);
		CHECK(Count(canvas, kRed) == 32);

		gSettings->SetTool(TOOL_FILL);
		gSettings->SetColor(0, make_color(0, 255, 0));
		Drag(canvas, Point(5, 6), Point(5, 6), B_PRIMARY_MOUSE_BUTTON);
		CHECK(Count(canvas, kGreen) == 32);
		CHECK(canvas.Pixels().At(0, 0) == kWhite);
		// Filling with the colour that is already there is not an undo
		// step.
		int steps = 0;
		Drag(canvas, Point(5, 6), Point(5, 6), B_PRIMARY_MOUSE_BUTTON);
		while (canvas.CanUndo()) {
			canvas.Undo();
			steps++;
		}
		CHECK(steps == 3);
		CHECK(Count(canvas, kWhite) == 40 * 30);
	}
	{
		// Ellipse and curve leave hard edges: two colours, no more.
		Reset();
		CanvasView canvas(ImageIO::NewImage(60, 40));
		gSettings->SetTool(TOOL_ELLIPSE);
		gSettings->SetPenSize(3);
		Drag(canvas, Point(5, 5), Point(40, 30), B_PRIMARY_MOUSE_BUTTON);
		gSettings->SetTool(TOOL_CURVE);
		Drag(canvas, Point(2, 35), Point(55, 3), B_PRIMARY_MOUSE_BUTTON);
		Drag(canvas, Point(10, 2), Point(10, 2), B_PRIMARY_MOUSE_BUTTON);
		Drag(canvas, Point(50, 38), Point(50, 38), B_PRIMARY_MOUSE_BUTTON);
		int black = Count(canvas, kBlack);
		CHECK(black > 100);
		CHECK(black + Count(canvas, kWhite) == 60 * 40);
		// The whole curve is one undo step.
		canvas.Undo();
		canvas.Undo();
		CHECK(Count(canvas, kBlack) == 0);
	}
	{
		// Spray: twelve dots or fewer per event, near the pointer.
		Reset();
		CanvasView canvas(ImageIO::NewImage(60, 40));
		gSettings->SetTool(TOOL_SPRAY);
		Drag(canvas, Point(30, 20), Point(30, 20), B_PRIMARY_MOUSE_BUTTON);
		int black = Count(canvas, kBlack);
		CHECK(black > 0 && black <= 24);
	}
	{
		// The colour picker sets the colour and hands back to the tool
		// that was in use.
		Reset();
		CanvasView canvas(ImageIO::NewImage(40, 30));
		gSettings->SetTool(TOOL_LINE);
		gSettings->SetColor(0, make_color(255, 0, 0));
		Drag(canvas, Point(2, 5), Point(7, 5), B_PRIMARY_MOUSE_BUTTON);
		gSettings->SetColor(0, make_color(0, 0, 0));
		gSettings->SetTool(TOOL_COLOR_PICKER);
		Drag(canvas, Point(4, 5), Point(4, 5), B_PRIMARY_MOUSE_BUTTON);
		CHECK(gSettings->PrimaryColor() == make_color(255, 0, 0));
		CHECK(gSettings->Tool() == TOOL_LINE);
	}
	{
		// Selection: dragging a selected area moves its pixels and leaves
		// a white hole; choosing another tool puts them down.
		Reset();
		CanvasView canvas(ImageIO::NewImage(40, 30));
		gSettings->SetTool(TOOL_RECTANGLE);
		gSettings->SetColor(1, make_color(255, 0, 0));
		Drag(canvas, Point(2, 2), Point(7, 7), B_SECONDARY_MOUSE_BUTTON);
		CHECK(Count(canvas, kRed) == 16);

		gSettings->SetTool(TOOL_SELECTION);
		canvas.ToolChanged();
		Drag(canvas, Point(1, 1), Point(8, 8), B_PRIMARY_MOUSE_BUTTON);
		CHECK(canvas.HasSelection());
		Drag(canvas, Point(4, 4), Point(24, 14), B_PRIMARY_MOUSE_BUTTON);
		// Lifted: the image has the hole, the pixels float above it.
		CHECK(Count(canvas, kRed) == 0);
		gSettings->SetTool(TOOL_PEN);
		canvas.ToolChanged();
		CHECK(!canvas.HasSelection());
		CHECK(Count(canvas, kRed) == 16);
		CHECK(canvas.Pixels().At(4, 4) == kWhite);
		CHECK(canvas.Pixels().At(24, 14) == kRed);
		CHECK(canvas.Pixels().At(22, 12) == kBlack);

		// Select all and delete: a white image again.
		gSettings->SetTool(TOOL_SELECTION);
		canvas.ToolChanged();
		canvas.SelectAll();
		CHECK(canvas.KeyDown(0xffff));	// GDK_KEY_Delete
		CHECK(Count(canvas, kWhite) == 40 * 30);
	}
	{
		// Text: typed into the dragged-out box, cancelled without a
		// trace.
		Reset();
		CanvasView canvas(ImageIO::NewImage(120, 60));
		bool opened = false;
		bool closed = false;
		canvas.OnOpenTextWindow = [&](const char*) { opened = true; };
		canvas.OnCloseTextWindow = [&]() { closed = true; };
		gSettings->SetTool(TOOL_TEXT);
		Drag(canvas, Point(10, 10), Point(100, 50), B_PRIMARY_MOUSE_BUTTON);
		CHECK(opened);
		canvas.SetText("hello");
		CHECK(Count(canvas, kWhite) < 120 * 60);
		canvas.TextDone(true);
		CHECK(closed);
		CHECK(Count(canvas, kWhite) == 120 * 60);
		CHECK(!canvas.CanUndo());

		Drag(canvas, Point(10, 10), Point(100, 50), B_PRIMARY_MOUSE_BUTTON);
		canvas.SetText("hello");
		canvas.TextDone(false);
		CHECK(Count(canvas, kWhite) < 120 * 60);
		canvas.Undo();
		CHECK(Count(canvas, kWhite) == 120 * 60);
	}
	{
		// Zoom: the tools still get whole image pixels.
		Reset();
		CanvasView canvas(ImageIO::NewImage(40, 30));
		canvas.SetZoom(4);
		CHECK(canvas.Zoom() == 4);
		gSettings->SetTool(TOOL_PEN);
		Drag(canvas, Point(21, 43), Point(21, 43), B_PRIMARY_MOUSE_BUTTON);
		CHECK(Count(canvas, kBlack) == 1);
		CHECK(canvas.Pixels().At(5, 10) == kBlack);
		canvas.SetZoom(100);
		CHECK(canvas.Zoom() == 16);
		canvas.SetZoom(0.001f);
		CHECK(canvas.Zoom() == 0.02f);
		// Zooming in and out goes to the next power of two, also from a
		// fitted zoom.
		canvas.SetZoom(0.3f);
		canvas.ZoomIn();
		CHECK(canvas.Zoom() == 0.5f);
		canvas.SetZoom(0.3f);
		canvas.ZoomOut();
		CHECK(canvas.Zoom() == 0.25f);
		canvas.SetZoom(1);
		canvas.ZoomIn();
		CHECK(canvas.Zoom() == 2);
		canvas.ZoomOut();
		canvas.ZoomOut();
		CHECK(canvas.Zoom() == 0.5f);
		// Fitting: the smaller ratio, never past 100 %, never under 2 %.
		// The canvas grip takes 7 pixels.
		CHECK(CanvasView::FitZoom(1000, 500, 507, 507) == 0.5f);
		CHECK(CanvasView::FitZoom(100, 100, 800, 600) == 1);
		CHECK(CanvasView::FitZoom(100000, 10, 500, 500) == 0.02f);
	}
	{
		// Zoomed out, the picture is shown averaged, not with every
		// fourth pixel: one-pixel black and white stripes come out grey.
		// After the picture changes, the shown picture changes too.
		Reset();
		Bitmap* stripes = ImageIO::NewImage(400, 400);
		for (int32 x = 0; x < 400; x += 2)
			ImageOps::FillRect(stripes->Pixels(), x, 0, 1, 400, kBlack);
		CanvasView canvas(stripes);
		auto shown = [&](float zoom) {
			canvas.SetZoom(zoom);
			cairo_surface_t* screen = cairo_image_surface_create(
				CAIRO_FORMAT_RGB24, 120, 120);
			cairo_t* context = cairo_create(screen);
			canvas.Draw(context);
			cairo_destroy(context);
			cairo_surface_flush(screen);
			uint32 pixel = ((uint32*)cairo_image_surface_get_data(screen))[
				20 * cairo_image_surface_get_stride(screen) / 4 + 20];
			cairo_surface_destroy(screen);
			return pixel & 0xffffff;
		};
		for (float zoom : { 0.25f, 0.2f, 0.12f }) {
			uint32 pixel = shown(zoom);
			fprintf(stderr, "stripes at %g: %06x\n", zoom, pixel);
			CHECK(ImageOps::Green(pixel) > 90 && ImageOps::Green(pixel) < 165);
		}
		ImageOps::FillRect(canvas.Pixels(), 0, 0, 400, 400, kRed);
		canvas.InvalidateImage(Rect());
		CHECK(shown(0.25f) == 0xff0000);
		// Zoomed in, pixels stay square.
		CHECK(shown(4) == 0xff0000);
	}
	{
		// The grip at the bottom right corner resizes the canvas; what
		// was drawn stays where it was.
		Reset();
		CanvasView canvas(ImageIO::NewImage(40, 30));
		gSettings->SetTool(TOOL_PEN);
		Drag(canvas, Point(5, 5), Point(5, 5), B_PRIMARY_MOUSE_BUTTON);
		Drag(canvas, Point(42, 32), Point(60, 50), B_PRIMARY_MOUSE_BUTTON);
		CHECK(canvas.ImageWidth() == 60 && canvas.ImageHeight() == 50);
		CHECK(canvas.Pixels().At(5, 5) == kBlack);
		CHECK(canvas.Pixels().At(59, 49) == kWhite);
		canvas.Undo();
		CHECK(canvas.ImageWidth() == 40 && canvas.ImageHeight() == 30);

		// Image menu
		canvas.Rotate(true);
		CHECK(canvas.ImageWidth() == 30 && canvas.ImageHeight() == 40);
		CHECK(canvas.Pixels().At(24, 5) == kBlack);
		canvas.ResizeImage(60, 80);
		CHECK(canvas.ImageWidth() == 60 && canvas.ImageHeight() == 80);
		// Smoothed: the black pixel fades into grey around it.
		CHECK(Count(canvas, kWhite) + Count(canvas, kBlack) < 60 * 80);
		CHECK((canvas.Pixels().At(48, 10) & 0xff) < 0x80);
		canvas.ResizeCanvas(10, 10);
		CHECK(Count(canvas, kWhite) == 100);
		canvas.Undo();
		canvas.ApplySimpleEffect(EFFECT_NEGATIVE);
		CHECK(canvas.Pixels().At(0, 0) == kBlack);
	}
	{
		// Shrinking averages: black and white make grey, opaque to the
		// edges.
		Reset();
		CanvasView canvas(ImageIO::NewImage(2, 1));
		canvas.Pixels().At(0, 0) = kBlack;
		canvas.ResizeImage(1, 1);
		uint32 pixel = canvas.Pixels().At(0, 0);
		CHECK((pixel >> 24) == 0xff);
		CHECK((pixel & 0xff) > 0x40 && (pixel & 0xff) < 0xc0);
	}
	{
		// Half-transparent pixels survive an effect and come back
		// premultiplied.
		Reset();
		Bitmap* image = ImageIO::NewImage(2, 1, make_color(0, 0, 0, 0));
		image->Pixels().At(0, 0) = 0x80800000;	// half-transparent red
		CanvasView canvas(image);
		canvas.ApplySimpleEffect(EFFECT_NEGATIVE);
		// red 255 -> 0, green and blue 0 -> 255, then times 128 / 255
		CHECK(canvas.Pixels().At(0, 0) == 0x80008080);
		CHECK(canvas.Pixels().At(1, 0) == 0x00000000);
		rgb_color color;
		CHECK(canvas.PickColor(Point(0, 0), color));
		CHECK(color.red == 0 && color.green == 255 && color.alpha == 128);
	}
	{
		// Loading and saving, through a file.
		Reset();
		Bitmap* image = ImageIO::NewImage(8, 4);
		image->Pixels().At(1, 2) = kRed;
		image->Pixels().At(2, 2) = 0x80800000;
		std::string error;
		CHECK(ImageIO::Save(image, "obj/test-image.png", &error));
		Bitmap* loaded = ImageIO::Load("obj/test-image.png");
		CHECK(loaded != NULL);
		if (loaded != NULL) {
			CHECK(loaded->Width() == 8 && loaded->Height() == 4);
			CHECK(loaded->Pixels().At(1, 2) == kRed);
			CHECK(loaded->Pixels().At(2, 2) == 0x80800000);
			CHECK(loaded->Pixels().At(0, 0) == kWhite);
		}
		delete loaded;
		// A format without transparency gets the image on white.
		CHECK(ImageIO::Save(image, "obj/test-image.bmp", &error));
		loaded = ImageIO::Load("obj/test-image.bmp");
		CHECK(loaded != NULL);
		if (loaded != NULL) {
			CHECK(loaded->Pixels().At(1, 2) == kRed);
			CHECK(ImageOps::Alpha(loaded->Pixels().At(2, 2)) == 255);
		}
		delete loaded;
		CHECK(ImageIO::Load("obj/no-such-file.png") == NULL);
		CHECK(!ImageIO::Save(image, "obj/no-such-dir/x.png", &error));
		CHECK(!error.empty());
		delete image;
	}
	{
		// Every format the Haiku version could write, chosen by the
		// extension in any case; anything else is PNG. Each file must
		// start with its format's signature and read back.
		Reset();
		Bitmap* image = ImageIO::NewImage(9, 5);
		image->Pixels().At(1, 2) = kRed;
		image->Pixels().At(3, 1) = kGreen;
		image->Pixels().At(4, 4) = 0;	// transparent
		// JPEG blurs a single pixel away; a block survives it.
		ImageOps::FillRect(image->Pixels(), 5, 0, 4, 5, kRed);
		static const struct {
			const char*	name;
			const char*	signature;
			size_t		offset;
			bool		lossless;	// colours come back exactly
			bool		alpha;		// keeps the transparent pixel
		} kFiles[] = {
			{ "obj/format.png", "\x89PNG", 0, true, true },
			{ "obj/format.JPG", "\xff\xd8\xff", 0, false, false },
			{ "obj/format.jpeg", "\xff\xd8\xff", 0, false, false },
			{ "obj/format.bmp", "BM", 0, true, false },
			{ "obj/format.tiff", "II*", 0, true, true },
			{ "obj/format.ico", "\0\0\1\0", 0, true, true },
			{ "obj/format.gif", "GIF89a", 0, true, true },
			{ "obj/format.tga", "\0\0\2", 0, true, true },
			{ "obj/format.webp", "WEBP", 8, true, true },
			{ "obj/format.ppm", "P6\n9 5\n255\n", 0, true, false },
			{ "obj/format.avif", "\x89PNG", 0, true, true },
			{ "obj/format", "\x89PNG", 0, true, true },
		};
		for (const auto& file : kFiles) {
			std::string error;
			bool saved = ImageIO::Save(image, file.name, &error);
			CHECK(saved);
			if (!saved) {
				fprintf(stderr, "  %s: %s\n", file.name, error.c_str());
				continue;
			}
			gchar* contents = NULL;
			gsize length = 0;
			g_file_get_contents(file.name, &contents, &length, NULL);
			size_t size = strlen(file.signature);
			if (size == 0)
				size = 4;	// ICO and TGA start with zero bytes
			bool hasSignature = contents != NULL
				&& length >= file.offset + size
				&& memcmp(contents + file.offset, file.signature, size) == 0;
			if (!hasSignature)
				fprintf(stderr, "  %s: wrong signature\n", file.name);
			CHECK(hasSignature);
			g_free(contents);

			Bitmap* loaded = ImageIO::Load(file.name);
			CHECK(loaded != NULL);
			if (loaded == NULL) {
				fprintf(stderr, "  %s: does not load\n", file.name);
				continue;
			}
			CHECK(loaded->Width() == 9 && loaded->Height() == 5);
			uint32 red = loaded->Pixels().At(1, 2);
			uint32 hole = loaded->Pixels().At(4, 4);
			if (file.lossless) {
				CHECK(red == kRed);
				CHECK(loaded->Pixels().At(3, 1) == kGreen);
				CHECK(loaded->Pixels().At(0, 0) == kWhite);
			} else {
				uint32 block = loaded->Pixels().At(7, 2);
				CHECK(ImageOps::Red(block) > 200
					&& ImageOps::Green(block) < 60);
			}
			CHECK(file.alpha ? hole == 0 : hole == kWhite
				|| (!file.lossless && ImageOps::Alpha(hole) == 255));
			delete loaded;
		}
		delete image;

		// The type chosen in the save dialog sets the extension.
		const int kPng = 0, kJpeg = 1, kGif = 5;
		CHECK(ImageIO::FileTypeFor("a.PNG") == kPng);
		CHECK(ImageIO::FileTypeFor("dir.gif/a") == -1);
		CHECK(ImageIO::FileTypeFor("a.jpe") == kJpeg);
		CHECK(ImageIO::WithExtension("a", kGif) == "a.gif");
		CHECK(ImageIO::WithExtension("a.png", kGif) == "a.gif");
		CHECK(ImageIO::WithExtension("a.JPEG", kJpeg) == "a.JPEG");
		CHECK(ImageIO::WithExtension("a.jpg", kPng) == "a.png");
		CHECK(ImageIO::WithExtension("my.file", kPng) == "my.file.png");
		CHECK(strcmp(ImageIO::kFileTypes[kGif].name, "GIF") == 0);
		// What autosave leaves alone.
		CHECK(ImageIO::IsLossy("dir/a.jpg") && ImageIO::IsLossy("a.JPEG"));
		CHECK(!ImageIO::IsLossy("a.png") && !ImageIO::IsLossy("a.webp")
			&& !ImageIO::IsLossy("jpg"));

		// JPEG keeps a photo close to the original: quality 90, not
		// gdk-pixbuf's 75.
		{
			Bitmap* photo = ImageIO::NewImage(64, 64);
			for (int32 y = 0; y < 64; y++) {
				for (int32 x = 0; x < 64; x++) {
					// A smooth sky with a dark frame across it, like a
					// photo with a sharp edge.
					bool frame = (x == 20 || x == 21 || y == 30 || y == 31);
					photo->Pixels().At(x, y) = frame
						? ImageOps::MakePixel(20, 20, 30)
						: ImageOps::MakePixel(60 + x * 2, 120 + y, 220 - x);
				}
			}
			std::string jpegError;
			CHECK(ImageIO::Save(photo, "obj/quality.jpg", &jpegError));
			Bitmap* back = ImageIO::Load("obj/quality.jpg");
			CHECK(back != NULL);
			if (back != NULL) {
				double total = 0;
				for (int32 y = 0; y < 64; y++) {
					for (int32 x = 0; x < 64; x++) {
						uint32 a = photo->Pixels().At(x, y);
						uint32 b = back->Pixels().At(x, y);
						total += abs((int)ImageOps::Red(a) - (int)ImageOps::Red(b))
							+ abs((int)ImageOps::Green(a)
								- (int)ImageOps::Green(b))
							+ abs((int)ImageOps::Blue(a) - (int)ImageOps::Blue(b));
					}
				}
				double average = total / (64 * 64 * 3);
				fprintf(stderr, "JPEG average error: %.2f\n", average);
				// 2.4 at quality 75, 1.8 at 90.
				CHECK(average < 2.0);
			}
			delete back;
			delete photo;
		}

		// A photo with an EXIF orientation (a phone held upright) opens
		// turned the way it was taken. The JPEG gets an APP1 segment
		// saying "rotate 90 degrees clockwise" (orientation 6).
		{
			Bitmap* wide = ImageIO::NewImage(16, 8);
			ImageOps::FillRect(wide->Pixels(), 0, 0, 8, 8, kRed);
			std::string jpegError;
			CHECK(ImageIO::Save(wide, "obj/plain.jpg", &jpegError));
			delete wide;
			gchar* jpeg = NULL;
			gsize jpegLength = 0;
			g_file_get_contents("obj/plain.jpg", &jpeg, &jpegLength, NULL);
			static const unsigned char kExif[] = {
				0xff, 0xe1, 0x00, 0x22,				// APP1, 34 bytes
				'E', 'x', 'i', 'f', 0, 0,
				'I', 'I', 0x2a, 0x00, 8, 0, 0, 0,	// TIFF, IFD at 8
				1, 0,								// one entry:
				0x12, 0x01, 3, 0, 1, 0, 0, 0,		// orientation, short
				6, 0, 0, 0,							// = 6
				0, 0, 0, 0							// no next IFD
			};
			std::string rotated(jpeg, 2);
			rotated.append((const char*)kExif, sizeof(kExif));
			rotated.append(jpeg + 2, jpegLength - 2);
			g_free(jpeg);
			g_file_set_contents("obj/rotated.jpg", rotated.data(),
				rotated.size(), NULL);
			Bitmap* upright = ImageIO::Load("obj/rotated.jpg");
			CHECK(upright != NULL);
			if (upright != NULL) {
				CHECK(upright->Width() == 8 && upright->Height() == 16);
				// The red left half is now the top half.
				uint32 top = upright->Pixels().At(4, 3);
				uint32 bottom = upright->Pixels().At(4, 12);
				CHECK(ImageOps::Red(top) > 200 && ImageOps::Green(top) < 60);
				CHECK(ImageOps::Green(bottom) > 200);
			}
			delete upright;
		}

		// Too big for an icon: PNG under the .ico name, as in Haiku.
		Bitmap* big = ImageIO::NewImage(300, 20);
		std::string bigError;
		CHECK(ImageIO::Save(big, "obj/big.ico", &bigError));
		gchar* bigContents = NULL;
		gsize bigLength = 0;
		g_file_get_contents("obj/big.ico", &bigContents, &bigLength, NULL);
		CHECK(bigContents != NULL && bigLength > 4
			&& memcmp(bigContents, "\x89PNG", 4) == 0);
		g_free(bigContents);
		delete big;
		// A drawing with more than 256 colours still makes a GIF.
		Bitmap* gradient = ImageIO::NewImage(64, 64);
		for (int32 y = 0; y < 64; y++) {
			for (int32 x = 0; x < 64; x++) {
				gradient->Pixels().At(x, y) = ImageOps::MakePixel(x * 4,
					y * 4, 128);
			}
		}
		std::string error;
		CHECK(ImageIO::Save(gradient, "obj/gradient.gif", &error));
		Bitmap* loaded = ImageIO::Load("obj/gradient.gif");
		CHECK(loaded != NULL);
		if (loaded != NULL) {
			uint32 p = loaded->Pixels().At(63, 0);
			CHECK(ImageOps::Red(p) > 200 && ImageOps::Green(p) < 60);
		}
		delete loaded;
		delete gradient;
	}

	{
		// Convolution effects, including the neutral custom kernel.
		Bitmap* image = ImageIO::NewImage(8, 8);
		const double identity[9] = {
			0, 0, 0,
			0, 1, 0,
			0, 0, 0
		};
		Bitmap* result = Effects::Apply(EFFECT_CUSTOM, image, 1, identity);
		CHECK(result != NULL);
		if (result != NULL) {
			CHECK(result->Pixels().At(4, 4) == kWhite);
			CHECK(result->Pixels().At(0, 0) == kWhite);
			delete result;
		}
		result = Effects::Apply(EFFECT_GAUSSIAN_BLUR, image, 1, NULL);
		CHECK(result != NULL);
		if (result != NULL) {
			CHECK(result->Pixels().At(4, 4) == kWhite);
			delete result;
		}
		image->Pixels().At(4, 4) = kBlack;
		result = Effects::Apply(EFFECT_GAUSSIAN_BLUR, image, 1, NULL);
		CHECK(result != NULL);
		if (result != NULL) {
			CHECK(result->Pixels().At(4, 3) != kWhite);
			CHECK(result->Pixels().At(4, 4) != kWhite);
			delete result;
		}
		delete image;
	}

	delete gSettings;
	if (sFailures == 0)
		printf("all tool tests passed\n");
	return sFailures == 0 ? 0 : 1;
}

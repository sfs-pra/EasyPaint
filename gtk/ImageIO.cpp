/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "ImageIO.h"

#include <gif_lib.h>
#include <gtk/gtk.h>
#include <webp/decode.h>
#include <webp/encode.h>

#include <string.h>

#include <algorithm>
#include <map>
#include <vector>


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


// gdk-pixbuf usually has no WebP loader; libwebp does it instead.
static Bitmap*
LoadWebP(const char* path)
{
	gchar* contents;
	gsize length;
	if (!g_file_get_contents(path, &contents, &length, NULL))
		return NULL;
	Bitmap* bitmap = NULL;
	if (length >= 12 && memcmp(contents, "RIFF", 4) == 0
		&& memcmp(contents + 8, "WEBP", 4) == 0) {
		int width;
		int height;
		uint8_t* rgba = WebPDecodeRGBA((const uint8_t*)contents, length,
			&width, &height);
		if (rgba != NULL) {
			bitmap = NewImage(width, height, make_color(0, 0, 0, 0));
			if (bitmap != NULL) {
				ImageOps::Pixels pixels = bitmap->Pixels();
				for (int32 y = 0; y < height; y++) {
					for (int32 x = 0; x < width; x++) {
						const uint8_t* p = rgba + ((size_t)y * width + x) * 4;
						pixels.At(x, y) = PremultipliedPixel(
							make_color(p[0], p[1], p[2], p[3]));
					}
				}
			}
			WebPFree(rgba);
		}
	}
	g_free(contents);
	return bitmap;
}


Bitmap*
Load(const char* path)
{
	GdkPixbuf* pixbuf = gdk_pixbuf_new_from_file(path, NULL);
	if (pixbuf == NULL)
		return LoadWebP(path);
	// A camera writes the photo as the sensor saw it and notes how the
	// camera was held; turn it the way it was taken.
	GdkPixbuf* oriented = gdk_pixbuf_apply_embedded_orientation(pixbuf);
	g_object_unref(pixbuf);
	if (oriented == NULL)
		return NULL;
	Bitmap* bitmap = FromPixbuf(oriented);
	g_object_unref(oriented);
	return bitmap;
}


// What Save() writes: the formats the Haiku version shipped translators
// for. In the order of kFileTypes.
enum file_format {
	FORMAT_PNG,
	FORMAT_JPEG,
	FORMAT_BMP,
	FORMAT_TIFF,
	FORMAT_ICO,
	FORMAT_GIF,
	FORMAT_TGA,
	FORMAT_WEBP,
	FORMAT_PPM,

	FORMAT_COUNT
};

const FileType kFileTypes[] = {
	{ "PNG", { "png", NULL } },
	{ "JPEG", { "jpg", "jpeg", "jpe", NULL } },
	{ "BMP", { "bmp", NULL } },
	{ "TIFF", { "tiff", "tif", NULL } },
	{ "ICO", { "ico", NULL } },
	{ "GIF", { "gif", NULL } },
	{ "TGA", { "tga", NULL } },
	{ "WebP", { "webp", NULL } },
	{ "PPM", { "ppm", "pnm", NULL } }
};
const int kFileTypeCount = sizeof(kFileTypes) / sizeof(kFileTypes[0]);
static_assert(sizeof(kFileTypes) / sizeof(kFileTypes[0]) == FORMAT_COUNT,
	"kFileTypes and file_format must list the same formats");


int
FileTypeFor(const char* path)
{
	// The extension of the file name, not a dot in a folder name.
	gchar* name = g_path_get_basename(path);
	const char* dot = strrchr(name, '.');
	int found = -1;
	for (int type = 0; dot != NULL && type < kFileTypeCount; type++) {
		for (const char* const* extension = kFileTypes[type].extensions;
				*extension != NULL; extension++) {
			if (g_ascii_strcasecmp(dot + 1, *extension) == 0)
				found = type;
		}
	}
	g_free(name);
	return found;
}


std::string
WithExtension(const char* name, int type)
{
	if (type < 0 || type >= kFileTypeCount)
		return name;
	if (FileTypeFor(name) == type)
		return name;
	std::string result = name;
	// Another image type's extension goes; any other dot is part of the
	// name.
	if (FileTypeFor(name) >= 0)
		result.erase(result.rfind('.'));
	return result + "." + kFileTypes[type].extensions[0];
}


// Any name that isn't one of kFileTypes gets PNG, as in Haiku.
static file_format
FormatFor(const char* path)
{
	int type = FileTypeFor(path);
	return type < 0 ? FORMAT_PNG : (file_format)type;
}


bool
IsLossy(const char* path)
{
	return FormatFor(path) == FORMAT_JPEG;
}


// The image on white, the colour the canvas starts with: for formats
// without transparency.
static Bitmap*
Flatten(const Bitmap* bitmap)
{
	Bitmap* flat = NewImage(bitmap->Width(), bitmap->Height());
	if (flat == NULL)
		return NULL;
	cairo_t* context = cairo_create(flat->Surface());
	cairo_set_source_surface(context, bitmap->Surface(), 0, 0);
	cairo_paint(context);
	cairo_destroy(context);
	return flat;
}


// Plain (not premultiplied) RGBA bytes, row after row, for the encoders.
static std::vector<uint8_t>
RgbaOf(const Bitmap* bitmap)
{
	ImageOps::Pixels pixels = bitmap->Pixels();
	std::vector<uint8_t> rgba((size_t)pixels.width * pixels.height * 4);
	uint8_t* out = rgba.data();
	for (int32 y = 0; y < pixels.height; y++) {
		for (int32 x = 0; x < pixels.width; x++) {
			uint32 p = pixels.At(x, y);
			uint32 alpha = ImageOps::Alpha(p);
			uint32 divisor = alpha == 0 ? 255 : alpha;
			*out++ = std::min(255u, ImageOps::Red(p) * 255 / divisor);
			*out++ = std::min(255u, ImageOps::Green(p) * 255 / divisor);
			*out++ = std::min(255u, ImageOps::Blue(p) * 255 / divisor);
			*out++ = alpha;
		}
	}
	return rgba;
}


static int
AppendGifData(GifFileType* gif, const GifByteType* bytes, int length)
{
	((std::string*)gif->UserData)->append((const char*)bytes, length);
	return length;
}


// GIF has at most 256 colours. A drawing usually has fewer, and then they
// are kept exactly; otherwise each pixel takes the nearest colour of a
// 6 x 7 x 6 cube. Pixels less than half opaque become transparent.
// shortcut: no dithering, so photos saved as GIF show bands; add it if
// people save photos as GIF.
static bool
EncodeGif(const std::vector<uint8_t>& rgba, int32 width, int32 height,
	std::string& out)
{
	size_t count = (size_t)width * height;
	bool transparent = false;
	bool exact = true;
	std::map<uint32_t, int> colors;
	for (size_t i = 0; i < count; i++) {
		const uint8_t* p = &rgba[i * 4];
		if (p[3] < 128) {
			transparent = true;
			continue;
		}
		if (exact) {
			colors.emplace((p[0] << 16) | (p[1] << 8) | p[2], 0);
			exact = colors.size() <= 256;
		}
	}
	const int transparentIndex = 255;
	if (colors.size() > (size_t)(transparent ? 255 : 256))
		exact = false;

	ColorMapObject* map = GifMakeMapObject(256, NULL);
	if (map == NULL)
		return false;
	memset(map->Colors, 0, 256 * sizeof(GifColorType));
	if (exact) {
		int index = 0;
		for (auto& color : colors) {
			color.second = index;
			map->Colors[index].Red = color.first >> 16;
			map->Colors[index].Green = (color.first >> 8) & 0xff;
			map->Colors[index].Blue = color.first & 0xff;
			index++;
		}
	} else {
		for (int r = 0; r < 6; r++) {
			for (int g = 0; g < 7; g++) {
				for (int b = 0; b < 6; b++) {
					GifColorType& color = map->Colors[r * 42 + g * 6 + b];
					color.Red = r * 255 / 5;
					color.Green = g * 255 / 6;
					color.Blue = b * 255 / 5;
				}
			}
		}
	}

	std::vector<GifByteType> indices(count);
	for (size_t i = 0; i < count; i++) {
		const uint8_t* p = &rgba[i * 4];
		if (p[3] < 128)
			indices[i] = transparentIndex;
		else if (exact)
			indices[i] = colors[(p[0] << 16) | (p[1] << 8) | p[2]];
		else {
			indices[i] = (p[0] * 6 / 256) * 42 + (p[1] * 7 / 256) * 6
				+ p[2] * 6 / 256;
		}
	}

	int error;
	GifFileType* gif = EGifOpen(&out, AppendGifData, &error);
	if (gif == NULL) {
		GifFreeMapObject(map);
		return false;
	}
	// GIF89a, which transparency needs
	EGifSetGifVersion(gif, true);
	bool ok = EGifPutScreenDesc(gif, width, height, 8, 0, map) == GIF_OK;
	if (ok && transparent) {
		GraphicsControlBlock control;
		control.DisposalMode = DISPOSAL_UNSPECIFIED;
		control.UserInputFlag = false;
		control.DelayTime = 0;
		control.TransparentColor = transparentIndex;
		GifByteType extension[4];
		size_t length = EGifGCBToExtension(&control, extension);
		ok = EGifPutExtension(gif, GRAPHICS_EXT_FUNC_CODE, length,
			extension) == GIF_OK;
	}
	ok = ok && EGifPutImageDesc(gif, 0, 0, width, height, false, NULL)
		== GIF_OK;
	for (int32 y = 0; ok && y < height; y++) {
		ok = EGifPutLine(gif, &indices[(size_t)y * width], width)
			== GIF_OK;
	}
	if (EGifCloseFile(gif, &error) != GIF_OK)
		ok = false;
	GifFreeMapObject(map);
	return ok;
}


// Uncompressed 32-bit TGA, top row first.
static void
EncodeTga(const std::vector<uint8_t>& rgba, int32 width, int32 height,
	std::string& out)
{
	unsigned char header[18] = { 0 };
	header[2] = 2;	// true colour, uncompressed
	header[12] = width & 0xff;
	header[13] = width >> 8;
	header[14] = height & 0xff;
	header[15] = height >> 8;
	header[16] = 32;
	header[17] = 0x28;	// 8 bits of alpha, rows from the top
	out.assign((const char*)header, sizeof(header));
	out.reserve(out.size() + rgba.size());
	for (size_t i = 0; i < rgba.size(); i += 4) {
		out += (char)rgba[i + 2];
		out += (char)rgba[i + 1];
		out += (char)rgba[i];
		out += (char)rgba[i + 3];
	}
}


// Binary PPM, of an image without transparency.
static void
EncodePpm(const std::vector<uint8_t>& rgba, int32 width, int32 height,
	std::string& out)
{
	gchar* header = g_strdup_printf("P6\n%d %d\n255\n", width, height);
	out = header;
	g_free(header);
	out.reserve(out.size() + rgba.size() / 4 * 3);
	for (size_t i = 0; i < rgba.size(); i += 4)
		out.append((const char*)&rgba[i], 3);
}


static bool
SaveWithPixbuf(const Bitmap* bitmap, const char* path, const char* type,
	std::string* error)
{
	GdkPixbuf* pixbuf = ToPixbuf(bitmap);
	if (pixbuf == NULL) {
		if (error != NULL)
			*error = "out of memory";
		return false;
	}
	GError* gerror = NULL;
	// gdk-pixbuf's JPEG default, 75, leaves rings around every edge.
	bool saved = strcmp(type, "jpeg") == 0
		? gdk_pixbuf_save(pixbuf, path, type, &gerror, "quality", "90", NULL)
		: gdk_pixbuf_save(pixbuf, path, type, &gerror, NULL);
	g_object_unref(pixbuf);
	if (!saved) {
		if (error != NULL)
			*error = gerror != NULL ? gerror->message : "unknown error";
		g_clear_error(&gerror);
	}
	return saved;
}


bool
Save(const Bitmap* bitmap, const char* path, std::string* error)
{
	file_format format = FormatFor(path);
	// An icon is at most 256 x 256. The Haiku version wrote PNG for an
	// image it couldn't make an icon of, and so does this.
	if (format == FORMAT_ICO
		&& (bitmap->Width() > 256 || bitmap->Height() > 256)) {
		format = FORMAT_PNG;
	}
	bool opaque = format == FORMAT_JPEG || format == FORMAT_BMP
		|| format == FORMAT_PPM;
	Bitmap* flat = opaque ? Flatten(bitmap) : NULL;
	if (opaque && flat == NULL) {
		if (error != NULL)
			*error = "out of memory";
		return false;
	}
	const Bitmap* image = flat != NULL ? flat : bitmap;

	bool saved;
	std::string data;
	switch (format) {
		case FORMAT_JPEG:
			saved = SaveWithPixbuf(image, path, "jpeg", error);
			break;
		case FORMAT_BMP:
			saved = SaveWithPixbuf(image, path, "bmp", error);
			break;
		case FORMAT_TIFF:
			saved = SaveWithPixbuf(image, path, "tiff", error);
			break;
		case FORMAT_ICO:
			saved = SaveWithPixbuf(image, path, "ico", error);
			break;
		case FORMAT_GIF:
			saved = EncodeGif(RgbaOf(image), image->Width(), image->Height(),
				data);
			if (!saved && error != NULL)
				*error = "can't encode GIF";
			break;
		case FORMAT_TGA:
			EncodeTga(RgbaOf(image), image->Width(), image->Height(), data);
			saved = true;
			break;
		case FORMAT_WEBP:
		{
			std::vector<uint8_t> rgba = RgbaOf(image);
			uint8_t* encoded = NULL;
			// Lossless: a drawing has hard edges that lossy WebP smears.
			size_t size = WebPEncodeLosslessRGBA(rgba.data(),
				image->Width(), image->Height(), image->Width() * 4,
				&encoded);
			saved = size != 0;
			if (saved)
				data.assign((const char*)encoded, size);
			else if (error != NULL)
				*error = "can't encode WebP";
			WebPFree(encoded);
			break;
		}
		case FORMAT_PPM:
			EncodePpm(RgbaOf(image), image->Width(), image->Height(), data);
			saved = true;
			break;
		case FORMAT_PNG:
		default:
			saved = SaveWithPixbuf(image, path, "png", error);
			break;
	}
	delete flat;

	// The encoders above only made the bytes; write them.
	if (saved && !data.empty()) {
		GError* gerror = NULL;
		saved = g_file_set_contents(path, data.data(), data.size(), &gerror);
		if (!saved) {
			if (error != NULL)
				*error = gerror != NULL ? gerror->message : "unknown error";
			g_clear_error(&gerror);
		}
	}
	return saved;
}


static GdkClipboard*
Clipboard()
{
	GdkDisplay* display = gdk_display_get_default();
	return display == NULL ? NULL : gdk_display_get_clipboard(display);
}


void
CopyToClipboard(const Bitmap* bitmap)
{
	GdkClipboard* clipboard = Clipboard();
	if (bitmap == NULL || clipboard == NULL)
		return;
	GdkPixbuf* pixbuf = ToPixbuf(bitmap);
	if (pixbuf == NULL)
		return;
	GdkTexture* texture = gdk_texture_new_for_pixbuf(pixbuf);
	g_object_unref(pixbuf);
	if (texture != NULL) {
		gdk_clipboard_set_texture(clipboard, texture);
		g_object_unref(texture);
	}
}


// GDK 4 reads the clipboard asynchronously; wait for it, as the old
// synchronous call did.
struct ClipboardRead {
	GdkTexture*	texture;
	GMainLoop*	loop;
};


static void
ReadTexture(GObject* source, GAsyncResult* result, gpointer data)
{
	ClipboardRead* read = (ClipboardRead*)data;
	GError* error = NULL;
	read->texture = gdk_clipboard_read_texture_finish(GDK_CLIPBOARD(source),
		result, &error);
	if (error != NULL)
		g_error_free(error);
	g_main_loop_quit(read->loop);
}


Bitmap*
PasteFromClipboard()
{
	GdkClipboard* clipboard = Clipboard();
	if (clipboard == NULL)
		return NULL;

	ClipboardRead read = { NULL, g_main_loop_new(NULL, FALSE) };
	gdk_clipboard_read_texture_async(clipboard, NULL, ReadTexture, &read);
	g_main_loop_run(read.loop);
	g_main_loop_unref(read.loop);
	if (read.texture == NULL)
		return NULL;

	int32 width = gdk_texture_get_width(read.texture);
	int32 height = gdk_texture_get_height(read.texture);
	Bitmap* bitmap = NewImage(width, height, make_color(0, 0, 0, 0));
	if (bitmap != NULL) {
		// The texture downloads as cairo ARGB32, which is what the
		// bitmap holds.
		ImageOps::Pixels pixels = bitmap->Pixels();
		gdk_texture_download(read.texture, (guchar*)pixels.bits,
			pixels.stride * 4);
		bitmap->Surface();
	}
	g_object_unref(read.texture);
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

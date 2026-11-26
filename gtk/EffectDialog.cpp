/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "EffectDialog.h"

#include <glib/gi18n.h>

#include <algorithm>

#include "Effects.h"
#include "GtkCompat.h"
#include "ImageIO.h"


namespace {

static const int kPreviewSize = 180;


const char*
TitleFor(effect_id effect)
{
	switch (effect) {
		case EFFECT_GAUSSIAN_BLUR:
			return _("Gaussian blur");
		case EFFECT_SHARPEN:
			return _("Sharpen");
		case EFFECT_CUSTOM:
		default:
			return _("Custom effect");
	}
}


void
DrawPreview(GtkDrawingArea*, cairo_t* context, int width, int height,
	gpointer data)
{
	cairo_set_source_rgb(context, 0.5, 0.5, 0.5);
	cairo_paint(context);

	Bitmap* image = ((EffectDialog*)data)->Image();
	if (image == NULL || image->Width() < 1 || image->Height() < 1)
		return;

	double scale = std::min(1.0, std::min((double)width / image->Width(),
		(double)height / image->Height()));
	double imageWidth = image->Width() * scale;
	double imageHeight = image->Height() * scale;
	double x = (width - imageWidth) / 2;
	double y = (height - imageHeight) / 2;

	cairo_save(context);
	cairo_translate(context, x, y);
	cairo_scale(context, scale, scale);
	cairo_set_source_surface(context, image->Surface(), 0, 0);
	cairo_pattern_set_filter(cairo_get_source(context), CAIRO_FILTER_GOOD);
	cairo_paint(context);
	cairo_restore(context);

	cairo_set_line_width(context, 1);
	cairo_rectangle(context, x, y, imageWidth, imageHeight);
	cairo_stroke(context);
}

}	// anonymous namespace


EffectDialog::EffectDialog(effect_id effect, const Bitmap* source,
	GtkWindow* parent)
	:
	fEffect(effect),
	fImage(ImageIO::Copy(source)),
	fPreview(gtk_drawing_area_new()),
	fScale(NULL)
{
	for (int i = 0; i < 9; i++)
		fKernel[i] = NULL;

	fDialog = gtk_dialog_new_with_buttons(TitleFor(effect), parent,
		GTK_DIALOG_MODAL, _("Cancel"), GTK_RESPONSE_CANCEL,
		_("Apply"), GTK_RESPONSE_APPLY, _("OK"), GTK_RESPONSE_OK, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(fDialog), GTK_RESPONSE_OK);
	gtk_window_set_resizable(GTK_WINDOW(fDialog), FALSE);

	GtkWidget* box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	SetMargin(box, 12);
	gtk_box_append(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(fDialog))),
		box);

	gtk_widget_set_size_request(fPreview, kPreviewSize, kPreviewSize);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(fPreview), DrawPreview,
		this, NULL);
	gtk_box_append(GTK_BOX(box), fPreview);

	GtkWidget* settings = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_set_hexpand(settings, TRUE);
	gtk_widget_set_vexpand(settings, TRUE);
	gtk_box_append(GTK_BOX(box), settings);
	if (effect == EFFECT_CUSTOM) {
		GtkWidget* grid = gtk_grid_new();
		gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
		gtk_grid_set_column_spacing(GTK_GRID(grid), 4);
		for (int i = 0; i < 9; i++) {
			fKernel[i] = gtk_entry_new();
			gtk_editable_set_width_chars(GTK_EDITABLE(fKernel[i]), 3);
			gtk_editable_set_text(GTK_EDITABLE(fKernel[i]),
				i == 4 ? "1" : "0");
			gtk_grid_attach(GTK_GRID(grid), fKernel[i], i % 3, i / 3,
				1, 1);
		}
		gtk_box_append(GTK_BOX(settings), grid);
	} else {
		fScale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,
			1, 10, 1);
		gtk_scale_set_digits(GTK_SCALE(fScale), 0);
		// Its natural width is a few pixels: too short to aim at 1 to 10.
		gtk_widget_set_size_request(fScale, 160, -1);
		gtk_box_append(GTK_BOX(settings),
			gtk_label_new(_("Intensity")));
		gtk_box_append(GTK_BOX(settings), fScale);
	}
}


EffectDialog::~EffectDialog()
{
	delete fImage;
}


void
EffectDialog::Apply()
{
	Bitmap* result = NULL;
	if (fEffect == EFFECT_CUSTOM) {
		double kernel[9];
		for (int i = 0; i < 9; i++) {
			kernel[i] = g_ascii_strtod(
				gtk_editable_get_text(GTK_EDITABLE(fKernel[i])), NULL);
		}
		result = Effects::Apply(fEffect, fImage, 1, kernel);
	} else {
		int intensity = (int)gtk_range_get_value(GTK_RANGE(fScale));
		result = Effects::Apply(fEffect, fImage, intensity, NULL);
	}

	if (result != NULL) {
		delete fImage;
		fImage = result;
		gtk_widget_queue_draw(fPreview);
	}
}


Bitmap*
EffectDialog::TakeResult()
{
	Bitmap* result = fImage;
	fImage = NULL;
	return result;
}

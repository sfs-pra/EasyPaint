/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "EffectDialog.h"

#include <glib/gi18n.h>

#include <algorithm>

#include "Effects.h"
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


gboolean
DrawPreview(GtkWidget* widget, cairo_t* context, gpointer data)
{
	int width = gtk_widget_get_allocated_width(widget);
	int height = gtk_widget_get_allocated_height(widget);
	cairo_set_source_rgb(context, 0.5, 0.5, 0.5);
	cairo_paint(context);

	Bitmap* image = ((EffectDialog*)data)->Image();
	if (image == NULL || image->Width() < 1 || image->Height() < 1)
		return TRUE;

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
	return TRUE;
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
	g_object_set(box, "margin", 12, NULL);
	gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(
		GTK_DIALOG(fDialog))), box);

	gtk_widget_set_size_request(fPreview, kPreviewSize, kPreviewSize);
	g_signal_connect(fPreview, "draw", G_CALLBACK(DrawPreview), this);
	gtk_box_pack_start(GTK_BOX(box), fPreview, FALSE, FALSE, 0);

	GtkWidget* settings = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_box_pack_start(GTK_BOX(box), settings, TRUE, TRUE, 0);
	if (effect == EFFECT_CUSTOM) {
		GtkWidget* grid = gtk_grid_new();
		g_object_set(grid, "row-spacing", 4, "column-spacing", 4, NULL);
		for (int i = 0; i < 9; i++) {
			fKernel[i] = gtk_entry_new();
			gtk_entry_set_width_chars(GTK_ENTRY(fKernel[i]), 3);
			gtk_entry_set_text(GTK_ENTRY(fKernel[i]), i == 4 ? "1" : "0");
			gtk_grid_attach(GTK_GRID(grid), fKernel[i], i % 3, i / 3,
				1, 1);
		}
		gtk_box_pack_start(GTK_BOX(settings), grid, FALSE, FALSE, 0);
	} else {
		fScale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,
			1, 10, 1);
		gtk_scale_set_digits(GTK_SCALE(fScale), 0);
		// Its natural width is a few pixels: too short to aim at 1 to 10.
		gtk_widget_set_size_request(fScale, 160, -1);
		gtk_box_pack_start(GTK_BOX(settings), gtk_label_new(
			_("Intensity")), FALSE, FALSE, 0);
		gtk_box_pack_start(GTK_BOX(settings), fScale, FALSE, FALSE, 0);
	}

	// gtk_dialog_run() shows only the dialog itself, not what is in it.
	gtk_widget_show_all(gtk_dialog_get_content_area(GTK_DIALOG(fDialog)));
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
				gtk_entry_get_text(GTK_ENTRY(fKernel[i])), NULL);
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

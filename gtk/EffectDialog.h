/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#ifndef EFFECT_DIALOG_H
#define EFFECT_DIALOG_H

#include <gtk/gtk.h>

#include "Bitmap.h"
#include "Constants.h"


class EffectDialog {
public:
								EffectDialog(effect_id effect,
									const Bitmap* source,
									GtkWindow* parent = NULL);
								~EffectDialog();

	GtkWidget*					Widget() const { return fDialog; }
	Bitmap*						Image() const { return fImage; }
	void						Apply();
	Bitmap*						TakeResult();

private:
								EffectDialog(const EffectDialog&);
	EffectDialog&				operator=(const EffectDialog&);

	GtkWidget*					fDialog;
	effect_id					fEffect;
	Bitmap*						fImage;
	GtkWidget*					fPreview;
	GtkWidget*					fScale;
	GtkWidget*					fKernel[9];
};

#endif	// EFFECT_DIALOG_H

/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#ifndef SIZE_DIALOG_H
#define SIZE_DIALOG_H

#include <gtk/gtk.h>

#include "Constants.h"
#include "SizeModel.h"


class SizeDialog {
public:
								SizeDialog(size_dialog_mode mode,
									int32 width, int32 height,
									GtkWindow* parent = NULL);

	GtkWidget*					Widget() const { return fDialog; }
	int32						Width() const { return fModel.Width(); }
	int32						Height() const { return fModel.Height(); }

	// Used by tests/UiTest.cpp in place of the user.
	void						SetKeepAspect(bool keep);
	void						SetWidth(int32 width);

private:
								SizeDialog(const SizeDialog&);
	SizeDialog&					operator=(const SizeDialog&);

	GtkWidget*					_Label(const char* text);
	void						_Sync();

	GtkWidget*					fDialog;
	GtkWidget*					fOriginalLabel;
	GtkWidget*					fNewLabel;
	GtkWidget*					fPixelsRadio;
	GtkWidget*					fPercentRadio;
	GtkWidget*					fWidthSpin;
	GtkWidget*					fHeightSpin;
	GtkWidget*					fWidthPercentSpin;
	GtkWidget*					fHeightPercentSpin;
	GtkWidget*					fKeepAspect;
	SizeModel					fModel;
	bool						fUpdating;
};

#endif	// SIZE_DIALOG_H

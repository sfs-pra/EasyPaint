/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#ifndef SETTINGS_DIALOG_H
#define SETTINGS_DIALOG_H

#include <gtk/gtk.h>

#include "Compat.h"


class SettingsDialog {
public:
								SettingsDialog(GtkWindow* parent = NULL);

	GtkWidget*					Widget() const { return fDialog; }
	void						SetHistoryDepth(int32 depth);
	void						Accept();

private:
								SettingsDialog(const SettingsDialog&);
	SettingsDialog&				operator=(const SettingsDialog&);

	GtkWidget*					fDialog;
	GtkWidget*					fWidthSpin;
	GtkWidget*					fHeightSpin;
	GtkWidget*					fHistorySpin;
	GtkWidget*					fAutoSave;
	GtkWidget*					fIntervalSpin;
	GtkWidget*					fAskSize;
	GtkWidget*					fRestoreSize;
};

#endif	// SETTINGS_DIALOG_H

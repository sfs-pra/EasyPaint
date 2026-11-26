/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "SettingsDialog.h"

#include <glib/gi18n.h>

#include "App.h"
#include "GtkCompat.h"
#include "Settings.h"


static GtkWidget*
NewSpin(int maximum, int value)
{
	GtkWidget* spin = gtk_spin_button_new_with_range(1, maximum, 1);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), value);
	gtk_widget_set_hexpand(spin, TRUE);
	return spin;
}


SettingsDialog::SettingsDialog(GtkWindow* parent)
{
	fDialog = gtk_dialog_new_with_buttons(_("Settings"), parent,
		GTK_DIALOG_MODAL, _("Cancel"), GTK_RESPONSE_CANCEL,
		_("OK"), GTK_RESPONSE_OK, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(fDialog), GTK_RESPONSE_OK);
	gtk_window_set_resizable(GTK_WINDOW(fDialog), FALSE);

	GtkWidget* imageFrame = gtk_frame_new(_("Image"));
	GtkWidget* imageGrid = gtk_grid_new();
	SetMargin(imageGrid, 8);
	gtk_grid_set_row_spacing(GTK_GRID(imageGrid), 6);
	gtk_grid_set_column_spacing(GTK_GRID(imageGrid), 8);
	gtk_frame_set_child(GTK_FRAME(imageFrame), imageGrid);

	fWidthSpin = NewSpin(9999, gSettings->BaseWidth());
	fHeightSpin = NewSpin(9999, gSettings->BaseHeight());
	fHistorySpin = NewSpin(99, gSettings->HistoryDepth());
	fAutoSave = gtk_check_button_new_with_label(_("Save automatically"));
	gtk_check_button_set_active(GTK_CHECK_BUTTON(fAutoSave),
		gSettings->AutoSave());
	gtk_widget_set_tooltip_text(fAutoSave, _("JPEG files are not saved "
		"automatically: every save loses some quality."));
	fIntervalSpin = NewSpin(3000, gSettings->AutoSaveInterval());

	gtk_grid_attach(GTK_GRID(imageGrid),
		gtk_label_new(_("New image size:")), 0, 0, 1, 1);
	gtk_grid_attach(GTK_GRID(imageGrid), gtk_label_new(_("Width:")),
		0, 1, 1, 1);
	gtk_grid_attach(GTK_GRID(imageGrid), fWidthSpin, 1, 1, 1, 1);
	gtk_grid_attach(GTK_GRID(imageGrid), gtk_label_new(_("Height:")),
		2, 1, 1, 1);
	gtk_grid_attach(GTK_GRID(imageGrid), fHeightSpin, 3, 1, 1, 1);
	gtk_grid_attach(GTK_GRID(imageGrid), gtk_label_new(_("Undo steps:")),
		0, 2, 1, 1);
	gtk_grid_attach(GTK_GRID(imageGrid), fHistorySpin, 1, 2, 1, 1);
	gtk_grid_attach(GTK_GRID(imageGrid), fAutoSave, 0, 3, 2, 1);
	gtk_grid_attach(GTK_GRID(imageGrid),
		gtk_label_new(_("Every (seconds):")), 2, 3, 1, 1);
	gtk_grid_attach(GTK_GRID(imageGrid), fIntervalSpin, 3, 3, 1, 1);

	GtkWidget* windowsFrame = gtk_frame_new(_("Windows"));
	GtkWidget* windowsBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	SetMargin(windowsBox, 8);
	gtk_frame_set_child(GTK_FRAME(windowsFrame), windowsBox);
	fAskSize = gtk_check_button_new_with_label(
		_("Ask for the size of new images"));
	gtk_check_button_set_active(GTK_CHECK_BUTTON(fAskSize),
		gSettings->AskCanvasSize());
	fRestoreSize = gtk_check_button_new_with_label(
		_("Open windows where the last one was closed"));
	gtk_check_button_set_active(GTK_CHECK_BUTTON(fRestoreSize),
		gSettings->RestoreWindowSize());
	gtk_box_append(GTK_BOX(windowsBox), fAskSize);
	gtk_box_append(GTK_BOX(windowsBox), fRestoreSize);

	GtkWidget* area = gtk_dialog_get_content_area(GTK_DIALOG(fDialog));
	SetMargin(area, 8);
	gtk_box_set_spacing(GTK_BOX(area), 8);
	gtk_box_append(GTK_BOX(area), imageFrame);
	gtk_box_append(GTK_BOX(area), windowsFrame);

	gtk_widget_set_sensitive(fIntervalSpin, gSettings->AutoSave());
	g_signal_connect(fAutoSave, "toggled", G_CALLBACK(
		+[](GtkCheckButton* button, gpointer data) {
			SettingsDialog* dialog = (SettingsDialog*)data;
			gtk_widget_set_sensitive(dialog->fIntervalSpin,
				gtk_check_button_get_active(button));
		}), this);
}


void
SettingsDialog::SetHistoryDepth(int32 depth)
{
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(fHistorySpin), depth);
}


void
SettingsDialog::Accept()
{
	gSettings->SetBaseSize(
		gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(fWidthSpin)),
		gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(fHeightSpin)));
	gSettings->SetHistoryDepth(
		gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(fHistorySpin)));
	gSettings->SetAutoSave(
		gtk_check_button_get_active(GTK_CHECK_BUTTON(fAutoSave)),
		gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(fIntervalSpin)));
	gSettings->SetAskCanvasSize(
		gtk_check_button_get_active(GTK_CHECK_BUTTON(fAskSize)));
	gSettings->SetRestoreWindowSize(
		gtk_check_button_get_active(GTK_CHECK_BUTTON(fRestoreSize)));
	gSettings->Save();
	App::SettingsChanged();
}

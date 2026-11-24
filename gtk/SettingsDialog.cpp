/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "SettingsDialog.h"

#include <glib/gi18n.h>

#include "App.h"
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
	g_object_set(imageGrid, "margin", 8, "row-spacing", 6,
		"column-spacing", 8, NULL);
	gtk_container_add(GTK_CONTAINER(imageFrame), imageGrid);

	fWidthSpin = NewSpin(9999, gSettings->BaseWidth());
	fHeightSpin = NewSpin(9999, gSettings->BaseHeight());
	fHistorySpin = NewSpin(99, gSettings->HistoryDepth());
	fAutoSave = gtk_check_button_new_with_label(_("Save automatically"));
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fAutoSave),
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
	g_object_set(windowsBox, "margin", 8, NULL);
	gtk_container_add(GTK_CONTAINER(windowsFrame), windowsBox);
	fAskSize = gtk_check_button_new_with_label(
		_("Ask for the size of new images"));
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fAskSize),
		gSettings->AskCanvasSize());
	fRestoreSize = gtk_check_button_new_with_label(
		_("Open windows where the last one was closed"));
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fRestoreSize),
		gSettings->RestoreWindowSize());
	gtk_box_pack_start(GTK_BOX(windowsBox), fAskSize, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(windowsBox), fRestoreSize, FALSE, FALSE, 0);

	GtkWidget* area = gtk_dialog_get_content_area(GTK_DIALOG(fDialog));
	g_object_set(area, "margin", 8, "spacing", 8, NULL);
	gtk_container_add(GTK_CONTAINER(area), imageFrame);
	gtk_container_add(GTK_CONTAINER(area), windowsFrame);
	// gtk_dialog_run() shows only the dialog itself, not what is in it.
	gtk_widget_show_all(area);

	gtk_widget_set_sensitive(fIntervalSpin, gSettings->AutoSave());
	g_signal_connect(fAutoSave, "toggled", G_CALLBACK(
		+[](GtkToggleButton* button, gpointer data) {
			SettingsDialog* dialog = (SettingsDialog*)data;
			gtk_widget_set_sensitive(dialog->fIntervalSpin,
				gtk_toggle_button_get_active(button));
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
		gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(fAutoSave)),
		gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(fIntervalSpin)));
	gSettings->SetAskCanvasSize(
		gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(fAskSize)));
	gSettings->SetRestoreWindowSize(
		gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(fRestoreSize)));
	gSettings->Save();
	App::SettingsChanged();
}

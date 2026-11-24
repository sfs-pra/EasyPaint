/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "SizeDialog.h"

#include <glib/gi18n.h>


static const char*
TitleFor(size_dialog_mode mode)
{
	switch (mode) {
		case SIZE_NEW_IMAGE:
			return _("New image");
		case SIZE_IMAGE:
			return _("Image size");
		case SIZE_CANVAS:
		default:
			return _("Canvas size");
	}
}


static GtkWidget*
NewSpin(int maximum, int value)
{
	GtkWidget* spin = gtk_spin_button_new_with_range(1, maximum, 1);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), value);
	gtk_widget_set_hexpand(spin, TRUE);
	return spin;
}


SizeDialog::SizeDialog(size_dialog_mode mode, int32 width, int32 height,
	GtkWindow* parent)
	:
	fModel(width, height),
	fUpdating(false)
{
	fDialog = gtk_dialog_new_with_buttons(TitleFor(mode), parent,
		GTK_DIALOG_MODAL, _("Cancel"), GTK_RESPONSE_CANCEL,
		_("OK"), GTK_RESPONSE_OK, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(fDialog), GTK_RESPONSE_OK);
	gtk_window_set_resizable(GTK_WINDOW(fDialog), FALSE);

	GtkWidget* grid = gtk_grid_new();
	g_object_set(grid, "margin", 12, "row-spacing", 8,
		"column-spacing", 8, NULL);
	gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(
		GTK_DIALOG(fDialog))), grid);

	fOriginalLabel = _Label(_("Original size:"));
	fNewLabel = _Label(_("New size:"));
	gtk_widget_set_halign(fOriginalLabel, GTK_ALIGN_END);
	gtk_widget_set_halign(fNewLabel, GTK_ALIGN_END);
	gtk_grid_attach(GTK_GRID(grid), fOriginalLabel, 0, 0, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), fNewLabel, 0, 1, 1, 1);

	GtkWidget* originalValue = _Label("");
	GtkWidget* newValue = _Label("");
	gtk_widget_set_halign(originalValue, GTK_ALIGN_START);
	gtk_widget_set_halign(newValue, GTK_ALIGN_START);
	gchar* text = g_strdup_printf("%d × %d", fModel.OriginalWidth(),
		fModel.OriginalHeight());
	gtk_label_set_text(GTK_LABEL(originalValue), text);
	g_free(text);
	gtk_grid_attach(GTK_GRID(grid), originalValue, 1, 0, 2, 1);
	gtk_grid_attach(GTK_GRID(grid), newValue, 1, 1, 2, 1);
	g_object_set_data(G_OBJECT(fDialog), "new-size", newValue);

	gtk_grid_attach(GTK_GRID(grid), _Label(_("Width:")), 1, 2, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), _Label(_("Height:")), 2, 2, 1, 1);

	fPixelsRadio = gtk_radio_button_new_with_label(NULL, _("Pixels"));
	fPercentRadio = gtk_radio_button_new_with_label_from_widget(
		GTK_RADIO_BUTTON(fPixelsRadio), _("Percent"));
	gtk_grid_attach(GTK_GRID(grid), fPixelsRadio, 0, 3, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), fPercentRadio, 0, 4, 1, 1);

	fWidthSpin = NewSpin(9999, fModel.Width());
	fHeightSpin = NewSpin(9999, fModel.Height());
	fWidthPercentSpin = NewSpin(1000, fModel.WidthPercent());
	fHeightPercentSpin = NewSpin(1000, fModel.HeightPercent());
	gtk_grid_attach(GTK_GRID(grid), fWidthSpin, 1, 3, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), fHeightSpin, 2, 3, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), fWidthPercentSpin, 1, 4, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), fHeightPercentSpin, 2, 4, 1, 1);

	fKeepAspect = gtk_check_button_new_with_label(_("Keep aspect ratio"));
	gtk_grid_attach(GTK_GRID(grid), fKeepAspect, 0, 5, 3, 1);

	g_signal_connect(fPixelsRadio, "toggled", G_CALLBACK(
		+[](GtkToggleButton* button, gpointer data) {
			SizeDialog* dialog = (SizeDialog*)data;
			if (dialog->fUpdating
				|| !gtk_toggle_button_get_active(button))
				return;
			dialog->fModel.SetUsePercent(false);
			dialog->_Sync();
		}), this);
	g_signal_connect(fPercentRadio, "toggled", G_CALLBACK(
		+[](GtkToggleButton* button, gpointer data) {
			SizeDialog* dialog = (SizeDialog*)data;
			if (dialog->fUpdating
				|| !gtk_toggle_button_get_active(button))
				return;
			dialog->fModel.SetUsePercent(true);
			dialog->_Sync();
		}), this);
	g_signal_connect(fWidthSpin, "value-changed", G_CALLBACK(
		+[](GtkSpinButton* spin, gpointer data) {
			SizeDialog* dialog = (SizeDialog*)data;
			if (dialog->fUpdating)
				return;
			dialog->fModel.SetWidth(
				gtk_spin_button_get_value_as_int(spin));
			dialog->_Sync();
		}), this);
	g_signal_connect(fHeightSpin, "value-changed", G_CALLBACK(
		+[](GtkSpinButton* spin, gpointer data) {
			SizeDialog* dialog = (SizeDialog*)data;
			if (dialog->fUpdating)
				return;
			dialog->fModel.SetHeight(
				gtk_spin_button_get_value_as_int(spin));
			dialog->_Sync();
		}), this);
	g_signal_connect(fWidthPercentSpin, "value-changed", G_CALLBACK(
		+[](GtkSpinButton* spin, gpointer data) {
			SizeDialog* dialog = (SizeDialog*)data;
			if (dialog->fUpdating)
				return;
			dialog->fModel.SetWidthPercent(
				gtk_spin_button_get_value_as_int(spin));
			dialog->_Sync();
		}), this);
	g_signal_connect(fHeightPercentSpin, "value-changed", G_CALLBACK(
		+[](GtkSpinButton* spin, gpointer data) {
			SizeDialog* dialog = (SizeDialog*)data;
			if (dialog->fUpdating)
				return;
			dialog->fModel.SetHeightPercent(
				gtk_spin_button_get_value_as_int(spin));
			dialog->_Sync();
		}), this);
	g_signal_connect(fKeepAspect, "toggled", G_CALLBACK(
		+[](GtkToggleButton* button, gpointer data) {
			SizeDialog* dialog = (SizeDialog*)data;
			if (dialog->fUpdating)
				return;
			dialog->fModel.SetKeepAspect(
				gtk_toggle_button_get_active(button));
			dialog->_Sync();
		}), this);

	_Sync();
	// gtk_dialog_run() shows only the dialog itself, not what is in it.
	gtk_widget_show_all(gtk_dialog_get_content_area(GTK_DIALOG(fDialog)));
}


GtkWidget*
SizeDialog::_Label(const char* text)
{
	GtkWidget* label = gtk_label_new(text);
	gtk_widget_set_halign(label, GTK_ALIGN_START);
	return label;
}


void
SizeDialog::SetKeepAspect(bool keep)
{
	fModel.SetKeepAspect(keep);
	_Sync();
}


void
SizeDialog::SetWidth(int32 width)
{
	fModel.SetWidth(width);
	_Sync();
}


void
SizeDialog::_Sync()
{
	fUpdating = true;
	bool percent = fModel.UsePercent();
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fPixelsRadio), !percent);
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fPercentRadio), percent);
	gtk_widget_set_sensitive(fWidthSpin, !percent);
	gtk_widget_set_sensitive(fHeightSpin, !percent);
	gtk_widget_set_sensitive(fWidthPercentSpin, percent);
	gtk_widget_set_sensitive(fHeightPercentSpin, percent);

	gtk_spin_button_set_value(GTK_SPIN_BUTTON(fWidthSpin), fModel.Width());
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(fHeightSpin), fModel.Height());
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(fWidthPercentSpin),
		fModel.WidthPercent());
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(fHeightPercentSpin),
		fModel.HeightPercent());
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fKeepAspect),
		fModel.KeepAspect());

	gchar* text = g_strdup_printf("%d × %d", fModel.Width(), fModel.Height());
	GtkWidget* newValue = (GtkWidget*)g_object_get_data(G_OBJECT(fDialog),
		"new-size");
	gtk_label_set_text(GTK_LABEL(newValue), text);
	g_free(text);
	fUpdating = false;
}

/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "ToolBox.h"

#include <glib/gi18n.h>

#include "App.h"
#include "Settings.h"


static const char* kToolLabels[TOOL_COUNT] = {
	N_("Selection"),
	N_("Eraser"),
	N_("Colour picker"),
	N_("Magnifier"),
	N_("Pen"),
	N_("Line"),
	N_("Spray"),
	N_("Fill"),
	N_("Rectangle"),
	N_("Ellipse"),
	N_("Curve"),
	N_("Text")
};

static const char* kToolIcons[TOOL_COUNT] = {
	"tool-cursor",
	"tool-lastic",
	"tool-pipette",
	"tool-loupe",
	"tool-pencil",
	"tool-line",
	"tool-spray",
	"tool-fill",
	"tool-rectangle",
	"tool-ellipse",
	"tool-curve",
	"tool-text"
};

// The original's palette, in Qt's colours.
static const rgb_color kPalette[] = {
	{ 0, 0, 0, 255 },		{ 255, 255, 255, 255 },
	{ 255, 0, 0, 255 },		{ 128, 0, 0, 255 },
	{ 0, 255, 0, 255 },		{ 0, 128, 0, 255 },
	{ 0, 0, 255, 255 },		{ 0, 0, 128, 255 },
	{ 0, 255, 255, 255 },	{ 0, 128, 128, 255 },
	{ 255, 0, 255, 255 },	{ 128, 0, 128, 255 },
	{ 255, 255, 0, 255 },	{ 128, 128, 0, 255 },
	{ 160, 160, 164, 255 }
};

static const int32 kMaxPenSize = 50;
static const int32 kSwatchSize = 28;
static const int32 kPaletteSize = 20;


GdkRGBA
ToGdkColor(rgb_color color)
{
	GdkRGBA result;
	result.red = color.red / 255.0;
	result.green = color.green / 255.0;
	result.blue = color.blue / 255.0;
	result.alpha = color.alpha / 255.0;
	return result;
}


rgb_color
FromGdkColor(const GdkRGBA& color)
{
	rgb_color result;
	result.red = (uint8)(color.red * 255 + 0.5);
	result.green = (uint8)(color.green * 255 + 0.5);
	result.blue = (uint8)(color.blue * 255 + 0.5);
	result.alpha = (uint8)(color.alpha * 255 + 0.5);
	return result;
}


static gboolean
DrawPaletteSwatch(GtkWidget* widget, cairo_t* context, gpointer data)
{
	(void)data;
	int index = GPOINTER_TO_INT(g_object_get_data(
		G_OBJECT(widget), "palette-index"));
	if (index < 0 || index >= (int)(sizeof(kPalette) / sizeof(kPalette[0])))
		return FALSE;
	int size = gtk_widget_get_allocated_width(widget);
	if (size <= 0)
		return FALSE;

	cairo_set_line_width(context, 1);
	cairo_set_source_rgb(context, 0, 0, 0);
	cairo_rectangle(context, 0.5, 0.5, size - 1, size - 1);
	cairo_stroke(context);

	GdkRGBA gdk = ToGdkColor(kPalette[index]);
	gdk_cairo_set_source_rgba(context, &gdk);
	cairo_rectangle(context, 2, 2, size - 4, size - 4);
	cairo_fill(context);
	return FALSE;
}


static gboolean
PressPaletteSwatch(GtkWidget* widget, GdkEventButton* event, gpointer data)
{
	(void)data;
	int index = GPOINTER_TO_INT(g_object_get_data(
		G_OBJECT(widget), "palette-index"));
	bool secondary = event->button == GDK_BUTTON_SECONDARY
		|| (event->button == GDK_BUTTON_PRIMARY
			&& (event->state & GDK_CONTROL_MASK) != 0);
	PaletteBar* palette = (PaletteBar*)g_object_get_data(
		G_OBJECT(widget), "palette-owner");
	if (palette != NULL)
		palette->Choose(index, secondary);
	return TRUE;
}


PaletteBar::PaletteBar()
	:
	fWidget(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12))
{
	g_object_set(fWidget, "margin", 6, NULL);
	for (int i = 0; i < (int)(sizeof(kPalette) / sizeof(kPalette[0])); i++) {
		GtkWidget* swatch = gtk_drawing_area_new();
		gtk_widget_set_size_request(swatch, kPaletteSize, kPaletteSize);
		g_object_set_data(G_OBJECT(swatch), "palette-index",
			GINT_TO_POINTER(i));
		g_object_set_data(G_OBJECT(swatch), "palette-owner", this);
		g_signal_connect(swatch, "draw",
			G_CALLBACK(DrawPaletteSwatch), NULL);
		g_signal_connect(swatch, "button-press-event",
			G_CALLBACK(PressPaletteSwatch), NULL);
		// A drawing area gets no clicks unless it asks for them.
		gtk_widget_add_events(swatch, GDK_BUTTON_PRESS_MASK);
		gtk_widget_set_tooltip_text(swatch,
			_("Click: primary colour\nRight-click: secondary colour"));
		gtk_box_pack_start(GTK_BOX(fWidget), swatch, FALSE, FALSE, 0);
	}
	GtkWidget* glue = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_box_pack_start(GTK_BOX(fWidget), glue, TRUE, TRUE, 0);
}


void
PaletteBar::Choose(int index, bool secondary)
{
	if (index < 0 || index >= (int)(sizeof(kPalette) / sizeof(kPalette[0])))
		return;
	App::SetColor(secondary ? 1 : 0, kPalette[index]);
}


static gboolean
DrawSwatch(GtkWidget* widget, cairo_t* context, gpointer data)
{
	(void)data;
	int which = GPOINTER_TO_INT(g_object_get_data(
		G_OBJECT(widget), "swatch-which"));
	rgb_color color = which == 0
		? gSettings->PrimaryColor() : gSettings->SecondaryColor();
	// The grid may make the swatch wider or taller than asked for; draw in
	// what it got, not in a square of its width.
	int width = gtk_widget_get_allocated_width(widget);
	int height = gtk_widget_get_allocated_height(widget);
	if (width <= 6 || height <= 6)
		return FALSE;

	cairo_set_line_width(context, 1);
	cairo_set_source_rgb(context, 0, 0, 0);
	cairo_rectangle(context, 0.5, 0.5, width - 1, height - 1);
	cairo_stroke(context);

	GdkRGBA gdk = ToGdkColor(color);
	gdk_cairo_set_source_rgba(context, &gdk);
	cairo_rectangle(context, 3, 3, width - 6, height - 6);
	cairo_fill(context);
	return FALSE;
}


static gboolean
PressSwatch(GtkWidget* widget, GdkEventButton* event, gpointer data)
{
	ToolBox* box = (ToolBox*)data;
	int which = GPOINTER_TO_INT(g_object_get_data(
		G_OBJECT(widget), "swatch-which"));
	if ((event->button != 1 && event->button != 3) || box == NULL)
		return FALSE;

	const char* title = which == 0
		? _("Primary colour") : _("Secondary colour");
	GtkWidget* dialog = gtk_color_chooser_dialog_new(title, NULL);
	gtk_color_chooser_set_use_alpha(GTK_COLOR_CHOOSER(dialog), FALSE);
	GdkRGBA current = ToGdkColor(which == 0
		? gSettings->PrimaryColor() : gSettings->SecondaryColor());
	gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(dialog), &current);

	if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
		gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(dialog), &current);
		App::SetColor(which, FromGdkColor(current));
	}
	gtk_widget_destroy(dialog);
	return TRUE;
}


static GtkWidget*
MakeSwatch(ToolBox* box, int which)
{
	GtkWidget* swatch = gtk_drawing_area_new();
	gtk_widget_set_size_request(swatch, kSwatchSize, kSwatchSize);
	g_object_set_data(G_OBJECT(swatch), "swatch-which",
		GINT_TO_POINTER(which));
	g_signal_connect(swatch, "draw", G_CALLBACK(DrawSwatch), box);
	g_signal_connect(swatch, "button-press-event",
		G_CALLBACK(PressSwatch), box);
	// A drawing area gets no clicks unless it asks for them.
	gtk_widget_add_events(swatch, GDK_BUTTON_PRESS_MASK);
	gtk_widget_set_tooltip_text(swatch, which == 0
		? _("Primary colour: click to change")
		: _("Secondary colour: click to change"));
	return swatch;
}


ToolBox::ToolBox()
	:
	fWidget(gtk_grid_new()),
	fPenSpin(NULL),
	fUpdating(false)
{
	gtk_grid_set_row_spacing(GTK_GRID(fWidget), 6);
	gtk_grid_set_column_spacing(GTK_GRID(fWidget), 6);
	g_object_set(fWidget, "margin", 5, NULL);

	GSList* group = NULL;
	for (int i = 0; i < TOOL_COUNT; i++) {
		GtkWidget* button = gtk_radio_button_new(group);
		group = gtk_radio_button_get_group(GTK_RADIO_BUTTON(button));
		gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(button), FALSE);
		gtk_widget_set_size_request(button, kSwatchSize, kSwatchSize);
		gchar* path = g_strdup_printf("/org/easypaint/icons/%s.png",
			kToolIcons[i]);
		gtk_button_set_image(GTK_BUTTON(button),
			gtk_image_new_from_resource(path));
		g_free(path);
		gtk_widget_set_tooltip_text(button, _(kToolLabels[i]));
		g_object_set_data(G_OBJECT(button), "tool-id", GINT_TO_POINTER(i));
		g_signal_connect(button, "toggled", G_CALLBACK(
			+[](GtkToggleButton* button, gpointer self) {
				ToolBox* box = (ToolBox*)self;
				if (box->fUpdating
					|| !gtk_toggle_button_get_active(button))
					return;
				int tool = GPOINTER_TO_INT(g_object_get_data(
					G_OBJECT(button), "tool-id"));
				App::SetTool((tool_id)tool);
			}), this);
		gtk_grid_attach(GTK_GRID(fWidget), button, i % 2, i / 2, 1, 1);
		fButtons[i] = button;
	}

	int32 row = (TOOL_COUNT + 1) / 2;
	gtk_grid_attach(GTK_GRID(fWidget),
		gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), 0, row++, 2, 1);

	fSwatches[0] = MakeSwatch(this, 0);
	fSwatches[1] = MakeSwatch(this, 1);
	gtk_grid_attach(GTK_GRID(fWidget), fSwatches[0], 0, row, 1, 1);
	gtk_grid_attach(GTK_GRID(fWidget), fSwatches[1], 1, row, 1, 1);
	row++;

	// Upright, with its buttons above and below the number: side by side
	// they make the spin button wider than the two columns of tools, and
	// the grid then stretches every tool button to match.
	fPenSpin = gtk_spin_button_new_with_range(1, kMaxPenSize, 1);
	gtk_orientable_set_orientation(GTK_ORIENTABLE(fPenSpin),
		GTK_ORIENTATION_VERTICAL);
	gtk_entry_set_width_chars(GTK_ENTRY(fPenSpin), 2);
	gtk_entry_set_alignment(GTK_ENTRY(fPenSpin), 0.5);
	gtk_widget_set_halign(fPenSpin, GTK_ALIGN_CENTER);
	gtk_widget_set_tooltip_text(fPenSpin, _("Pen size"));
	g_signal_connect(fPenSpin, "value-changed", G_CALLBACK(
		+[](GtkSpinButton* spin, gpointer self) {
			ToolBox* box = (ToolBox*)self;
			if (box->fUpdating)
				return;
			App::SetPenSize((int32)gtk_spin_button_get_value(spin));
		}), this);
	gtk_grid_attach(GTK_GRID(fWidget), fPenSpin, 0, row, 2, 1);

	Update();
}


ToolBox::~ToolBox()
{
}


int32
ToolBox::PenSize() const
{
	return (int32)gtk_spin_button_get_value(GTK_SPIN_BUTTON(fPenSpin));
}


void
ToolBox::Update()
{
	fUpdating = true;
	tool_id tool = gSettings->Tool();
	for (int i = 0; i < TOOL_COUNT; i++) {
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fButtons[i]),
			i == tool);
	}
	gtk_widget_queue_draw(fSwatches[0]);
	gtk_widget_queue_draw(fSwatches[1]);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(fPenSpin),
		gSettings->PenSize());
	fUpdating = false;
}

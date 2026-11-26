/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "ToolBox.h"

#include <glib/gi18n.h>

#include "App.h"
#include "GtkCompat.h"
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


// A press of any button on a drawing area, with the button that was used.
static void PressPaletteSwatch(GtkGesture* gesture, guint button,
	bool control, gpointer data);

static void
AddPaletteClick(GtkWidget* swatch)
{
	g_object_set_data(G_OBJECT(swatch), "has-click", GINT_TO_POINTER(1));
	GtkGesture* click = gtk_gesture_click_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), 0);
	g_signal_connect(click, "pressed", G_CALLBACK(
		+[](GtkGesture* gesture, int, double, double, gpointer) {
			guint button = gtk_gesture_single_get_current_button(
				GTK_GESTURE_SINGLE(gesture));
			GdkModifierType state = (GdkModifierType)0;
			GdkEvent* event = gtk_event_controller_get_current_event(
				GTK_EVENT_CONTROLLER(gesture));
			if (event != NULL)
				state = gdk_event_get_modifier_state(event);
			PressPaletteSwatch(gesture, button,
				(state & GDK_CONTROL_MASK) != 0, NULL);
		}), NULL);
	gtk_widget_add_controller(swatch, GTK_EVENT_CONTROLLER(click));
}


static void
DrawPaletteSwatch(GtkDrawingArea*, cairo_t* context, int width, int,
	gpointer data)
{
	GtkWidget* widget = GTK_WIDGET(data);
	int index = GPOINTER_TO_INT(g_object_get_data(
		G_OBJECT(widget), "palette-index"));
	if (index < 0 || index >= (int)(sizeof(kPalette) / sizeof(kPalette[0])))
		return;
	int size = width;
	if (size <= 0)
		return;

	cairo_set_line_width(context, 1);
	cairo_set_source_rgb(context, 0, 0, 0);
	cairo_rectangle(context, 0.5, 0.5, size - 1, size - 1);
	cairo_stroke(context);

	GdkRGBA gdk = ToGdkColor(kPalette[index]);
	gdk_cairo_set_source_rgba(context, &gdk);
	cairo_rectangle(context, 2, 2, size - 4, size - 4);
	cairo_fill(context);
}


static void
PressPaletteSwatch(GtkGesture* gesture, guint button, bool control,
	gpointer)
{
	GtkWidget* widget = gtk_event_controller_get_widget(
		GTK_EVENT_CONTROLLER(gesture));
	int index = GPOINTER_TO_INT(g_object_get_data(
		G_OBJECT(widget), "palette-index"));
	bool secondary = button == GDK_BUTTON_SECONDARY
		|| (button == GDK_BUTTON_PRIMARY && control);
	PaletteBar* palette = (PaletteBar*)g_object_get_data(
		G_OBJECT(widget), "palette-owner");
	if (palette != NULL)
		palette->Choose(index, secondary);
}


PaletteBar::PaletteBar()
	:
	fWidget(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12))
{
	SetMargin(fWidget, 6);
	for (int i = 0; i < (int)(sizeof(kPalette) / sizeof(kPalette[0])); i++) {
		GtkWidget* swatch = gtk_drawing_area_new();
		gtk_widget_set_size_request(swatch, kPaletteSize, kPaletteSize);
		g_object_set_data(G_OBJECT(swatch), "palette-index",
			GINT_TO_POINTER(i));
		g_object_set_data(G_OBJECT(swatch), "palette-owner", this);
		gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(swatch),
			DrawPaletteSwatch, swatch, NULL);
		AddPaletteClick(swatch);
		gtk_widget_set_tooltip_text(swatch,
			_("Click: primary colour\nRight-click: secondary colour"));
		gtk_box_append(GTK_BOX(fWidget), swatch);
	}
	GtkWidget* glue = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_hexpand(glue, TRUE);
	gtk_box_append(GTK_BOX(fWidget), glue);
}


void
PaletteBar::Choose(int index, bool secondary)
{
	if (index < 0 || index >= (int)(sizeof(kPalette) / sizeof(kPalette[0])))
		return;
	App::SetColor(secondary ? 1 : 0, kPalette[index]);
}


static void
DrawSwatch(GtkDrawingArea*, cairo_t* context, int width, int height,
	gpointer data)
{
	GtkWidget* widget = GTK_WIDGET(data);
	int which = GPOINTER_TO_INT(g_object_get_data(
		G_OBJECT(widget), "swatch-which"));
	rgb_color color = which == 0
		? gSettings->PrimaryColor() : gSettings->SecondaryColor();
	if (width <= 6 || height <= 6)
		return;

	cairo_set_line_width(context, 1);
	cairo_set_source_rgb(context, 0, 0, 0);
	cairo_rectangle(context, 0.5, 0.5, width - 1, height - 1);
	cairo_stroke(context);

	GdkRGBA gdk = ToGdkColor(color);
	gdk_cairo_set_source_rgba(context, &gdk);
	cairo_rectangle(context, 3, 3, width - 6, height - 6);
	cairo_fill(context);
}


static void
PressSwatch(GtkGesture* gesture, guint button, bool, gpointer data)
{
	GtkWidget* widget = gtk_event_controller_get_widget(
		GTK_EVENT_CONTROLLER(gesture));
	ToolBox* box = (ToolBox*)data;
	int which = GPOINTER_TO_INT(g_object_get_data(
		G_OBJECT(widget), "swatch-which"));
	if ((button != 1 && button != 3) || box == NULL)
		return;

	const char* title = which == 0
		? _("Primary colour") : _("Secondary colour");
	GtkWidget* dialog = gtk_color_chooser_dialog_new(title, NULL);
	gtk_color_chooser_set_use_alpha(GTK_COLOR_CHOOSER(dialog), FALSE);
	GdkRGBA current = ToGdkColor(which == 0
		? gSettings->PrimaryColor() : gSettings->SecondaryColor());
	gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(dialog), &current);

	if (RunDialog(dialog) == GTK_RESPONSE_OK) {
		gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(dialog), &current);
		App::SetColor(which, FromGdkColor(current));
	}
	DestroyWidget(dialog);
}


static GtkWidget*
MakeSwatch(ToolBox* box, int which)
{
	GtkWidget* swatch = gtk_drawing_area_new();
	gtk_widget_set_size_request(swatch, kSwatchSize, kSwatchSize);
	g_object_set_data(G_OBJECT(swatch), "swatch-which",
		GINT_TO_POINTER(which));
	g_object_set_data(G_OBJECT(swatch), "has-click", GINT_TO_POINTER(1));
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(swatch), DrawSwatch,
		swatch, NULL);
	{
		GtkGesture* click = gtk_gesture_click_new();
		gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), 0);
		g_signal_connect(click, "pressed", G_CALLBACK(
			+[](GtkGesture* gesture, int, double, double, gpointer data) {
				guint button = gtk_gesture_single_get_current_button(
					GTK_GESTURE_SINGLE(gesture));
				GdkModifierType state = (GdkModifierType)0;
				GdkEvent* event = gtk_event_controller_get_current_event(
					GTK_EVENT_CONTROLLER(gesture));
				if (event != NULL)
					state = gdk_event_get_modifier_state(event);
				PressSwatch(gesture, button,
					(state & GDK_CONTROL_MASK) != 0, data);
			}), box);
		gtk_widget_add_controller(swatch, GTK_EVENT_CONTROLLER(click));
	}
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
	SetMargin(fWidget, 5);

	for (int i = 0; i < TOOL_COUNT; i++) {
		GtkWidget* button = gtk_toggle_button_new();
		gtk_widget_set_size_request(button, kSwatchSize, kSwatchSize);
		gchar* path = g_strdup_printf("/org/easypaint/icons/%s.png",
			kToolIcons[i]);
		gtk_button_set_child(GTK_BUTTON(button),
			gtk_image_new_from_resource(path));
		g_free(path);
		gtk_widget_set_tooltip_text(button, _(kToolLabels[i]));
		g_object_set_data(G_OBJECT(button), "tool-id", GINT_TO_POINTER(i));
		g_signal_connect(button, "toggled", G_CALLBACK(
			+[](GtkToggleButton* button, gpointer self) {
				ToolBox* box = (ToolBox*)self;
				if (box->fUpdating)
					return;
				if (!gtk_toggle_button_get_active(button)) {
					// A tool stays chosen: clicking it again must not
					// leave no tool pressed.
					box->fUpdating = true;
					gtk_toggle_button_set_active(button, TRUE);
					box->fUpdating = false;
					return;
				}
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
	gtk_editable_set_width_chars(GTK_EDITABLE(fPenSpin), 2);
	gtk_editable_set_alignment(GTK_EDITABLE(fPenSpin), 0.5);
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

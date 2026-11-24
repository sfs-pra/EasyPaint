/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "MainWindow.h"

#include <glib/gi18n.h>

#include <dlfcn.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "App.h"
#include "CanvasView.h"
#include "EffectDialog.h"
#include "ImageIO.h"
#include "Settings.h"
#include "SettingsDialog.h"
#include "SizeDialog.h"
#include "TextWindow.h"
#include "ToolBox.h"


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

static const struct {
	const char*	label;
	effect_id	effect;
} kEffects[] = {
	{ N_("Gray"), EFFECT_GRAY },
	{ N_("Negative"), EFFECT_NEGATIVE },
	{ N_("Binarization"), EFFECT_BINARIZATION },
	{ N_("Gaussian blur…"), EFFECT_GAUSSIAN_BLUR },
	{ N_("Gamma"), EFFECT_GAMMA },
	{ N_("Sharpen…"), EFFECT_SHARPEN },
	{ N_("Custom…"), EFFECT_CUSTOM }
};

static const struct {
	const char*	label;
	float		zoom;
} kZooms[] = {
	{ "25%", 0.25f },
	{ "50%", 0.5f },
	{ "100%", 1.0f },
	{ "200%", 2.0f },
	{ "400%", 4.0f },
	{ "800%", 8.0f },
	{ "1600%", 16.0f }
};

// The next Open and Save as start in the folder of this file.
static void
RememberFolder(const char* path)
{
	gchar* folder = g_path_get_dirname(path);
	gSettings->SetLastFolder(folder);
	g_free(folder);
}

static GtkPageSetup* sPageSetup = NULL;
static GtkPrintSettings* sPrintSettings = NULL;


// GTK's CUPS print backend needs libcups, which is optional. Without it
// GTK prints a warning each time a print dialog opens and offers only
// printing to a file or through lpr anyway; ask for just those then.
static void
UsablePrintBackends()
{
	static bool sChecked = false;
	if (sChecked)
		return;
	sChecked = true;
	void* cups = dlopen("libcups.so.2", RTLD_LAZY | RTLD_LOCAL);
	if (cups != NULL) {
		dlclose(cups);
		return;
	}
	g_object_set(gtk_settings_get_default(), "gtk-print-backends",
		"file,lpr", NULL);
}


namespace {

void
DrawPage(GtkPrintOperation*, GtkPrintContext* context, gint, gpointer data)
{
	Bitmap* image = (Bitmap*)data;
	cairo_t* context_cr = gtk_print_context_get_cairo_context(context);
	double width = gtk_print_context_get_width(context);
	double height = gtk_print_context_get_height(context);
	double scale = std::min(1.0, std::min(width / image->Width(),
		height / image->Height()));
	double imageWidth = image->Width() * scale;
	double imageHeight = image->Height() * scale;
	double x = (width - imageWidth) / 2;
	double y = (height - imageHeight) / 2;

	cairo_save(context_cr);
	cairo_translate(context_cr, x, y);
	cairo_scale(context_cr, scale, scale);
	cairo_set_source_surface(context_cr, image->Surface(), 0, 0);
	cairo_paint(context_cr);
	cairo_restore(context_cr);
}


// The theme's standard icons for the menu items that have one, by the
// item's English name.
const struct {
	const char*	name;
	const char*	icon;
} kMenuIcons[] = {
	{ "New…", "document-new" },
	{ "Open…", "document-open" },
	{ "Recent files", "document-open-recent" },
	{ "Save", "document-save" },
	{ "Save as…", "document-save-as" },
	{ "Page setup…", "document-page-setup" },
	{ "Print…", "document-print" },
	{ "Close", "window-close" },
	{ "Quit", "application-exit" },
	{ "Undo", "edit-undo" },
	{ "Redo", "edit-redo" },
	{ "Cut", "edit-cut" },
	{ "Copy", "edit-copy" },
	{ "Paste", "edit-paste" },
	{ "Delete", "edit-delete" },
	{ "Select all", "edit-select-all" },
	{ "Settings…", "preferences-system" },
	{ "Rotate clockwise", "object-rotate-right" },
	{ "Rotate counter-clockwise", "object-rotate-left" },
	{ "Zoom in", "zoom-in" },
	{ "Zoom out", "zoom-out" },
	{ "Fit to window", "zoom-fit-best" },
	{ "100%", "zoom-original" },
	{ "About EasyPaint…", "help-about" }
};


// A menu item with the icon for name, or an empty space as wide as an
// icon, so the labels of a menu line up. GtkImageMenuItem would do this,
// but it is deprecated.
GtkWidget*
NewMenuItem(const char* label, const char* name)
{
	const char* iconName = NULL;
	for (const auto& entry : kMenuIcons) {
		if (strcmp(entry.name, name) == 0)
			iconName = entry.icon;
	}
	GtkWidget* icon;
	if (iconName != NULL)
		icon = gtk_image_new_from_icon_name(iconName, GTK_ICON_SIZE_MENU);
	else {
		icon = gtk_image_new();
		int width, height;
		gtk_icon_size_lookup(GTK_ICON_SIZE_MENU, &width, &height);
		gtk_widget_set_size_request(icon, width, height);
	}

	GtkWidget* item = gtk_menu_item_new();
	GtkWidget* text = gtk_accel_label_new(label);
	gtk_label_set_xalign(GTK_LABEL(text), 0);
	// Shows the item's shortcut, as gtk_menu_item_new_with_label() does.
	gtk_accel_label_set_accel_widget(GTK_ACCEL_LABEL(text), item);
	GtkWidget* box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_pack_start(GTK_BOX(box), icon, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), text, TRUE, TRUE, 0);
	gtk_container_add(GTK_CONTAINER(item), box);
	return item;
}


GtkWidget*
AddItem(GtkWidget* menu, const char* label, const char* name,
	GCallback callback, gpointer data,
	std::map<std::string, GtkWidget*>& items, GtkAccelGroup* group,
	guint accelKey = 0, GdkModifierType mods = (GdkModifierType)0)
{
	// A menu keeps room for check marks and icons left of every item; the
	// icon is in the item itself here, so that room would show as a gap.
	gtk_menu_set_reserve_toggle_size(GTK_MENU(menu), FALSE);
	GtkWidget* item = NewMenuItem(label, name);
	g_object_set_data(G_OBJECT(item), "menu-name", (gpointer)name);
	g_signal_connect(item, "activate", callback, data);
	if (group != NULL && accelKey != 0) {
		gtk_widget_add_accelerator(item, "activate", group, accelKey,
			mods, GTK_ACCEL_VISIBLE);
	}
	gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
	items[name] = item;
	return item;
}


GtkWidget*
AddToolItem(GtkWidget* menu, const char* label, const char* name, int tool,
	GSList** group, GCallback callback, gpointer data,
	std::map<std::string, GtkWidget*>& items, GtkAccelGroup* accelGroup)
{
	GtkWidget* item = gtk_radio_menu_item_new_with_label(*group, label);
	*group = gtk_radio_menu_item_get_group(GTK_RADIO_MENU_ITEM(item));
	g_object_set_data(G_OBJECT(item), "menu-name", (gpointer)name);
	g_object_set_data(G_OBJECT(item), "tool-id", GINT_TO_POINTER(tool));
	g_signal_connect(item, "toggled", callback, data);

	guint key = tool < 9 ? GDK_KEY_1 + tool : tool == 9 ? GDK_KEY_0 : 0;
	if (key != 0) {
		gtk_widget_add_accelerator(item, "activate", accelGroup, key,
			GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
	}
	gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
	items[name] = item;
	return item;
}


void
AddSeparator(GtkWidget* menu)
{
	gtk_menu_shell_append(GTK_MENU_SHELL(menu),
		gtk_separator_menu_item_new());
}

gboolean
DrawStatusSwatch(GtkWidget* widget, cairo_t* context, gpointer data)
{
	(void)data;
	uint32 pixel = GPOINTER_TO_UINT(g_object_get_data(
		G_OBJECT(widget), "picked-color"));
	int size = gtk_widget_get_allocated_width(widget);
	if (size <= 0)
		return FALSE;

	cairo_set_line_width(context, 1);
	cairo_set_source_rgb(context, 0, 0, 0);
	cairo_rectangle(context, 0.5, 0.5, size - 1, size - 1);
	cairo_stroke(context);

	GdkRGBA color;
	color.red = ImageOps::Red(pixel) / 255.0;
	color.green = ImageOps::Green(pixel) / 255.0;
	color.blue = ImageOps::Blue(pixel) / 255.0;
	color.alpha = 1.0;
	gdk_cairo_set_source_rgba(context, &color);
	cairo_rectangle(context, 2, 2, size - 4, size - 4);
	cairo_fill(context);
	return FALSE;
}

}	// anonymous namespace


MainWindow::MainWindow(GtkApplication* application, Bitmap* image,
	const char* path)
	:
	fTextWindow(NULL),
	fAutoSaveSource(0),
	fPath(path != NULL ? path : ""),
	fTool(gSettings->Tool())
{
	fUpdating = false;
	fColorSwatch = NULL;
	fRgbLabel = NULL;
	fHasPointerColor = false;
	fWindow = gtk_application_window_new(application);
	gtk_window_set_default_size(GTK_WINDOW(fWindow),
		gSettings->WindowWidth(), gSettings->WindowHeight());
	fAccelGroup = gtk_accel_group_new();
	gtk_window_add_accel_group(GTK_WINDOW(fWindow), fAccelGroup);

	fCanvas = new CanvasView(image);
	fCanvas->OnChanged = [this]() {
		_UpdateTitle();
		_UpdateStatus();
		_UpdateMenus();
	};
	fCanvas->OnPointer = [this](bool inside, Point where, bool hasColor,
		rgb_color color) {
		gchar* text = inside
			? g_strdup_printf("%d,%d", (int)where.x, (int)where.y)
			: g_strdup("");
		gtk_label_set_text(GTK_LABEL(fPositionLabel), text);
		g_free(text);
		// While a selection is dragged out, its size follows the pointer.
		_UpdateSelectionStatus();

		fHasPointerColor = inside && hasColor;
		if (fHasPointerColor) {
			gchar* rgb = g_strdup_printf("RGB: %d, %d, %d", color.red,
				color.green, color.blue);
			gtk_label_set_text(GTK_LABEL(fRgbLabel), rgb);
			g_free(rgb);
			g_object_set_data(G_OBJECT(fColorSwatch), "picked-color",
				GUINT_TO_POINTER(ImageOps::MakePixel(color.red,
					color.green, color.blue, color.alpha)));
			gtk_widget_queue_draw(fColorSwatch);
			gtk_widget_show(fColorSwatch);
			gtk_widget_show(fRgbLabel);
		} else {
			gtk_widget_hide(fColorSwatch);
			gtk_widget_hide(fRgbLabel);
		}
	};
	fCanvas->OnSelectionMenu = [this]() {
		_SelectionMenu();
	};
	fCanvas->OnOpenTextWindow = [this](const char* text) {
		if (fTextWindow == NULL) {
			fTextWindow = new TextWindow(fCanvas, text,
				GTK_WINDOW(fWindow));
			gtk_widget_show_all(fTextWindow->Window());
		}
	};
	fCanvas->OnCloseTextWindow = [this]() {
		delete fTextWindow;
		fTextWindow = NULL;
	};

	GtkWidget* rows = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_pack_start(GTK_BOX(rows), _BuildMenuBar(), FALSE, FALSE, 0);

	fToolBox = new ToolBox();
	fPalette = new PaletteBar();
	fScroller = gtk_scrolled_window_new(NULL, NULL);
	gtk_widget_set_size_request(fScroller, 200, 150);
	gtk_container_add(GTK_CONTAINER(fScroller), fCanvas->Widget());

	GtkWidget* work = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_box_pack_start(GTK_BOX(work), fToolBox->Widget(), FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(work),
		gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(work), fScroller, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(rows), work, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(rows), fPalette->Widget(), FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(rows), _BuildStatusBar(), FALSE, FALSE, 0);
	gtk_container_add(GTK_CONTAINER(fWindow), rows);

	g_signal_connect(fWindow, "delete-event", G_CALLBACK(
		+[](GtkWidget*, GdkEvent*, gpointer self) -> gboolean {
			return !((MainWindow*)self)->RequestClose();
		}), this);
	gtk_drag_dest_set(fWindow, GTK_DEST_DEFAULT_ALL, NULL, 0,
		GDK_ACTION_COPY);
	gtk_drag_dest_add_uri_targets(fWindow);
	g_signal_connect(fWindow, "drag-data-received", G_CALLBACK(
		+[](GtkWidget*, GdkDragContext*, gint, gint,
			GtkSelectionData* data, guint, guint, gpointer) {
			gchar** uris = gtk_selection_data_get_uris(data);
			if (uris == NULL)
				return;
			for (gchar** uri = uris; *uri != NULL; uri++) {
				gchar* path = g_filename_from_uri(*uri, NULL, NULL);
				if (path != NULL) {
					App::OpenFile(path);
					g_free(path);
				}
			}
			g_strfreev(uris);
		}), NULL);
	// The window is gone: so are we.
	g_signal_connect(fWindow, "destroy", G_CALLBACK(
		+[](GtkWidget*, gpointer self) {
			delete (MainWindow*)self;
		}), this);

	// A picture bigger than the window opens fitted into it; how big the
	// window is, it only knows once it is laid out.
	g_signal_connect(fScroller, "size-allocate", G_CALLBACK(
		+[](GtkWidget* scroller, GdkRectangle*, gpointer self) {
			MainWindow* window = (MainWindow*)self;
			g_signal_handlers_disconnect_by_data(scroller, self);
			if (!window->fCanvas->FitsAtFullSize())
				window->fCanvas->ZoomToFit();
		}), this);
	_UpdateTitle();
	_UpdateStatus();
	_UpdateMenus();
	UpdateState();
	_StartAutoSave();
	gtk_widget_show_all(fWindow);
	if (!fHasPointerColor) {
		gtk_widget_hide(fColorSwatch);
		gtk_widget_hide(fRgbLabel);
	}
	gtk_widget_grab_focus(fCanvas->Widget());
}


MainWindow::~MainWindow()
{
	if (fAutoSaveSource != 0)
		g_source_remove(fAutoSaveSource);
	App::WindowClosed(this);
	delete fTextWindow;
	delete fPalette;
	delete fToolBox;
	delete fCanvas;
}


bool
MainWindow::ActivateMenu(const char* label)
{
	std::map<std::string, GtkWidget*>::iterator it = fMenuItems.find(label);
	if (it == fMenuItems.end()
		|| !gtk_widget_get_sensitive(it->second))
		return false;
	gtk_menu_item_activate(GTK_MENU_ITEM(it->second));
	return true;
}


bool
MainWindow::MenuItemActive(const char* label) const
{
	std::map<std::string, GtkWidget*>::const_iterator it
		= fMenuItems.find(label);
	if (it == fMenuItems.end()
		|| !GTK_IS_CHECK_MENU_ITEM(it->second))
		return false;
	return gtk_check_menu_item_get_active(GTK_CHECK_MENU_ITEM(it->second));
}


bool
MainWindow::MenuItemSensitive(const char* label) const
{
	std::map<std::string, GtkWidget*>::const_iterator it
		= fMenuItems.find(label);
	return it != fMenuItems.end()
		&& gtk_widget_get_sensitive(it->second);
}


void
MainWindow::UpdateState()
{
	tool_id tool = gSettings->Tool();
	if (tool != fTool) {
		fTool = tool;
		fCanvas->ToolChanged();
	} else
		fCanvas->UpdateCursor();

	fUpdating = true;
	for (int i = 0; i < TOOL_COUNT; i++) {
		gtk_check_menu_item_set_active(
			GTK_CHECK_MENU_ITEM(fToolItems[i]), i == tool);
	}
	fUpdating = false;
	fToolBox->Update();
}


void
MainWindow::SettingsChanged()
{
	if (fAutoSaveSource != 0) {
		g_source_remove(fAutoSaveSource);
		fAutoSaveSource = 0;
	}
	_StartAutoSave();
}


void
MainWindow::_StartAutoSave()
{
	if (gSettings->AutoSave()) {
		fAutoSaveSource = g_timeout_add_seconds(
			gSettings->AutoSaveInterval(), _AutoSaveTimeout, this);
	}
}


gboolean
MainWindow::_AutoSaveTimeout(gpointer data)
{
	MainWindow* window = (MainWindow*)data;
	// A JPEG would lose a little more quality at every autosave.
	if (gSettings->AutoSave() && !window->fPath.empty()
		&& !ImageIO::IsLossy(window->fPath.c_str())
		&& window->fCanvas->IsModified() && !window->fCanvas->IsBusy()) {
		window->SaveTo(window->fPath.c_str(), true);
	}
	return TRUE;
}


GtkWidget*
MainWindow::_BuildMenuBar()
{
	GCallback activate = G_CALLBACK(+[](GtkMenuItem* item, gpointer self) {
		const char* name = (const char*)g_object_get_data(
			G_OBJECT(item), "menu-name");
		if (name != NULL)
			((MainWindow*)self)->_Activate(name);
	});
	GCallback toolToggled = G_CALLBACK(+[](GtkMenuItem* item, gpointer self) {
		MainWindow* window = (MainWindow*)self;
		if (window->fUpdating
			|| !gtk_check_menu_item_get_active(GTK_CHECK_MENU_ITEM(item)))
			return;
		int tool = GPOINTER_TO_INT(g_object_get_data(
			G_OBJECT(item), "tool-id"));
		App::SetTool((tool_id)tool);
	});

	GtkWidget* bar = gtk_menu_bar_new();

	GtkWidget* menu = gtk_menu_new();
	GtkWidget* item = gtk_menu_item_new_with_label(_("File"));
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), menu);
	gtk_menu_shell_append(GTK_MENU_SHELL(bar), item);

	AddItem(menu, _("New…"), "New…", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_n, GDK_CONTROL_MASK);
	AddItem(menu, _("Open…"), "Open…", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_o, GDK_CONTROL_MASK);
	_AddRecentMenu(menu);
	AddSeparator(menu);
	AddItem(menu, _("Save"), "Save", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_s, GDK_CONTROL_MASK);
	AddItem(menu, _("Save as…"), "Save as…", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_s,
		(GdkModifierType)(GDK_CONTROL_MASK | GDK_SHIFT_MASK));
	AddSeparator(menu);
	AddItem(menu, _("Page setup…"), "Page setup…", activate, this,
		fMenuItems, fAccelGroup);
	AddItem(menu, _("Print…"), "Print…", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_p, GDK_CONTROL_MASK);
	AddSeparator(menu);
	AddItem(menu, _("Close"), "Close", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_w, GDK_CONTROL_MASK);
	AddItem(menu, _("Quit"), "Quit", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_q, GDK_CONTROL_MASK);

	menu = gtk_menu_new();
	item = gtk_menu_item_new_with_label(_("Edit"));
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), menu);
	gtk_menu_shell_append(GTK_MENU_SHELL(bar), item);

	AddItem(menu, _("Undo"), "Undo", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_z, GDK_CONTROL_MASK);
	AddItem(menu, _("Redo"), "Redo", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_z,
		(GdkModifierType)(GDK_CONTROL_MASK | GDK_SHIFT_MASK));
	AddSeparator(menu);
	AddItem(menu, _("Cut"), "Cut", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_x, GDK_CONTROL_MASK);
	AddItem(menu, _("Copy"), "Copy", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_c, GDK_CONTROL_MASK);
	AddItem(menu, _("Paste"), "Paste", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_v, GDK_CONTROL_MASK);
	AddItem(menu, _("Delete"), "Delete", activate, this, fMenuItems,
		fAccelGroup);
	AddItem(menu, _("Select all"), "Select all", activate, this,
		fMenuItems, fAccelGroup, GDK_KEY_a, GDK_CONTROL_MASK);
	AddSeparator(menu);
	AddItem(menu, _("Settings…"), "Settings…", activate, this, fMenuItems,
		fAccelGroup, GDK_KEY_comma, GDK_CONTROL_MASK);

	menu = gtk_menu_new();
	item = gtk_menu_item_new_with_label(_("Tools"));
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), menu);
	gtk_menu_shell_append(GTK_MENU_SHELL(bar), item);

	GSList* group = NULL;
	for (int i = 0; i < TOOL_COUNT; i++) {
		fToolItems[i] = AddToolItem(menu, _(kToolLabels[i]), kToolLabels[i],
			i, &group, toolToggled, this, fMenuItems, fAccelGroup);
	}

	menu = gtk_menu_new();
	item = gtk_menu_item_new_with_label(_("Effects"));
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), menu);
	gtk_menu_shell_append(GTK_MENU_SHELL(bar), item);

	for (const auto& effect : kEffects) {
		AddItem(menu, _(effect.label), effect.label, activate, this,
			fMenuItems, fAccelGroup);
	}

	menu = gtk_menu_new();
	item = gtk_menu_item_new_with_label(_("Image"));
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), menu);
	gtk_menu_shell_append(GTK_MENU_SHELL(bar), item);

	AddItem(menu, _("Image size…"), "Image size…", activate, this,
		fMenuItems, fAccelGroup);
	AddItem(menu, _("Canvas size…"), "Canvas size…", activate, this,
		fMenuItems, fAccelGroup);
	AddSeparator(menu);
	AddItem(menu, _("Rotate clockwise"), "Rotate clockwise", activate,
		this, fMenuItems, fAccelGroup, GDK_KEY_r, GDK_CONTROL_MASK);
	AddItem(menu, _("Rotate counter-clockwise"),
		"Rotate counter-clockwise", activate, this, fMenuItems, fAccelGroup,
		GDK_KEY_r, (GdkModifierType)(GDK_CONTROL_MASK | GDK_SHIFT_MASK));

	menu = gtk_menu_new();
	item = gtk_menu_item_new_with_label(_("View"));
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), menu);
	gtk_menu_shell_append(GTK_MENU_SHELL(bar), item);

	GtkWidget* zoomIn = AddItem(menu, _("Zoom in"), "Zoom in", activate,
		this, fMenuItems, fAccelGroup, GDK_KEY_plus, GDK_CONTROL_MASK);
	gtk_widget_add_accelerator(zoomIn, "activate", fAccelGroup,
		GDK_KEY_equal, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
	gtk_widget_add_accelerator(zoomIn, "activate", fAccelGroup,
		GDK_KEY_KP_Add, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
	GtkWidget* zoomOut = AddItem(menu, _("Zoom out"), "Zoom out", activate,
		this, fMenuItems, fAccelGroup, GDK_KEY_minus, GDK_CONTROL_MASK);
	gtk_widget_add_accelerator(zoomOut, "activate", fAccelGroup,
		GDK_KEY_KP_Subtract, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
	AddItem(menu, _("Fit to window"), "Fit to window", activate, this,
		fMenuItems, fAccelGroup, GDK_KEY_f,
		(GdkModifierType)(GDK_CONTROL_MASK | GDK_SHIFT_MASK));
	AddSeparator(menu);
	for (const auto& zoom : kZooms) {
		AddItem(menu, zoom.label, zoom.label, activate, this, fMenuItems,
			fAccelGroup);
	}

	menu = gtk_menu_new();
	item = gtk_menu_item_new_with_label(_("Help"));
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), menu);
	gtk_menu_shell_append(GTK_MENU_SHELL(bar), item);
	AddItem(menu, _("About EasyPaint…"), "About EasyPaint…", activate,
		this, fMenuItems, fAccelGroup);

	return bar;
}


// File > Recent files: the images on the desktop's list of recent files,
// newest first, which GTK keeps for every program.
void
MainWindow::_AddRecentMenu(GtkWidget* fileMenu)
{
	GtkWidget* recent = gtk_recent_chooser_menu_new();
	GtkRecentChooser* chooser = GTK_RECENT_CHOOSER(recent);
	GtkRecentFilter* filter = gtk_recent_filter_new();
	gtk_recent_filter_add_pixbuf_formats(filter);
	gtk_recent_filter_add_mime_type(filter, "image/webp");
	gtk_recent_chooser_set_filter(chooser, filter);
	gtk_recent_chooser_set_local_only(chooser, TRUE);
	gtk_recent_chooser_set_sort_type(chooser, GTK_RECENT_SORT_MRU);
	gtk_recent_chooser_set_limit(chooser, 10);
	g_signal_connect(recent, "item-activated", G_CALLBACK(
		+[](GtkRecentChooser* chooser, gpointer) {
			gchar* uri = gtk_recent_chooser_get_current_uri(chooser);
			gchar* path = uri != NULL
				? g_filename_from_uri(uri, NULL, NULL) : NULL;
			if (path != NULL) {
				RememberFolder(path);
				App::OpenFile(path);
			}
			g_free(path);
			g_free(uri);
		}), NULL);

	GtkWidget* item = NewMenuItem(_("Recent files"), "Recent files");
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), recent);
	gtk_menu_shell_append(GTK_MENU_SHELL(fileMenu), item);
	fMenuItems["Recent files"] = item;
}


void
MainWindow::_Activate(const char* name)
{
	if (strcmp(name, "New…") == 0)
		_New();
	else if (strcmp(name, "Open…") == 0)
		_Open();
	else if (strcmp(name, "Save") == 0)
		_Save();
	else if (strcmp(name, "Save as…") == 0)
		_SaveAs();
	else if (strcmp(name, "Page setup…") == 0)
		_PageSetup();
	else if (strcmp(name, "Print…") == 0)
		_Print();
	else if (strcmp(name, "Close") == 0)
		RequestClose();
	else if (strcmp(name, "Quit") == 0)
		_Quit();
	else if (strcmp(name, "Undo") == 0)
		fCanvas->Undo();
	else if (strcmp(name, "Redo") == 0)
		fCanvas->Redo();
	else if (strcmp(name, "Cut") == 0)
		fCanvas->Cut();
	else if (strcmp(name, "Copy") == 0)
		fCanvas->Copy();
	else if (strcmp(name, "Paste") == 0) {
		App::SetTool(TOOL_SELECTION);
		fCanvas->Paste();
	} else if (strcmp(name, "Delete") == 0)
		fCanvas->DeleteSelection();
	else if (strcmp(name, "Select all") == 0) {
		App::SetTool(TOOL_SELECTION);
		fCanvas->SelectAll();
	} else if (strcmp(name, "Settings…") == 0)
		_Settings();
	else if (strcmp(name, "Image size…") == 0)
		_ImageSize();
	else if (strcmp(name, "Canvas size…") == 0)
		_CanvasSize();
	else if (strcmp(name, "Rotate clockwise") == 0)
		fCanvas->Rotate(true);
	else if (strcmp(name, "Rotate counter-clockwise") == 0)
		fCanvas->Rotate(false);
	else if (strcmp(name, "Zoom in") == 0)
		fCanvas->ZoomIn();
	else if (strcmp(name, "Zoom out") == 0)
		fCanvas->ZoomOut();
	else if (strcmp(name, "Fit to window") == 0)
		fCanvas->ZoomToFit();
	else if (strcmp(name, "About EasyPaint…") == 0)
		_About();
	else {
		for (int i = 0; i < TOOL_COUNT; i++) {
			if (strcmp(name, kToolLabels[i]) == 0) {
				App::SetTool((tool_id)i);
				return;
			}
		}
		for (const auto& effect : kEffects) {
			if (strcmp(name, effect.label) == 0) {
				switch (effect.effect) {
					case EFFECT_GAUSSIAN_BLUR:
					case EFFECT_SHARPEN:
					case EFFECT_CUSTOM:
						_OpenEffect(effect.effect);
						break;
					default:
						fCanvas->ApplySimpleEffect(effect.effect);
						break;
				}
				return;
			}
		}
		for (const auto& zoom : kZooms) {
			if (strcmp(name, zoom.label) == 0) {
				fCanvas->SetZoom(zoom.zoom);
				return;
			}
		}
	}
}


void
MainWindow::_New()
{
	int32 width = gSettings->BaseWidth();
	int32 height = gSettings->BaseHeight();
	if (gSettings->AskCanvasSize()) {
		ImageIO::ClipboardImageSize(width, height);
		SizeDialog dialog(SIZE_NEW_IMAGE, width, height,
			GTK_WINDOW(fWindow));
		if (gtk_dialog_run(GTK_DIALOG(dialog.Widget())) != GTK_RESPONSE_OK) {
			gtk_widget_destroy(dialog.Widget());
			return;
		}
		width = dialog.Width();
		height = dialog.Height();
		gtk_widget_destroy(dialog.Widget());
	}
	App::NewImage(width, height);
}


void
MainWindow::_Open()
{
	GtkFileChooserNative* dialog = gtk_file_chooser_native_new(
		_("EasyPaint: Open image"), GTK_WINDOW(fWindow),
		GTK_FILE_CHOOSER_ACTION_OPEN, NULL, NULL);
	gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(dialog), TRUE);
	// Where the last image came from or went to, also in an earlier run.
	if (gSettings->LastFolder()[0] != '\0') {
		gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog),
			gSettings->LastFolder());
	}
	GtkFileFilter* filter = gtk_file_filter_new();
	gtk_file_filter_set_name(filter, _("Images"));
	gtk_file_filter_add_pixbuf_formats(filter);
	// Read through libwebp when gdk-pixbuf has no WebP loader.
	gtk_file_filter_add_mime_type(filter, "image/webp");
	gtk_file_filter_add_pattern(filter, "*.webp");
	gtk_file_filter_add_pattern(filter, "*.WEBP");
	gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);

	if (gtk_native_dialog_run(GTK_NATIVE_DIALOG(dialog))
		== GTK_RESPONSE_ACCEPT) {
		GSList* files = gtk_file_chooser_get_filenames(
			GTK_FILE_CHOOSER(dialog));
		for (GSList* link = files; link != NULL; link = link->next) {
			RememberFolder((const char*)link->data);
			App::OpenFile((const char*)link->data);
			g_free(link->data);
		}
		g_slist_free(files);
	}
	g_object_unref(dialog);
}


void
MainWindow::_Save()
{
	if (fPath.empty())
		_SaveAs();
	else
		SaveTo(fPath.c_str());
}


void
MainWindow::_SaveAs()
{
	GtkWidget* dialog = NewSaveDialog(GTK_WINDOW(fWindow), fPath.c_str());
	if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
		std::string path = SaveDialogPath(dialog);
		// The dialog asked about replacing the name it was given, not one
		// the extension was added to.
		gchar* typed = gtk_file_chooser_get_filename(
			GTK_FILE_CHOOSER(dialog));
		bool renamed = typed == NULL || path != typed;
		g_free(typed);
		gtk_widget_destroy(dialog);
		if (!path.empty() && (!renamed || _ConfirmReplace(path.c_str())))
		if (!path.empty() && (!renamed || _ConfirmReplace(path.c_str()))
			&& SaveTo(path.c_str())) {
			RememberFolder(path.c_str());
		}
		return;
	}
	gtk_widget_destroy(dialog);
}


// The type in the list decides the format: choosing one changes the
// extension in the name, and the name gets that extension on saving
// whatever was typed. Not GtkFileChooserNative: the name has to follow the
// list while the dialog is open, and only the GTK dialog says when the
// list changes.
GtkWidget*
MainWindow::NewSaveDialog(GtkWindow* parent, const char* path)
{
	GtkWidget* dialog = gtk_file_chooser_dialog_new(_("EasyPaint: Save image"),
		parent, GTK_FILE_CHOOSER_ACTION_SAVE, _("Cancel"),
		GTK_RESPONSE_CANCEL, _("Save"), GTK_RESPONSE_ACCEPT, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
	GtkFileChooser* chooser = GTK_FILE_CHOOSER(dialog);
	gtk_file_chooser_set_do_overwrite_confirmation(chooser, TRUE);

	std::string name;
	if (path == NULL || path[0] == '\0') {
		name = std::string(_("Untitled image")) + ".png";
		if (gSettings->LastFolder()[0] != '\0')
			gtk_file_chooser_set_current_folder(chooser, gSettings->LastFolder());
	} else {
		gchar* folder = g_path_get_dirname(path);
		gtk_file_chooser_set_current_folder(chooser, folder);
		g_free(folder);
		gchar* base = g_path_get_basename(path);
		name = base;
		g_free(base);
	}
	int type = ImageIO::FileTypeFor(name.c_str());
	if (type < 0) {
		// Saving wrote PNG under this name; say so.
		type = 0;
		name = ImageIO::WithExtension(name.c_str(), type);
	}
	gtk_file_chooser_set_current_name(chooser, name.c_str());

	for (int i = 0; i < ImageIO::kFileTypeCount; i++) {
		const ImageIO::FileType& fileType = ImageIO::kFileTypes[i];
		GtkFileFilter* filter = gtk_file_filter_new();
		std::string label = std::string(fileType.name) + " (";
		for (int j = 0; fileType.extensions[j] != NULL; j++) {
			// Patterns match case: .png and .PNG both.
			gchar* lower = g_strconcat("*.", fileType.extensions[j], NULL);
			gchar* upper = g_ascii_strup(lower, -1);
			gtk_file_filter_add_pattern(filter, lower);
			gtk_file_filter_add_pattern(filter, upper);
			label += std::string(j > 0 ? ", " : "") + lower;
			g_free(upper);
			g_free(lower);
		}
		gtk_file_filter_set_name(filter, (label + ")").c_str());
		g_object_set_data(G_OBJECT(filter), "file-type", GINT_TO_POINTER(i));
		gtk_file_chooser_add_filter(chooser, filter);
		if (i == type)
			gtk_file_chooser_set_filter(chooser, filter);
	}

	g_signal_connect(dialog, "notify::filter", G_CALLBACK(
		+[](GObject* object, GParamSpec*, gpointer) {
			GtkFileChooser* chooser = GTK_FILE_CHOOSER(object);
			GtkFileFilter* filter = gtk_file_chooser_get_filter(chooser);
			gchar* name = gtk_file_chooser_get_current_name(chooser);
			if (filter != NULL && name != NULL && name[0] != '\0') {
				std::string renamed = ImageIO::WithExtension(name,
					GPOINTER_TO_INT(g_object_get_data(G_OBJECT(filter),
						"file-type")));
				if (renamed != name)
					gtk_file_chooser_set_current_name(chooser, renamed.c_str());
			}
			g_free(name);
		}), NULL);
	return dialog;
}


std::string
MainWindow::SaveDialogPath(GtkWidget* dialog)
{
	GtkFileChooser* chooser = GTK_FILE_CHOOSER(dialog);
	gchar* path = gtk_file_chooser_get_filename(chooser);
	if (path == NULL)
		return "";
	GtkFileFilter* filter = gtk_file_chooser_get_filter(chooser);
	int type = filter != NULL ? GPOINTER_TO_INT(g_object_get_data(
		G_OBJECT(filter), "file-type")) : 0;
	gchar* folder = g_path_get_dirname(path);
	gchar* name = g_path_get_basename(path);
	gchar* result = g_build_filename(folder,
		ImageIO::WithExtension(name, type).c_str(), NULL);
	std::string chosen = result;
	g_free(result);
	g_free(name);
	g_free(folder);
	g_free(path);
	return chosen;
}


// The dialog asked about the name typed; adding the extension can make it
// the name of another file.
bool
MainWindow::_ConfirmReplace(const char* path)
{
	if (!g_file_test(path, G_FILE_TEST_EXISTS))
		return true;
	gchar* name = g_path_get_basename(path);
	GtkWidget* alert = gtk_message_dialog_new(GTK_WINDOW(fWindow),
		GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
		_("A file named \"%s\" already exists. Replace it?"), name);
	g_free(name);
	gtk_dialog_add_button(GTK_DIALOG(alert), _("Cancel"), GTK_RESPONSE_CANCEL);
	gtk_dialog_add_button(GTK_DIALOG(alert), _("Replace"), GTK_RESPONSE_ACCEPT);
	bool replace = gtk_dialog_run(GTK_DIALOG(alert)) == GTK_RESPONSE_ACCEPT;
	gtk_widget_destroy(alert);
	return replace;
}


bool
MainWindow::SaveTo(const char* path, bool quiet)
{
	fCanvas->FinishTools();
	std::string error;
	if (!ImageIO::Save(fCanvas->Image(), path, &error)) {
		if (!quiet) {
			gchar* name = g_path_get_basename(path);
			GtkWidget* alert = gtk_message_dialog_new(GTK_WINDOW(fWindow),
				GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_OK,
				"%s", _("Error saving file"));
			gtk_message_dialog_format_secondary_text(
				GTK_MESSAGE_DIALOG(alert), _("Can't save \"%s\": %s"),
				name, error.c_str());
			g_free(name);
			gtk_dialog_run(GTK_DIALOG(alert));
			gtk_widget_destroy(alert);
		}
		return false;
	}

	fPath = path;
	App::AddRecent(path);
	fCanvas->SetModified(false);
	_UpdateTitle();
	return true;
}


bool
MainWindow::RequestClose()
{
	if (fCanvas->IsModified()) {
		gchar* name = g_path_get_basename(fPath.empty()
			? _("Untitled") : fPath.c_str());
		GtkWidget* alert = gtk_message_dialog_new(GTK_WINDOW(fWindow),
			GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_NONE,
			_("Save changes to \"%s\" before closing?"), name);
		g_free(name);
		gtk_dialog_add_button(GTK_DIALOG(alert), _("Cancel"),
			GTK_RESPONSE_CANCEL);
		gtk_dialog_add_button(GTK_DIALOG(alert), _("Don't save"),
			GTK_RESPONSE_CLOSE);
		gtk_dialog_add_button(GTK_DIALOG(alert), _("Save"),
			GTK_RESPONSE_ACCEPT);
		int response = gtk_dialog_run(GTK_DIALOG(alert));
		gtk_widget_destroy(alert);

		if (response == GTK_RESPONSE_CANCEL)
			return false;
		if (response == GTK_RESPONSE_ACCEPT) {
			if (fPath.empty())
				_SaveAs();
			else if (!SaveTo(fPath.c_str()))
				return false;
			if (fCanvas->IsModified())
				return false;
		}
	}

	if (gSettings->RestoreWindowSize()) {
		int width, height;
		gtk_window_get_size(GTK_WINDOW(fWindow), &width, &height);
		gSettings->SetWindowSize(width, height);
	}
	gtk_widget_destroy(fWindow);
	return true;
}


void
MainWindow::_PageSetup()
{
	UsablePrintBackends();
	if (sPrintSettings == NULL)
		sPrintSettings = gtk_print_settings_new();
	sPageSetup = gtk_print_run_page_setup_dialog(GTK_WINDOW(fWindow),
		sPageSetup, sPrintSettings);
}


void
MainWindow::_Print()
{
	fCanvas->FinishTools();
	UsablePrintBackends();
	GtkPrintOperation* operation = gtk_print_operation_new();
	gtk_print_operation_set_n_pages(operation, 1);
	if (sPageSetup != NULL)
		gtk_print_operation_set_default_page_setup(operation, sPageSetup);
	if (sPrintSettings != NULL)
		gtk_print_operation_set_print_settings(operation, sPrintSettings);
	g_signal_connect(operation, "draw-page", G_CALLBACK(DrawPage),
		fCanvas->Image());

	GError* error = NULL;
	gtk_print_operation_run(operation, GTK_PRINT_OPERATION_ACTION_PRINT_DIALOG,
		GTK_WINDOW(fWindow), &error);

	GtkPageSetup* page = gtk_print_operation_get_default_page_setup(
		operation);
	if (page != NULL) {
		if (sPageSetup != NULL)
			g_object_unref(sPageSetup);
		sPageSetup = (GtkPageSetup*)g_object_ref(page);
	}
	GtkPrintSettings* settings = gtk_print_operation_get_print_settings(
		operation);
	if (settings != NULL) {
		if (sPrintSettings != NULL)
			g_object_unref(sPrintSettings);
		sPrintSettings = (GtkPrintSettings*)g_object_ref(settings);
	}
	g_object_unref(operation);

	if (error != NULL) {
		GtkWidget* alert = gtk_message_dialog_new(GTK_WINDOW(fWindow),
			GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_OK,
			"%s", error->message);
		gtk_dialog_run(GTK_DIALOG(alert));
		gtk_widget_destroy(alert);
		g_error_free(error);
	}
}


void
MainWindow::_Settings()
{
	SettingsDialog dialog(GTK_WINDOW(fWindow));
	if (gtk_dialog_run(GTK_DIALOG(dialog.Widget())) == GTK_RESPONSE_OK)
		dialog.Accept();
	gtk_widget_destroy(dialog.Widget());
}


void
MainWindow::_ImageSize()
{
	fCanvas->FinishTools();
	SizeDialog dialog(SIZE_IMAGE, fCanvas->ImageWidth(),
		fCanvas->ImageHeight(), GTK_WINDOW(fWindow));
	if (gtk_dialog_run(GTK_DIALOG(dialog.Widget())) == GTK_RESPONSE_OK)
		fCanvas->ResizeImage(dialog.Width(), dialog.Height());
	gtk_widget_destroy(dialog.Widget());
}


void
MainWindow::_CanvasSize()
{
	fCanvas->FinishTools();
	SizeDialog dialog(SIZE_CANVAS, fCanvas->ImageWidth(),
		fCanvas->ImageHeight(), GTK_WINDOW(fWindow));
	if (gtk_dialog_run(GTK_DIALOG(dialog.Widget())) == GTK_RESPONSE_OK)
		fCanvas->ResizeCanvas(dialog.Width(), dialog.Height());
	gtk_widget_destroy(dialog.Widget());
}


void
MainWindow::_OpenEffect(effect_id effect)
{
	fCanvas->FinishTools();
	Bitmap* copy = ImageIO::Copy(fCanvas->Image());
	if (copy == NULL)
		return;

	EffectDialog dialog(effect, copy, GTK_WINDOW(fWindow));
	delete copy;
	int response;
	while ((response = gtk_dialog_run(GTK_DIALOG(dialog.Widget())))
		== GTK_RESPONSE_APPLY) {
		dialog.Apply();
	}
	if (response == GTK_RESPONSE_OK) {
		dialog.Apply();
		Bitmap* result = dialog.TakeResult();
		if (result != NULL)
			fCanvas->ReplaceImage(result, true);
	}
	gtk_widget_destroy(dialog.Widget());
}


void
MainWindow::_SelectionMenu()
{
	GtkWidget* menu = gtk_menu_new();
	bool selection = fCanvas->HasSelection();
	gtk_menu_set_reserve_toggle_size(GTK_MENU(menu), FALSE);
	auto add = [this, menu](const char* name, bool sensitive, int action) {
		GtkWidget* item = NewMenuItem(_(name), name);
		gtk_widget_set_sensitive(item, sensitive);
		g_object_set_data(G_OBJECT(item), "action", GINT_TO_POINTER(action));
		g_signal_connect(item, "activate", G_CALLBACK(
			+[](GtkMenuItem* item, gpointer data) {
				MainWindow* window = (MainWindow*)data;
				switch (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(item),
					"action"))) {
					case 0: window->fCanvas->Cut(); break;
					case 1: window->fCanvas->Copy(); break;
					case 2:
						App::SetTool(TOOL_SELECTION);
						window->fCanvas->Paste();
						break;
					case 3: window->fCanvas->DeleteSelection(); break;
					case 4:
						App::SetTool(TOOL_SELECTION);
						window->fCanvas->SelectAll();
						break;
				}
			}), this);
		gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
	};

	add(N_("Cut"), selection, 0);
	add(N_("Copy"), selection, 1);
	add(N_("Paste"), true, 2);
	add(N_("Delete"), selection, 3);
	gtk_menu_shell_append(GTK_MENU_SHELL(menu),
		gtk_separator_menu_item_new());
	add(N_("Select all"), true, 4);
	gtk_widget_show_all(menu);
	gtk_menu_popup_at_pointer(GTK_MENU(menu), NULL);
}


void
MainWindow::_About()
{
	const char* about = _("EasyPaint %s\n\n"
		"A simple bitmap graphics editor.\n\n"
		"Written in Qt by the EasyPaint team (2012): Nikita Grishko, "
		"Artem Stepanyuk, Denis Klimenko and Bahdan Siamionau.\n"
		"Moved to Qt 5 for Haiku by Michel Clasquin-Johnson.\n"
		"Ported to Haiku's own interface in 2026.\n\n"
		"https://github.com/Gr1N/EasyPaint\n\n"
		"Distributed under the MIT license.");
	gchar* text = g_strdup_printf(about, APP_VERSION);
	gchar* full = g_strdup_printf("%s\n\n%s", text,
		_("GTK interface added in 2026."));
	GtkWidget* alert = gtk_message_dialog_new(GTK_WINDOW(fWindow),
		GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK, "%s", full);
	gtk_window_set_title(GTK_WINDOW(alert), _("About EasyPaint"));
	gtk_dialog_run(GTK_DIALOG(alert));
	gtk_widget_destroy(alert);
	g_free(full);
	g_free(text);
}


void
MainWindow::_Quit()
{
	std::vector<MainWindow*> windows = App::Windows();
	for (MainWindow* window : windows) {
		if (!window->RequestClose())
			break;
	}
}


void
MainWindow::_SetSensitive(const char* label, bool sensitive)
{
	std::map<std::string, GtkWidget*>::iterator it = fMenuItems.find(label);
	if (it != fMenuItems.end())
		gtk_widget_set_sensitive(it->second, sensitive);
}


void
MainWindow::_UpdateMenus()
{
	_SetSensitive("Undo", fCanvas->CanUndo());
	_SetSensitive("Redo", fCanvas->CanRedo());
	_SetSensitive("Cut", fCanvas->HasSelection());
	_SetSensitive("Copy", fCanvas->HasSelection());
	_SetSensitive("Delete", fCanvas->HasSelection());
}


GtkWidget*
MainWindow::_BuildStatusBar()
{
	fSizeLabel = gtk_label_new("");
	fPositionLabel = gtk_label_new("");
	fSelectionLabel = gtk_label_new("");
	fZoomLabel = gtk_label_new("");
	// Wide enough that the labels after them don't jump about.
	gtk_label_set_width_chars(GTK_LABEL(fSizeLabel), 11);
	gtk_label_set_width_chars(GTK_LABEL(fPositionLabel), 9);
	gtk_label_set_xalign(GTK_LABEL(fSizeLabel), 0);
	gtk_label_set_xalign(GTK_LABEL(fPositionLabel), 0);

	fColorSwatch = gtk_drawing_area_new();
	gtk_widget_set_size_request(fColorSwatch, 12, 12);
	g_object_set_data(G_OBJECT(fColorSwatch), "picked-color",
		GUINT_TO_POINTER(0xffffffff));
	g_signal_connect(fColorSwatch, "draw",
		G_CALLBACK(DrawStatusSwatch), NULL);
	fRgbLabel = gtk_label_new("");

	GtkWidget* bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	g_object_set(bar, "margin", 4, NULL);
	gtk_box_pack_start(GTK_BOX(bar), fSizeLabel, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(bar), fPositionLabel, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(bar), fSelectionLabel, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(bar), fZoomLabel, FALSE, FALSE, 0);
	gtk_box_pack_end(GTK_BOX(bar), fRgbLabel, FALSE, FALSE, 0);
	gtk_box_pack_end(GTK_BOX(bar), fColorSwatch, FALSE, FALSE, 0);
	return bar;
}


void
MainWindow::_UpdateTitle()
{
	gchar* name = fPath.empty() ? g_strdup(_("Untitled"))
		: g_path_get_basename(fPath.c_str());
	// "*" in front while there are changes to save, as most editors do.
	gchar* title = g_strconcat(fCanvas->IsModified() ? "*" : "", name, NULL);
	gtk_window_set_title(GTK_WINDOW(fWindow), title);
	g_free(title);
	g_free(name);
}


void
MainWindow::_UpdateStatus()
{
	gchar* size = g_strdup_printf("%d x %d", fCanvas->ImageWidth(),
		fCanvas->ImageHeight());
	gtk_label_set_text(GTK_LABEL(fSizeLabel), size);
	g_free(size);

	// Whole percents: a fitted zoom isn't a round number.
	gchar* zoom = g_strdup_printf("%.0f%%", fCanvas->Zoom() * 100);
	gtk_label_set_text(GTK_LABEL(fZoomLabel), zoom);
	g_free(zoom);
	_UpdateSelectionStatus();
}


void
MainWindow::_UpdateSelectionStatus()
{
	Rect selection = fCanvas->SelectionRect();
	if (!selection.IsValid()) {
		gtk_label_set_text(GTK_LABEL(fSelectionLabel), "");
		return;
	}
	gchar* text = g_strdup_printf(_("Selection: %d x %d"),
		selection.IntegerWidth() + 1, selection.IntegerHeight() + 1);
	gtk_label_set_text(GTK_LABEL(fSelectionLabel), text);
	g_free(text);
}

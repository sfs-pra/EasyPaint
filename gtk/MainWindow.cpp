/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "MainWindow.h"

#include <glib/gi18n.h>

#include <dlfcn.h>
#include <string.h>
#include <time.h>

#include <algorithm>
#include <vector>

#include "App.h"
#include "CanvasView.h"
#include "EffectDialog.h"
#include "GtkCompat.h"
#include "ImageIO.h"
#include "ImageOps.h"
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


// A section of the menu, for the items between two separators: GTK 4 draws
// a separator between sections, and an item without a label is an empty row,
// not a separator. The menu holds the section.
GMenu*
AddSection(GMenu* menu)
{
	GMenu* section = g_menu_new();
	g_menu_append_section(menu, NULL, G_MENU_MODEL(section));
	g_object_unref(section);
	return section;
}


const char*
IconFor(const char* name)
{
	for (const auto& entry : kMenuIcons) {
		if (strcmp(entry.name, name) == 0)
			return entry.icon;
	}
	return NULL;
}


// The theme's icon for the item, or a transparent one as big, so the labels
// of a menu line up. The caller owns it.
GIcon*
MenuIcon(const char* name)
{
	const char* iconName = IconFor(name);
	if (iconName != NULL)
		return g_themed_icon_new(iconName);
	GFile* blank = g_file_new_for_uri(
		"resource:///org/easypaint/icons/blank.png");
	GIcon* icon = g_file_icon_new(blank);
	g_object_unref(blank);
	return icon;
}


// GTK 4 menus show an item's icon only for icon-only items: GtkModelButton
// hides the image whenever the item has a label. Show the images again. It
// hides them only when an item's icon, label or shortcut changes, which ours
// don't. GtkModelButton isn't public; if a GTK version renames it, the
// menus are just without icons, as before.
void
ShowMenuIcons(GtkWidget* widget)
{
	GType modelButton = g_type_from_name("GtkModelButton");
	bool isModelButton = modelButton != 0
		&& G_TYPE_CHECK_INSTANCE_TYPE(widget, modelButton);
	for (GtkWidget* child = gtk_widget_get_first_child(widget); child != NULL;
			child = gtk_widget_get_next_sibling(child)) {
		if (isModelButton && GTK_IS_IMAGE(child)
			&& gtk_image_get_storage_type(GTK_IMAGE(child))
				!= GTK_IMAGE_EMPTY) {
			gtk_widget_set_visible(child, TRUE);
			// The button lays its children out without a gap.
			gtk_widget_set_margin_end(child, 6);
		}
		ShowMenuIcons(child);
	}
}


// File > Recent files lists the local files the program can open, as the
// GTK 3 port's recent chooser with its pixbuf filter does.
bool
IsRecentImage(GtkRecentInfo* info)
{
	if (!gtk_recent_info_is_local(info))
		return false;
	const gchar* type = gtk_recent_info_get_mime_type(info);
	if (type == NULL)
		return false;
	if (strcmp(type, "image/webp") == 0)
		return true;
	bool found = false;
	GSList* formats = gdk_pixbuf_get_formats();
	for (GSList* link = formats; link != NULL && !found; link = link->next) {
		gchar** types = gdk_pixbuf_format_get_mime_types(
			(GdkPixbufFormat*)link->data);
		for (int i = 0; types != NULL && types[i] != NULL && !found; i++)
			found = strcmp(types[i], type) == 0;
		g_strfreev(types);
	}
	g_slist_free(formats);
	return found;
}


gint
CompareRecent(gconstpointer a, gconstpointer b)
{
	GDateTime* da = gtk_recent_info_get_modified((GtkRecentInfo*)a);
	GDateTime* db = gtk_recent_info_get_modified((GtkRecentInfo*)b);
	gint64 ta = da != NULL ? g_date_time_to_unix(da) : 0;
	gint64 tb = db != NULL ? g_date_time_to_unix(db) : 0;
	return ta < tb ? 1 : ta > tb ? -1 : 0;
}


void
DrawStatusSwatch(GtkDrawingArea*, cairo_t* context, int width, int,
	gpointer data)
{
	GtkWidget* widget = (GtkWidget*)data;
	uint32 pixel = GPOINTER_TO_UINT(g_object_get_data(
		G_OBJECT(widget), "picked-color"));
	int size = width;
	if (size <= 0)
		return;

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
}

}	// anonymous namespace


MainWindow::MainWindow(GtkApplication* application, Bitmap* image,
	const char* path)
	:
	fWindow(NULL),
	fScroller(NULL),
	fCanvas(NULL),
	fToolBox(NULL),
	fPalette(NULL),
	fTextWindow(NULL),
	fAutoSaveSource(0),
	fActions(NULL),
	fMenuModel(NULL),
	fRecentMenu(NULL),
	fMenuBar(NULL),
	fRecentCount(0),
	fRecentChangedId(0),
	fSizeLabel(NULL),
	fPositionLabel(NULL),
	fSelectionLabel(NULL),
	fZoomLabel(NULL),
	fColorSwatch(NULL),
	fRgbLabel(NULL),
	fHasPointerColor(false),
	fPath(path != NULL ? path : ""),
	fTool(gSettings->Tool())
{
	fWindow = gtk_application_window_new(application);
	gtk_window_set_default_size(GTK_WINDOW(fWindow),
		gSettings->WindowWidth(), gSettings->WindowHeight());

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
			gtk_window_present(GTK_WINDOW(fTextWindow->Window()));
		}
	};
	fCanvas->OnCloseTextWindow = [this]() {
		// The close may come from inside the text window's own signal
		// handler, which is still on the stack: let it return first.
		TextWindow* window = fTextWindow;
		fTextWindow = NULL;
		if (window != NULL) {
			g_idle_add(+[](gpointer data) -> gboolean {
				delete (TextWindow*)data;
				return G_SOURCE_REMOVE;
			}, window);
		}
	};

	GtkWidget* rows = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append(GTK_BOX(rows), _BuildMenuBar());

	fToolBox = new ToolBox();
	fPalette = new PaletteBar();
	fScroller = gtk_scrolled_window_new();
	gtk_widget_set_size_request(fScroller, 200, 150);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(fScroller),
		fCanvas->Widget());

	GtkWidget* work = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_box_append(GTK_BOX(work), fToolBox->Widget());
	gtk_box_append(GTK_BOX(work),
		gtk_separator_new(GTK_ORIENTATION_VERTICAL));
	gtk_box_append(GTK_BOX(work), fScroller);
	gtk_widget_set_hexpand(fScroller, TRUE);
	gtk_widget_set_vexpand(fScroller, TRUE);
	gtk_box_append(GTK_BOX(rows), work);
	gtk_widget_set_vexpand(work, TRUE);
	gtk_box_append(GTK_BOX(rows), fPalette->Widget());
	gtk_box_append(GTK_BOX(rows), _BuildStatusBar());
	gtk_window_set_child(GTK_WINDOW(fWindow), rows);

	g_signal_connect(fWindow, "close-request", G_CALLBACK(
		+[](GtkWindow*, gpointer self) -> gboolean {
			((MainWindow*)self)->RequestClose();
			return TRUE;
		}), this);

	GtkDropTarget* drop = gtk_drop_target_new(GDK_TYPE_FILE_LIST,
		GDK_ACTION_COPY);
	g_signal_connect(drop, "drop", G_CALLBACK(
		+[](GtkDropTarget*, const GValue* value, double, double,
			gpointer) -> gboolean {
			GdkFileList* list = (GdkFileList*)g_value_get_boxed(value);
			if (list == NULL)
				return FALSE;
			for (GSList* link = gdk_file_list_get_files(list);
				link != NULL; link = link->next) {
				gchar* path = g_file_get_path(G_FILE(link->data));
				if (path != NULL) {
					App::OpenFile(path);
					g_free(path);
				}
			}
			return TRUE;
		}), NULL);
	gtk_widget_add_controller(fWindow, GTK_EVENT_CONTROLLER(drop));

	// The window is gone: so are we.
	g_signal_connect(fWindow, "destroy", G_CALLBACK(
		+[](GtkWidget*, gpointer self) {
			delete (MainWindow*)self;
		}), this);

	// A picture bigger than the window opens fitted into it; how big the
	// window is, it only knows once it is laid out.
	// A picture bigger than the window opens fitted into it. At "map" the
	// scrolled window has its final size and the adjustments have a page
	// size; at construction or notify::width they still do not.
	g_signal_connect(fScroller, "map", G_CALLBACK(
		+[](GtkWidget* scroller, gpointer self) {
			g_signal_handlers_disconnect_by_data(scroller, self);
			// The adjustments get their page size on the same frame's
			// idle pass, after this signal.
			g_idle_add(+[](gpointer data) -> gboolean {
				MainWindow* window = (MainWindow*)data;
				if (!window->fCanvas->FitsAtFullSize())
					window->fCanvas->ZoomToFit();
				return G_SOURCE_REMOVE;
			}, self);
		}), this);
	_UpdateTitle();
	_UpdateStatus();
	_UpdateMenus();
	UpdateState();
	_StartAutoSave();
	gtk_window_present(GTK_WINDOW(fWindow));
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
	if (fRecentChangedId != 0) {
		g_signal_handler_disconnect(gtk_recent_manager_get_default(),
			fRecentChangedId);
		fRecentChangedId = 0;
	}
	App::WindowClosed(this);
	delete fTextWindow;
	delete fPalette;
	delete fToolBox;
	delete fCanvas;
	if (fRecentMenu != NULL)
		g_object_unref(fRecentMenu);
	if (fMenuModel != NULL)
		g_object_unref(fMenuModel);
	if (fActions != NULL)
		g_object_unref(fActions);
}


bool
MainWindow::ActivateMenu(const char* label)
{
	std::map<std::string, std::string>::iterator it
		= fMenuEntries.find(label);
	if (it == fMenuEntries.end())
		return false;
	std::map<std::string, GSimpleAction*>::iterator action
		= fActionObjects.find(it->second);
	if (action == fActionObjects.end()
		|| !g_action_get_enabled(G_ACTION(action->second)))
		return false;
	g_action_activate(G_ACTION(action->second), NULL);
	return true;
}


bool
MainWindow::MenuItemActive(const char* label) const
{
	std::map<std::string, std::string>::const_iterator it
		= fMenuEntries.find(label);
	if (it == fMenuEntries.end())
		return false;
	std::map<std::string, GSimpleAction*>::const_iterator action
		= fActionObjects.find(it->second);
	if (action == fActionObjects.end())
		return false;
	GVariant* state = g_action_get_state(G_ACTION(action->second));
	if (state == NULL)
		return false;
	bool active = g_variant_get_boolean(state);
	g_variant_unref(state);
	return active;
}


bool
MainWindow::MenuItemSensitive(const char* label) const
{
	if (strcmp(label, "Recent files") == 0)
		return fRecentCount > 0;
	std::map<std::string, std::string>::const_iterator it
		= fMenuEntries.find(label);
	if (it == fMenuEntries.end())
		return false;
	std::map<std::string, GSimpleAction*>::const_iterator action
		= fActionObjects.find(it->second);
	return action != fActionObjects.end()
		&& g_action_get_enabled(G_ACTION(action->second));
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

	for (int i = 0; i < TOOL_COUNT; i++) {
		std::string name = "tool" + std::to_string(i);
		std::map<std::string, GSimpleAction*>::iterator it
			= fActionObjects.find(name);
		if (it != fActionObjects.end())
			g_simple_action_set_state(it->second,
				g_variant_new_boolean(i == tool));
	}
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
	fActions = g_simple_action_group_new();
	gtk_widget_insert_action_group(fWindow, "win", G_ACTION_GROUP(fActions));

	GSimpleAction* recent = g_simple_action_new("recent",
		G_VARIANT_TYPE_STRING);
	g_signal_connect(recent, "activate", G_CALLBACK(
		+[](GSimpleAction*, GVariant* parameter, gpointer) {
			gchar* path = g_filename_from_uri(
				g_variant_get_string(parameter, NULL), NULL, NULL);
			if (path != NULL) {
				RememberFolder(path);
				App::OpenFile(path);
				g_free(path);
			}
		}), NULL);
	g_action_map_add_action(G_ACTION_MAP(fActions), G_ACTION(recent));
	g_object_unref(recent);

	fMenuModel = g_menu_new();

	GMenu* file = g_menu_new();
	GMenu* menu = AddSection(file);
	_AddItem(menu, _("New…"), "New…", "<Control>n");
	_AddItem(menu, _("Open…"), "Open…", "<Control>o");
	fRecentMenu = g_menu_new();
	{
		GMenuItem* item = g_menu_item_new_submenu(_("Recent files"),
			G_MENU_MODEL(fRecentMenu));
		GIcon* icon = g_themed_icon_new("document-open-recent");
		g_menu_item_set_icon(item, icon);
		g_object_unref(icon);
		g_menu_append_item(menu, item);
		g_object_unref(item);
	}
	fMenuEntries["Recent files"] = "recent";
	menu = AddSection(file);
	_AddItem(menu, _("Save"), "Save", "<Control>s");
	_AddItem(menu, _("Save as…"), "Save as…", "<Control><Shift>s");
	menu = AddSection(file);
	_AddItem(menu, _("Page setup…"), "Page setup…");
	_AddItem(menu, _("Print…"), "Print…", "<Control>p");
	menu = AddSection(file);
	_AddItem(menu, _("Close"), "Close", "<Control>w");
	_AddItem(menu, _("Quit"), "Quit", "<Control>q");
	g_menu_append_submenu(fMenuModel, _("File"), G_MENU_MODEL(file));
	g_object_unref(file);

	GMenu* edit = g_menu_new();
	menu = AddSection(edit);
	_AddItem(menu, _("Undo"), "Undo", "<Control>z");
	_AddItem(menu, _("Redo"), "Redo", "<Control><Shift>z");
	menu = AddSection(edit);
	_AddItem(menu, _("Cut"), "Cut", "<Control>x");
	_AddItem(menu, _("Copy"), "Copy", "<Control>c");
	_AddItem(menu, _("Paste"), "Paste", "<Control>v");
	_AddItem(menu, _("Delete"), "Delete");
	_AddItem(menu, _("Select all"), "Select all", "<Control>a");
	menu = AddSection(edit);
	_AddItem(menu, _("Settings…"), "Settings…", "<Control>comma");
	g_menu_append_submenu(fMenuModel, _("Edit"), G_MENU_MODEL(edit));
	g_object_unref(edit);

	menu = g_menu_new();
	for (int i = 0; i < TOOL_COUNT; i++) {
		char accel[32] = "";
		if (i < 9)
			snprintf(accel, sizeof(accel), "<Control>%d", i + 1);
		else if (i == 9)
			snprintf(accel, sizeof(accel), "<Control>0");
		_AddItem(menu, _(kToolLabels[i]), kToolLabels[i],
			accel[0] != '\0' ? accel : NULL, i);
	}
	g_menu_append_submenu(fMenuModel, _("Tools"), G_MENU_MODEL(menu));
	g_object_unref(menu);

	menu = g_menu_new();
	for (const auto& effect : kEffects)
		_AddItem(menu, _(effect.label), effect.label);
	g_menu_append_submenu(fMenuModel, _("Effects"), G_MENU_MODEL(menu));
	g_object_unref(menu);

	GMenu* image = g_menu_new();
	menu = AddSection(image);
	_AddItem(menu, _("Image size…"), "Image size…");
	_AddItem(menu, _("Canvas size…"), "Canvas size…");
	menu = AddSection(image);
	_AddItem(menu, _("Rotate clockwise"), "Rotate clockwise", "<Control>r");
	_AddItem(menu, _("Rotate counter-clockwise"),
		"Rotate counter-clockwise", "<Control><Shift>r");
	g_menu_append_submenu(fMenuModel, _("Image"), G_MENU_MODEL(image));
	g_object_unref(image);

	GMenu* view = g_menu_new();
	menu = AddSection(view);
	_AddItem(menu, _("Zoom in"), "Zoom in", "<Control>plus");
	{
		std::map<std::string, std::string>::iterator it
			= fMenuEntries.find("Zoom in");
		if (it != fMenuEntries.end()) {
			const char* accels[] = { "<Control>plus", "<Control>equal",
				"<Control>KP_Add", NULL };
			_SetAccels(it->second, accels);
		}
	}
	_AddItem(menu, _("Zoom out"), "Zoom out", "<Control>minus");
	{
		std::map<std::string, std::string>::iterator it
			= fMenuEntries.find("Zoom out");
		if (it != fMenuEntries.end()) {
			const char* accels[] = { "<Control>minus",
				"<Control>KP_Subtract", NULL };
			_SetAccels(it->second, accels);
		}
	}
	_AddItem(menu, _("Fit to window"), "Fit to window",
		"<Control><Shift>f");
	menu = AddSection(view);
	for (const auto& zoom : kZooms)
		_AddItem(menu, zoom.label, zoom.label);
	g_menu_append_submenu(fMenuModel, _("View"), G_MENU_MODEL(view));
	g_object_unref(view);

	menu = g_menu_new();
	_AddItem(menu, _("About EasyPaint…"), "About EasyPaint…");
	g_menu_append_submenu(fMenuModel, _("Help"), G_MENU_MODEL(menu));
	g_object_unref(menu);

	fMenuBar = gtk_popover_menu_bar_new_from_model(G_MENU_MODEL(fMenuModel));
	// Each menu of the bar is a popover; show its icons as it opens, which
	// also covers the rows Recent files gets later.
	for (GtkWidget* item = gtk_widget_get_first_child(fMenuBar); item != NULL;
			item = gtk_widget_get_next_sibling(item)) {
		for (GtkWidget* child = gtk_widget_get_first_child(item);
				child != NULL; child = gtk_widget_get_next_sibling(child)) {
			if (GTK_IS_POPOVER(child)) {
				g_signal_connect(child, "show", G_CALLBACK(
					+[](GtkWidget* popover, gpointer) {
						ShowMenuIcons(popover);
					}), NULL);
			}
		}
	}

	fRecentChangedId = g_signal_connect(gtk_recent_manager_get_default(),
		"changed", G_CALLBACK(
		+[](GtkRecentManager*, gpointer self) {
			((MainWindow*)self)->_RefreshRecentMenu();
		}), this);
	_RefreshRecentMenu();
	return fMenuBar;
}


GSimpleAction*
MainWindow::_CreateAction(const char* name, const std::string& actionName,
	int tool)
{
	GSimpleAction* action;
	if (tool >= 0) {
		action = g_simple_action_new_stateful(actionName.c_str(), NULL,
			g_variant_new_boolean(FALSE));
	} else {
		action = g_simple_action_new(actionName.c_str(), NULL);
	}
	g_object_set_data_full(G_OBJECT(action), "menu-name", g_strdup(name),
		g_free);
	g_object_set_data(G_OBJECT(action), "tool-id", GINT_TO_POINTER(tool));
	g_signal_connect(action, "activate", G_CALLBACK(
		+[](GSimpleAction* action, GVariant*, gpointer self) {
			int tool = GPOINTER_TO_INT(g_object_get_data(
				G_OBJECT(action), "tool-id"));
			if (tool >= 0) {
				App::SetTool((tool_id)tool);
				return;
			}
			const char* name = (const char*)g_object_get_data(
				G_OBJECT(action), "menu-name");
			if (name != NULL)
				((MainWindow*)self)->_Activate(name);
		}), this);
	g_action_map_add_action(G_ACTION_MAP(fActions), G_ACTION(action));
	fActionObjects[actionName] = action;
	g_object_unref(action);
	return fActionObjects[actionName];
}


void
MainWindow::_AddItem(GMenu* menu, const char* label, const char* name,
	const char* accel, int tool)
{
	std::string actionName;
	if (tool >= 0) {
		actionName = "tool" + std::to_string(tool);
	} else {
		actionName = "act" + std::to_string(fActionObjects.size());
	}
	if (fActionObjects.find(actionName) == fActionObjects.end())
		_CreateAction(name, actionName, tool);

	GMenuItem* item = g_menu_item_new(label, NULL);
	std::string detailed = "win." + actionName;
	g_menu_item_set_action_and_target_value(item, detailed.c_str(), NULL);
	// Tools are radio items: their mark goes where the icon would.
	if (tool < 0) {
		GIcon* icon = MenuIcon(name);
		g_menu_item_set_icon(item, icon);
		g_object_unref(icon);
	}
	if (accel != NULL)
		g_menu_item_set_attribute(item, "accel", "s", accel);
	g_menu_append_item(menu, item);
	g_object_unref(item);

	fMenuEntries[name] = actionName;
	if (accel != NULL) {
		const char* accels[] = { accel, NULL };
		_SetAccels(actionName, accels);
	}
}


void
MainWindow::_SetAccels(const std::string& action, const char** accels)
{
	GtkApplication* application = gtk_window_get_application(
		GTK_WINDOW(fWindow));
	if (application == NULL)
		return;
	std::string detailed = "win." + action;
	gtk_application_set_accels_for_action(application, detailed.c_str(),
		accels);
}


void
MainWindow::_RefreshRecentMenu()
{
	if (fRecentMenu == NULL)
		return;
	g_menu_remove_all(fRecentMenu);
	GList* items = gtk_recent_manager_get_items(
		gtk_recent_manager_get_default());
	items = g_list_sort(items, CompareRecent);
	fRecentCount = 0;
	for (GList* link = items; link != NULL && fRecentCount < 10;
		link = link->next) {
		GtkRecentInfo* info = (GtkRecentInfo*)link->data;
		const gchar* uri = gtk_recent_info_get_uri(info);
		const gchar* label = gtk_recent_info_get_display_name(info);
		if (uri == NULL || !IsRecentImage(info))
			continue;
		GMenuItem* item = g_menu_item_new(label != NULL ? label : uri,
			NULL);
		g_menu_item_set_action_and_target_value(item, "win.recent",
			g_variant_new_string(uri));
		g_menu_append_item(fRecentMenu, item);
		g_object_unref(item);
		fRecentCount++;
	}
	for (GList* link = items; link != NULL; link = link->next)
		gtk_recent_info_unref((GtkRecentInfo*)link->data);
	g_list_free(items);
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
		if (RunDialog(dialog.Widget()) != GTK_RESPONSE_OK) {
			DestroyWidget(dialog.Widget());
			return;
		}
		width = dialog.Width();
		height = dialog.Height();
		DestroyWidget(dialog.Widget());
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
		GFile* folder = g_file_new_for_path(gSettings->LastFolder());
		gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog),
			folder, NULL);
		g_object_unref(folder);
	}
	GtkFileFilter* filter = gtk_file_filter_new();
	gtk_file_filter_set_name(filter, _("Images"));
	gtk_file_filter_add_pixbuf_formats(filter);
	// Read through libwebp when gdk-pixbuf has no WebP loader.
	gtk_file_filter_add_mime_type(filter, "image/webp");
	gtk_file_filter_add_pattern(filter, "*.webp");
	gtk_file_filter_add_pattern(filter, "*.WEBP");
	gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);

	if (RunNativeDialog(GTK_NATIVE_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
		GListModel* files = gtk_file_chooser_get_files(
			GTK_FILE_CHOOSER(dialog));
		for (guint i = 0; files != NULL
			&& i < g_list_model_get_n_items(files); i++) {
			GFile* file = (GFile*)g_list_model_get_item(files, i);
			gchar* path = g_file_get_path(file);
			if (path != NULL) {
				RememberFolder(path);
				App::OpenFile(path);
				g_free(path);
			}
			g_object_unref(file);
		}
		if (files != NULL)
			g_object_unref(files);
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
	if (RunDialog(dialog) == GTK_RESPONSE_ACCEPT) {
		std::string path = SaveDialogPath(dialog);
		// The dialog asked about replacing the name it was given, not one
		// the extension was added to.
		GFile* file = gtk_file_chooser_get_file(
			GTK_FILE_CHOOSER(dialog));
		gchar* typed = file != NULL ? g_file_get_path(file) : NULL;
		bool renamed = typed == NULL || path != typed;
		g_free(typed);
		if (file != NULL)
			g_object_unref(file);
		DestroyWidget(dialog);
		if (!path.empty() && (!renamed || _ConfirmReplace(path.c_str()))
			&& SaveTo(path.c_str())) {
			RememberFolder(path.c_str());
		}
		return;
	}
	DestroyWidget(dialog);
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

	std::string name;
	if (path == NULL || path[0] == '\0') {
		name = std::string(_("Untitled image")) + ".png";
		if (gSettings->LastFolder()[0] != '\0') {
			GFile* folder = g_file_new_for_path(gSettings->LastFolder());
			gtk_file_chooser_set_current_folder(chooser, folder, NULL);
			g_object_unref(folder);
		}
	} else {
		gchar* folder = g_path_get_dirname(path);
		GFile* directory = g_file_new_for_path(folder);
		gtk_file_chooser_set_current_folder(chooser, directory, NULL);
		g_object_unref(directory);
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
					gtk_file_chooser_set_current_name(chooser,
						renamed.c_str());
			}
			g_free(name);
		}), NULL);
	return dialog;
}


std::string
MainWindow::SaveDialogPath(GtkWidget* dialog)
{
	GtkFileChooser* chooser = GTK_FILE_CHOOSER(dialog);
	GFile* file = gtk_file_chooser_get_file(chooser);
	if (file == NULL)
		return "";
	gchar* path = g_file_get_path(file);
	g_object_unref(file);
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
	bool replace = RunDialog(alert) == GTK_RESPONSE_ACCEPT;
	DestroyWidget(alert);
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
			RunDialog(alert);
			DestroyWidget(alert);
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
		int response = RunDialog(alert);
		DestroyWidget(alert);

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
		gSettings->SetWindowSize(gtk_widget_get_width(fWindow),
			gtk_widget_get_height(fWindow));
	}
	gtk_window_destroy(GTK_WINDOW(fWindow));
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
		RunDialog(alert);
		DestroyWidget(alert);
		g_error_free(error);
	}
}


void
MainWindow::_Settings()
{
	SettingsDialog dialog(GTK_WINDOW(fWindow));
	if (RunDialog(dialog.Widget()) == GTK_RESPONSE_OK)
		dialog.Accept();
	DestroyWidget(dialog.Widget());
}


void
MainWindow::_ImageSize()
{
	fCanvas->FinishTools();
	SizeDialog dialog(SIZE_IMAGE, fCanvas->ImageWidth(),
		fCanvas->ImageHeight(), GTK_WINDOW(fWindow));
	if (RunDialog(dialog.Widget()) == GTK_RESPONSE_OK)
		fCanvas->ResizeImage(dialog.Width(), dialog.Height());
	DestroyWidget(dialog.Widget());
}


void
MainWindow::_CanvasSize()
{
	fCanvas->FinishTools();
	SizeDialog dialog(SIZE_CANVAS, fCanvas->ImageWidth(),
		fCanvas->ImageHeight(), GTK_WINDOW(fWindow));
	if (RunDialog(dialog.Widget()) == GTK_RESPONSE_OK)
		fCanvas->ResizeCanvas(dialog.Width(), dialog.Height());
	DestroyWidget(dialog.Widget());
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
	while ((response = RunDialog(dialog.Widget())) == GTK_RESPONSE_APPLY) {
		dialog.Apply();
	}
	if (response == GTK_RESPONSE_OK) {
		dialog.Apply();
		Bitmap* result = dialog.TakeResult();
		if (result != NULL)
			fCanvas->ReplaceImage(result, true);
	}
	DestroyWidget(dialog.Widget());
}


void
MainWindow::_SelectionMenu()
{
	GMenu* popup = g_menu_new();
	GMenu* menu = AddSection(popup);
	bool selection = fCanvas->HasSelection();
	auto add = [this, &menu](const char* name, bool sensitive) {
		std::map<std::string, std::string>::iterator it
			= fMenuEntries.find(name);
		if (it == fMenuEntries.end())
			return;
		GMenuItem* item = g_menu_item_new(_(name), NULL);
		std::string detailed = "win." + it->second;
		g_menu_item_set_action_and_target_value(item, detailed.c_str(),
			NULL);
		GIcon* icon = MenuIcon(name);
		g_menu_item_set_icon(item, icon);
		g_object_unref(icon);
		g_menu_append_item(menu, item);
		g_object_unref(item);
		std::map<std::string, GSimpleAction*>::iterator action
			= fActionObjects.find(it->second);
		if (action != fActionObjects.end())
			g_simple_action_set_enabled(action->second, sensitive);
	};

	add("Cut", selection);
	add("Copy", selection);
	add("Paste", true);
	add("Delete", selection);
	menu = AddSection(popup);
	add("Select all", true);

	GtkWidget* popover = gtk_popover_menu_new_from_model(G_MENU_MODEL(popup));
	g_object_unref(popup);
	g_object_ref_sink(popover);
	g_signal_connect(popover, "closed", G_CALLBACK(
		+[](GtkPopover* popover, gpointer) {
			gtk_widget_unparent(GTK_WIDGET(popover));
			g_object_unref(popover);
		}), NULL);
	gtk_widget_set_parent(popover, fCanvas->Widget());
	GdkRectangle rect = { (int)fCanvas->LastPointer().x,
		(int)fCanvas->LastPointer().y, 1, 1 };
	gtk_popover_set_pointing_to(GTK_POPOVER(popover), &rect);
	gtk_popover_set_has_arrow(GTK_POPOVER(popover), FALSE);
	ShowMenuIcons(popover);
	gtk_popover_popup(GTK_POPOVER(popover));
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
	RunDialog(alert);
	DestroyWidget(alert);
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
	std::map<std::string, std::string>::iterator it = fMenuEntries.find(label);
	if (it == fMenuEntries.end())
		return;
	std::map<std::string, GSimpleAction*>::iterator action
		= fActionObjects.find(it->second);
	if (action != fActionObjects.end())
		g_simple_action_set_enabled(action->second, sensitive);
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
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(fColorSwatch),
		DrawStatusSwatch, fColorSwatch, NULL);
	fRgbLabel = gtk_label_new("");

	GtkWidget* bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	SetMargin(bar, 4);
	gtk_box_append(GTK_BOX(bar), fSizeLabel);
	gtk_box_append(GTK_BOX(bar), fPositionLabel);
	gtk_box_append(GTK_BOX(bar), fSelectionLabel);
	gtk_box_append(GTK_BOX(bar), fZoomLabel);
	GtkWidget* spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_hexpand(spacer, TRUE);
	gtk_box_append(GTK_BOX(bar), spacer);
	gtk_box_append(GTK_BOX(bar), fRgbLabel);
	gtk_box_append(GTK_BOX(bar), fColorSwatch);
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

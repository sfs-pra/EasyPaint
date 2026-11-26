/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * One image in one window: menus, tool box, palette, status bar, saving
 * and printing. It deletes itself when its window is destroyed.
 */
#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <gtk/gtk.h>
#include <gio/gio.h>

#include <map>
#include <string>

#include "Constants.h"

class Bitmap;
class CanvasView;
class PaletteBar;
class TextWindow;
class ToolBox;


class MainWindow {
public:
								// Takes ownership of image. path is NULL
								// for a new image.
								MainWindow(GtkApplication* application,
									Bitmap* image, const char* path);
								~MainWindow();

			GtkWidget*			Window() const { return fWindow; }
			CanvasView*			Canvas() const { return fCanvas; }
			ToolBox*			ToolPanel() const { return fToolBox; }
			GtkWidget*			MenuBar() const { return fMenuBar; }
			GMenuModel*			MenuModel() const
									{ return G_MENU_MODEL(fMenuModel); }
			// What the status bar says about the selection.
			const char*			SelectionStatus() const
									{ return gtk_label_get_text(
										GTK_LABEL(fSelectionLabel)); }
			PaletteBar*			Palette() const { return fPalette; }
			const char*			Path() const { return fPath.c_str(); }
			bool				HasTextWindow() const
									{ return fTextWindow != NULL; }
			TextWindow*			Text() const { return fTextWindow; }

			// Runs a menu item by its English label. Returns false if it
			// doesn't exist or is disabled (used by tests/UiTest.cpp).
			bool				ActivateMenu(const char* label);
			bool				MenuItemActive(const char* label) const;
			bool				MenuItemSensitive(const char* label) const;
			bool				SaveTo(const char* path, bool quiet = false);
			// The Save as dialog, with its list of file types, for a file
			// at path (empty: a new image). Public for tests/UiTest.cpp.
	static	GtkWidget*			NewSaveDialog(GtkWindow* parent,
									const char* path);
			// Where to save after the dialog: the chosen name with the
			// extension of the chosen file type.
	static	std::string			SaveDialogPath(GtkWidget* dialog);
			bool				RequestClose();

			// The shared drawing state (tool, colours, pen size) changed.
			void				UpdateState();
			void				SettingsChanged();

private:
								MainWindow(const MainWindow&);
			MainWindow&			operator=(const MainWindow&);

			GtkWidget*			_BuildMenuBar();
			GSimpleAction*		_CreateAction(const char* name,
									const std::string& actionName, int tool);
			void				_AddItem(GMenu* menu, const char* label,
									const char* name, const char* accel = NULL,
									int tool = -1);
			void				_SetAccels(const std::string& action,
									const char** accels);
			void				_RefreshRecentMenu();
			GtkWidget*			_BuildStatusBar();
			void				_Activate(const char* name);
			void				_UpdateMenus();
			void				_SetSensitive(const char* label, bool sensitive);
			void				_UpdateTitle();
			void				_UpdateStatus();
			void				_UpdateSelectionStatus();

			void				_New();
			void				_Open();
			void				_Save();
			void				_SaveAs();
			bool				_ConfirmReplace(const char* path);
			void				_PageSetup();
			void				_Print();
			void				_Settings();
			void				_ImageSize();
			void				_CanvasSize();
			void				_OpenEffect(effect_id effect);
			void				_SelectionMenu();
			void				_StartAutoSave();
	static	gboolean			_AutoSaveTimeout(gpointer data);
			void				_About();
			void				_Quit();

			GtkWidget*			fWindow;
			GtkWidget*			fScroller;
			CanvasView*			fCanvas;
			ToolBox*			fToolBox;
			PaletteBar*			fPalette;
			TextWindow*			fTextWindow;
			guint				fAutoSaveSource;

			GSimpleActionGroup*	fActions;
			GMenu*				fMenuModel;
			GMenu*				fRecentMenu;
			GtkWidget*			fMenuBar;
			std::map<std::string, std::string>	fMenuEntries;
			std::map<std::string, GSimpleAction*>	fActionObjects;
			int					fRecentCount;
			gulong				fRecentChangedId;

			GtkWidget*			fSizeLabel;
			GtkWidget*			fPositionLabel;
			GtkWidget*			fSelectionLabel;
			GtkWidget*			fZoomLabel;
			GtkWidget*			fColorSwatch;
			GtkWidget*			fRgbLabel;
			bool				fHasPointerColor;

			// Empty for an image that has never been saved.
			std::string			fPath;
			tool_id				fTool;
};

#endif	// MAIN_WINDOW_H

/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * The state every window shares: the current tool, colours, pen size and
 * text font, plus the preferences from the Settings dialog.
 */
#ifndef SETTINGS_H
#define SETTINGS_H

#include <string>

#include "Constants.h"


class Settings {
public:
								Settings();

			bool				Load();
			bool				Save();

			// Drawing state (not saved, as in the original)
			rgb_color			PrimaryColor() const { return fPrimary; }
			rgb_color			SecondaryColor() const { return fSecondary; }
			void				SetColor(int32 which, rgb_color color);
			int32				PenSize() const { return fPenSize; }
			void				SetPenSize(int32 size);
			tool_id				Tool() const { return fTool; }
			tool_id				PreviousTool() const { return fPreviousTool; }
			void				SetTool(tool_id tool);
			// A Pango font description, such as "Sans 12"
			const char*			TextFont() const { return fTextFont.c_str(); }
			void				SetTextFont(const char* font);
			// Where the last image was opened or saved through a dialog;
			// empty before the first time.
			const char*			LastFolder() const
									{ return fLastFolder.c_str(); }
			void				SetLastFolder(const char* folder);

			// Preferences
			int32				BaseWidth() const { return fBaseWidth; }
			int32				BaseHeight() const { return fBaseHeight; }
			void				SetBaseSize(int32 width, int32 height);
			int32				HistoryDepth() const { return fHistoryDepth; }
			void				SetHistoryDepth(int32 depth);
			// What the undo history may hold, in megabytes: 40 copies of
			// a 12 megapixel photo would take 1.9 GB.
			int32				HistoryMemory() const
									{ return fHistoryMemory; }
			void				SetHistoryMemory(int32 megabytes);
			bool				AutoSave() const { return fAutoSave; }
			int32				AutoSaveInterval() const
									{ return fAutoSaveInterval; }
			void				SetAutoSave(bool enabled, int32 seconds);
			bool				AskCanvasSize() const
									{ return fAskCanvasSize; }
			void				SetAskCanvasSize(bool ask);
			bool				RestoreWindowSize() const
									{ return fRestoreWindowSize; }
			void				SetRestoreWindowSize(bool restore);
			int32				WindowWidth() const { return fWindowWidth; }
			int32				WindowHeight() const { return fWindowHeight; }
			void				SetWindowSize(int32 width, int32 height);

private:
			rgb_color			fPrimary;
			rgb_color			fSecondary;
			int32				fPenSize;
			tool_id				fTool;
			tool_id				fPreviousTool;
			std::string			fTextFont;
			std::string			fLastFolder;

			int32				fBaseWidth;
			int32				fBaseHeight;
			int32				fHistoryDepth;
			int32				fHistoryMemory;
			bool				fAutoSave;
			int32				fAutoSaveInterval;
			bool				fAskCanvasSize;
			bool				fRestoreWindowSize;
			int32				fWindowWidth;
			int32				fWindowHeight;
};


extern Settings* gSettings;

#endif	// SETTINGS_H

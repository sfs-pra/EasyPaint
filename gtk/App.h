/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * What the Haiku version did by posting messages to the application:
 * change the shared drawing state and tell every window, and open windows.
 */
#ifndef APP_H
#define APP_H

#include <vector>

#include "Constants.h"

class MainWindow;


namespace App {

// The drawing state every window shares. Each updates gSettings and then
// calls UpdateState() on every window.
void	SetTool(tool_id tool);
void	SetColor(int32 which, rgb_color color);
void	SetPenSize(int32 size);
void	SettingsChanged();

// Each opens a window. OpenFile() shows an alert and returns false if the
// file isn't an image.
void	NewImage(int32 width, int32 height);
bool	OpenFile(const char* path);
// Puts the file on the desktop's list of recent files, which File > Recent
// files shows.
void	AddRecent(const char* path);

// Called by a window as it goes away.
void	WindowClosed(MainWindow* window);
const std::vector<MainWindow*>&	Windows();

// The whole program: main() is just this. With a selfTest (tests/UiTest.cpp)
// it opens the first window, calls selfTest once and quits.
int		Run(int argc, char** argv, void (*selfTest)() = NULL);

}	// namespace App

#endif	// APP_H

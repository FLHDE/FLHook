#pragma once
#include "Global.hpp"

// The window of FLHook, in which admins can watch and control the server.
//
// It runs on a thread of its own, so it also works while the server starts or is busy. That thread must never use the game, the plugins or the settings.
// It only sees the copies in Snapshot.hpp, and everything it does goes through AdminConsole::Execute or AdminConsole::RunLater, which run it on the
// thread of the game.
namespace Window
{
	//! Returns false if there can't be a window, for example because nobody is logged in.
	bool Open();
	void Close();
	//! Shows a line in the console of the window. Can be called from any thread.
	void Print(COLORREF color, const std::wstring& text);
	//! Copies what the window shows. Has to be called regularly on the thread of the game.
	void Update();
} // namespace Window

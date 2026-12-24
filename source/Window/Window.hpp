#pragma once
#include "Global.hpp"

// The window of FLHook, in which admins can watch and control the server.
//
// It runs on a thread of its own, so it also works while the server starts or is busy. That thread must never use the game, the plugins or the settings.
// It only sees the copies in Snapshot.hpp, and everything it does goes through AdminConsole::Execute or AdminConsole::RunLater, which run it on the
// thread of the game.
namespace Window
{
	struct ChatMessage
	{
		enum class Kind
		{
			Universe,
			System,
			Local,
			Private, // to a group or to a player
		};

		Kind kind = Kind::Universe;
		std::wstring to;
		std::wstring from;
		std::wstring text;
		std::wstring time;
	};

	//! Returns false if there can't be a window, for example because nobody is logged in.
	bool Open();
	void Close();
	//! Reads the names of everything in the game that can be chosen in the window. Has to be called once, when the texts of the game are loaded.
	void ReadGameLists();
	//! Shows a line in the console of the window. Can be called from any thread.
	void Print(COLORREF color, const std::wstring& text);
	void ShowChat(ChatMessage message);
	//! Copies what the window shows. Has to be called regularly on the thread of the game.
	void Update();
} // namespace Window

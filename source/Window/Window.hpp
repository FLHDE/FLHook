#pragma once
#include "Global.hpp"

/**
 * @brief The window of FLHook, in which admins can watch and control the server. It runs on a thread of its own, so it also works while the server starts or is
 * busy. That thread must never use the game, the plugins or the settings. It only sees the copies in Snapshot.hpp, and everything it does goes through
 * AdminConsole::Execute or AdminConsole::RunLater, which run it on the thread of the game.
 */
namespace Window
{
	/** @brief Something that was written in the chat. */
	struct ChatMessage
	{
		/** @brief Who has got the message. */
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

	/**
	 * @brief Opens the window, and waits until it is there.
	 * @return False if there can't be a window, for example because nobody is logged in.
	 */
	bool Open();

	/** @brief Closes the window. */
	void Close();

	/**
	 * @brief Reads the names of everything in the game that can be chosen in the window. Has to be called once, when the texts of the game have been loaded.
	 */
	void ReadGameLists();

	/**
	 * @brief Shows a line in the console of the window. Can be called from any thread.
	 * @param color The color.
	 * @param text The line.
	 */
	void Print(COLORREF color, const std::wstring& text);

	/**
	 * @brief Shows a chat message in the window.
	 * @param message The message.
	 */
	void ShowChat(ChatMessage message);

	/** @brief Copies what the window shows. Has to be called regularly on the thread of the game. */
	void Update();
} // namespace Window

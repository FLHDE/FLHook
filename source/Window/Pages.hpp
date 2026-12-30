#pragma once
#include "Window/Controls.hpp"
#include "Window/Snapshot.hpp"

/** @brief The tabs of the window. */
namespace Window
{
	/** @brief One of the tabs. */
	class Page : public Panel
	{
	  public:
		/**
		 * @brief The text on the tab of the page.
		 * @return The text.
		 */
		virtual const wchar_t* GetTitle() const = 0;

		/** @brief Shows new information. Is called about once per second while the page can be seen, and each time it is opened. */
		virtual void Refresh() {}

		/**
		 * @brief Shows what was written in the chat.
		 * @param messages The new messages.
		 */
		virtual void Show([[maybe_unused]] const std::vector<ChatMessage>& messages) {}
	};

	/**
	 * @brief The newest copy of what is shown about the server. Only for the thread of the window.
	 * @return The copy.
	 */
	const Snapshot& GetSnapshot();

	/**
	 * @brief Writes how much time is left.
	 * @param seconds The time in seconds.
	 * @return For example "4:05".
	 */
	std::wstring GetTimeLeft(uint seconds);

	/**
	 * @brief Creates the page with the players.
	 * @return The page.
	 */
	std::unique_ptr<Page> CreatePlayersPage();

	/**
	 * @brief Creates the page with all characters.
	 * @return The page.
	 */
	std::unique_ptr<Page> CreateCharactersPage();

	/**
	 * @brief Creates the page with the chat.
	 * @return The page.
	 */
	std::unique_ptr<Page> CreateChatPage();

	/**
	 * @brief Creates the page with the plugins.
	 * @return The page.
	 */
	std::unique_ptr<Page> CreatePluginsPage();

	/**
	 * @brief Creates the page with the settings.
	 * @return The page.
	 */
	std::unique_ptr<Page> CreateSettingsPage();

	/**
	 * @brief Creates the page with the admin commands.
	 * @return The page.
	 */
	std::unique_ptr<Page> CreateCommandsPage();

	/**
	 * @brief Creates the page about the server.
	 * @return The page.
	 */
	std::unique_ptr<Page> CreateServerPage();
} // namespace Window

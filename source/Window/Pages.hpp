#pragma once
#include "Window/Controls.hpp"
#include "Window/Snapshot.hpp"

// The tabs of the window
namespace Window
{
	class Page : public Panel
	{
	  public:
		virtual const wchar_t* GetTitle() const = 0;
		//! Is called about once per second while the page can be seen, and each time it is opened.
		virtual void Refresh() {}
		//! Is called when something was written in the chat.
		virtual void Show(const std::vector<ChatMessage>& /*messages*/) {}
	};

	//! The newest copy of what is shown about the server. Only for the thread of the window.
	const Snapshot& GetSnapshot();

	//! E.g. "4:05"
	std::wstring GetTimeLeft(uint seconds);

	std::unique_ptr<Page> CreatePlayersPage();
	std::unique_ptr<Page> CreateChatPage();
	std::unique_ptr<Page> CreatePluginsPage();
	std::unique_ptr<Page> CreateSettingsPage();
	std::unique_ptr<Page> CreateCommandsPage();
	std::unique_ptr<Page> CreateServerPage();
} // namespace Window

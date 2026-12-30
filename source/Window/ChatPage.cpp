#include "Admin/AdminConsole.hpp"
#include "Window/Pages.hpp"

namespace Window
{
	/** @brief The page with the chat, where admins can write to players. */
	class ChatPage final : public Page
	{
		LineView lines_;
		HWND showAll_ = nullptr;
		HWND recipient_ = nullptr;
		HWND text_ = nullptr;
		HWND send_ = nullptr;
		std::vector<std::wstring> commands_; // one for each recipient in the list

		/**
		 * @brief Finds the color for a kind of chat.
		 * @param kind The kind.
		 * @return The color.
		 */
		static COLORREF GetColor(ChatMessage::Kind kind)
		{
			switch (kind)
			{
				case ChatMessage::Kind::Universe:
					return RGB(0, 110, 0);
				case ChatMessage::Kind::System:
					return RGB(0, 80, 180);
				case ChatMessage::Kind::Local:
					return RGB(90, 90, 90);
				default:
					return RGB(150, 0, 130);
			}
		}

		/**
		 * @brief Adds somebody to whom the admin can write.
		 * @param name What the list shows.
		 * @param command The command that sends the message.
		 */
		void AddRecipient(const std::wstring& name, const std::wstring& command)
		{
			SendMessageW(recipient_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
			commands_.push_back(command);
		}

		/** @brief Fills the list of those to whom the admin can write: everyone, the systems with players in them, and the players. */
		void FillRecipients()
		{
			const auto previous = GetText(recipient_);
			SendMessageW(recipient_, CB_RESETCONTENT, 0, 0);
			commands_.clear();
			AddRecipient(L"Everyone", L"msgu");

			const auto& snapshot = GetSnapshot();
			std::map<std::wstring, std::wstring> systems; // the nicknames, sorted by the names
			std::map<std::wstring, std::wstring> players;
			for (const auto& player : snapshot.players)
			{
				systems[L"System " + snapshot.GetName(GameList::Systems, player.system)] = player.system;
				players[ToLower(player.name)] = player.name;
			}
			for (const auto& [name, system] : systems)
				AddRecipient(name, L"msgs " + system);
			for (const auto& name : players | std::views::values)
				AddRecipient(name, L"msg " + name);

			const auto index = SendMessageW(recipient_, CB_FINDSTRINGEXACT, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(previous.c_str()));
			SendMessageW(recipient_, CB_SETCURSEL, index == CB_ERR ? 0 : index, 0);
		}

		/** @brief Sends what has been entered. */
		void Send()
		{
			const auto text = Trim(GetText(text_));
			const auto index = static_cast<size_t>(SendMessageW(recipient_, CB_GETCURSEL, 0, 0));
			if (text.empty() || index >= commands_.size())
				return;

			AdminConsole::Execute(commands_[index] + L" " + text);
			lines_.Append(
			    {{RGB(0, 0, 0), std::format(L"Admin to {}: {}", ToLower(GetText(recipient_)) == L"everyone" ? L"everyone" : GetText(recipient_), text)}});
			SetText(text_, L"");
		}

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			lines_.Create(*this, GetFont(), GetSysColor(COLOR_WINDOW));
			showAll_ = Add(L"BUTTON", L"Also show what is written in groups and to single players", WS_TABSTOP | BS_AUTOCHECKBOX);
			recipient_ = Add(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST);
			OnCommand(recipient_, [this](UINT event) {
				if (event == CBN_DROPDOWN)
					FillRecipients();
			});
			text_ = AddTextField();
			SendMessageW(text_, EM_LIMITTEXT, 200, 0);
			send_ = AddButton(L"Send", [this] { Send(); });
			FillRecipients();
		}

		/** @brief Moves the controls when the size of the panel has changed. */
		void OnSize(int width, int height) override
		{
			const int gap = Scale(GAP);
			const int row = Scale(ROW);
			const int recipient = Scale(220);
			const int button = Scale(80);
			lines_.Move(0, 0, width, height - 2 * row - 2 * gap);
			MoveWindow(showAll_, 0, height - 2 * row - gap, width, row, TRUE);
			MoveWindow(recipient_, 0, height - row, recipient, row * 14, TRUE);
			MoveWindow(text_, recipient + gap, height - row, width - recipient - button - 2 * gap, row, TRUE);
			MoveWindow(send_, width - button, height - row, button, row, TRUE);
		}

		/** @brief Sees the keys before the controls do. */
		bool OnKey(HWND control, WPARAM key) override
		{
			if (control != text_ || key != VK_RETURN)
				return false;

			Send();
			return true;
		}

	  public:
		/** @brief Finds the text on the tab of this page. */
		const wchar_t* GetTitle() const override { return L"Chat"; }

		/** @brief Shows what was written in the chat. */
		void Show(const std::vector<ChatMessage>& messages) override
		{
			const bool showAll = SendMessageW(showAll_, BM_GETCHECK, 0, 0) == BST_CHECKED;
			std::vector<Line> lines;
			for (const auto& message : messages)
			{
				if (showAll || message.kind != ChatMessage::Kind::Private)
					lines.emplace_back(GetColor(message.kind), std::format(L"{} {} to {}: {}", message.time, message.from, message.to, message.text));
			}
			if (!lines.empty())
				lines_.Append(lines);
		}
	};

	/** @brief Creates the page with the chat. */
	std::unique_ptr<Page> CreateChatPage()
	{
		return std::make_unique<ChatPage>();
	}
} // namespace Window

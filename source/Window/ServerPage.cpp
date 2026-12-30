#include "Admin/AdminConsole.hpp"
#include "Window/CommandForm.hpp"
#include "Window/Pages.hpp"

namespace Window
{
	// The numbers of these entries in the menu of FLServer, from serverresources.dll
	constexpr WPARAM MENU_ACCOUNTS = 32774;
	constexpr WPARAM MENU_NEWS = 32778;

	/**
	 * @brief Does the same as an entry in the menu of the window of FLServer.
	 * @param entry The number of the entry.
	 */
	static void OpenFromMenu(WPARAM entry)
	{
		AdminConsole::RunLater([entry] { PostMessageW(GetFLServerHwnd(), WM_COMMAND, entry, 0); });
	}

	/** @brief Brings the window of FLServer to the front. */
	static void ShowFLServer()
	{
		AdminConsole::RunLater([] {
			ShowWindow(GetFLServerHwnd(), SW_RESTORE);
			SetForegroundWindow(GetFLServerHwnd());
		});
	}

	/** @brief The page about the server, for example to shut it down. */
	class ServerPage final : public Page
	{
		HWND shutdownTitle_ = nullptr;
		CommandForm shutdown_;
		HWND timeLeft_ = nullptr;
		HWND cancel_ = nullptr;
		HWND gameTitle_ = nullptr;
		std::vector<HWND> gameButtons_;

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			shutdownTitle_ = AddTitle(L"Shut down");
			shutdown_.Create(Handle());
			ShowWindow(shutdown_.Handle(), SW_SHOW);
			timeLeft_ = AddLabel(L"");
			cancel_ = AddButton(L"Cancel", [] { AdminConsole::Execute(L"cancelshutdown"); });

			gameTitle_ = AddTitle(L"Windows of FLServer");
			gameButtons_.push_back(AddButton(L"Accounts...", [] { OpenFromMenu(MENU_ACCOUNTS); }));
			gameButtons_.push_back(AddButton(L"Server news...", [] { OpenFromMenu(MENU_NEWS); }));
			gameButtons_.push_back(AddButton(L"Show main window", [] { ShowFLServer(); }));
			Refresh();
		}

		/** @brief Moves the controls when the size of the panel has changed. */
		void OnSize(int width, int /*height*/) override
		{
			const int gap = Scale(GAP);
			const int row = Scale(ROW);
			const int form = Scale(100);
			const int button = Scale(150);

			MoveWindow(shutdownTitle_, 0, 0, width, row, TRUE);
			MoveWindow(shutdown_.Handle(), 0, row, width, form, TRUE);
			int y = row + form;
			const int text = std::max(std::min(Scale(450), width - Scale(100) - gap), 0);
			MoveWindow(timeLeft_, 0, y + Scale(4), text, row, TRUE);
			MoveWindow(cancel_, text + gap, y, Scale(100), row, TRUE);

			y += row + 2 * gap;
			MoveWindow(gameTitle_, 0, y, width, row, TRUE);
			for (size_t i = 0; i < gameButtons_.size(); i++)
				MoveWindow(gameButtons_[i], static_cast<int>(i) * (button + gap), y + row, button, row, TRUE);
		}

	  public:
		/** @brief Finds the text on the tab of this page. */
		const wchar_t* GetTitle() const override { return L"Server"; }

		/** @brief Shows new information. */
		void Refresh() override
		{
			const auto& snapshot = GetSnapshot();
			if (const auto* command = snapshot.FindCommand(L"shutdown"); command && shutdown_.GetCommand().name.empty())
				shutdown_.Show(*command);

			const auto& seconds = snapshot.secondsUntilShutdown;
			if (seconds)
				SetText(timeLeft_, std::format(L"The server shuts down in {}.", GetTimeLeft(*seconds)));
			else if (!snapshot.nextRestart.empty())
				SetText(timeLeft_, std::format(L"The next daily restart is in {}.", snapshot.nextRestart));
			else
				SetText(timeLeft_, L"There are no daily restarts. You can add some in the settings of FLHook.");
			ShowWindow(cancel_, seconds ? SW_SHOW : SW_HIDE);
		}
	};

	/** @brief Creates the page about the server. */
	std::unique_ptr<Page> CreateServerPage()
	{
		return std::make_unique<ServerPage>();
	}
} // namespace Window

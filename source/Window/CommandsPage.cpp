#include "Window/CommandForm.hpp"
#include "Window/Pages.hpp"

namespace Window
{
	/** @brief The page with all admin commands. */
	class CommandsPage final : public Page
	{
		HWND searchLabel_ = nullptr;
		HWND search_ = nullptr;
		List list_;
		CommandForm form_;

		/** @brief Lists the commands that fit what was entered in the search field. */
		void ShowMatches()
		{
			const auto& catalog = GetSnapshot().catalog;
			if (!catalog)
				return;

			const auto text = ToLower(Trim(GetText(search_)));
			std::vector<Row> rows;
			for (const auto& command : catalog->commands)
			{
				if (text.empty() || ToLower(command.name + L" " + command.description).find(text) != std::wstring::npos)
					rows.push_back({command.name, {command.name, command.description, ToWide(command.owner)}});
			}
			list_.SetRows(std::move(rows));
		}

		/** @brief Shows the fields of the command that is selected. */
		void ShowForm()
		{
			const auto* row = list_.GetSelected();
			if (const auto* command = row ? GetSnapshot().FindCommand(row->key) : nullptr)
				form_.Show(*command);
			else
				form_.Clear();

			// The table gets the room that the form does not need, and the selected command stays in view
			RECT area {};
			GetClientRect(Handle(), &area);
			OnSize(area.right, area.bottom);
			if (row)
				list_.Select(row->key);
		}

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			searchLabel_ = AddLabel(L"Search");
			search_ = AddTextField();
			OnCommand(search_, [this](UINT event) {
				if (event == EN_CHANGE)
					ShowMatches();
			});
			list_.Create(*this, {{L"Command", 170}, {L"What it does", 300, true}, {L"From", 170}});
			list_.OnSelect([this] { ShowForm(); });
			form_.Create(Handle());
			ShowWindow(form_.Handle(), SW_SHOW);
		}

		/** @brief Moves the controls when the size of the panel has changed. */
		void OnSize(int width, int height) override
		{
			const int gap = Scale(GAP);
			const int row = Scale(ROW);
			const int label = Scale(50);
			const int form = form_.Arrange(width);
			MoveWindow(searchLabel_, 0, Scale(4), label, row, TRUE);
			MoveWindow(search_, label, 0, Scale(300), row, TRUE);
			list_.Move(0, row + gap, width, std::max(height - row - gap - (form ? form + gap : 0), 0));
			MoveWindow(form_.Handle(), 0, height - form, width, form, TRUE);
		}

	  public:
		const wchar_t* GetTitle() const override { return L"Commands"; }
		/** @brief Shows new information. */
		void Refresh() override { ShowMatches(); }
	};

	/** @brief Creates the page with the admin commands. */
	std::unique_ptr<Page> CreateCommandsPage()
	{
		return std::make_unique<CommandsPage>();
	}
} // namespace Window

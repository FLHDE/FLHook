#include "Window/ActionsPage.hpp"

namespace Window
{
	/** @brief Creates the table and the buttons. */
	void ActionsPage::CreateTable(const std::vector<Column>& columns, std::initializer_list<Action> actions)
	{
		list_.Create(*this, columns);
		list_.OnSelect([this] { OnSelect(); });
		for (const auto& action : actions)
			AddAction(action.text, [this, command = action.command] { Open(command); });
		form_.Create(Handle());
		ShowWindow(form_.Handle(), SW_SHOW);
		OnSelect();
	}

	/** @brief Adds a button that does something else with the selected character. */
	void ActionsPage::AddAction(const std::wstring& text, std::function<void()> handler)
	{
		buttons_.push_back(AddButton(text, std::move(handler)));
	}

	/** @brief Shows the form of a command for the selected character. */
	void ActionsPage::Open(const std::wstring& commandName)
	{
		const auto* character = list_.GetSelected();
		if (const auto* command = GetSnapshot().FindCommand(commandName); character && command)
			form_.Show(*command, character->key);
		Arrange();
	}

	/** @brief Gives the form the room that it needs, and the table the rest. */
	void ActionsPage::Arrange()
	{
		RECT area {};
		GetClientRect(Handle(), &area);
		OnSize(area.right, area.bottom);
		if (const auto* character = list_.GetSelected())
			list_.Select(character->key);
	}

	/** @brief Switches the buttons on or off when another character is selected. */
	void ActionsPage::OnSelect()
	{
		const auto* character = list_.GetSelected();
		for (HWND button : buttons_)
			EnableWindow(button, character != nullptr);

		if (!character)
		{
			form_.Clear();
			Arrange();
		}
		else if (const auto name = form_.GetCommand().name; !name.empty())
			Open(name);
	}

	/** @brief Moves the controls when the size of the panel has changed. */
	void ActionsPage::OnSize(int width, int height)
	{
		const int gap = Scale(GAP);
		const int row = Scale(ROW);
		const int above = ArrangeTop(width);
		const int top = above ? above + gap : 0;
		const int form = form_.Arrange(width);
		const int buttons = height - row; // always at the bottom, so that they don't move away from the mouse when a form opens above them
		const int list = buttons - gap - top - (form ? form + gap : 0);
		list_.Move(0, top, width, std::max(list, 0));
		MoveWindow(form_.Handle(), 0, top + list + gap, width, form, TRUE);

		const auto count = static_cast<int>(buttons_.size());
		const int button = std::min(Scale(120), (width - (count - 1) * gap / 2) / std::max(count, 1));
		for (int i = 0; i < count; i++)
			MoveWindow(buttons_[i], i * (button + gap / 2), buttons, button, row, TRUE);
	}
} // namespace Window

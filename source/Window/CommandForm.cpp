#include "Window/CommandForm.hpp"
#include "Admin/AdminConsole.hpp"

namespace Window
{
	/**
	 * @brief Describes the field of a form for an argument of a command.
	 * @param argument The argument.
	 * @return The field.
	 */
	static FieldInfo ToField(const ArgumentView& argument)
	{
		using Kind = ArgumentInfo::Kind;

		FieldInfo field;
		field.name = argument.name;
		if (!field.name.empty())
			field.name.front() = static_cast<wchar_t>(towupper(field.name.front()));
		field.isOptional = argument.info.isOptional;
		field.isOneWord = argument.info.kind != Kind::Text;
		field.isPlayer = argument.info.kind == Kind::Player;
		field.list = argument.info.list;
		field.choices = argument.info.choices;
		if (argument.info.kind == Kind::Number)
			field.kind = FieldInfo::Kind::Number;
		else if (argument.info.kind == Kind::Switch)
			field.kind = FieldInfo::Kind::Switch;
		else if (argument.info.kind == Kind::Choice)
			field.kind = FieldInfo::Kind::Choice;
		return field;
	}

	/** @brief Creates the controls of the panel. */
	void CommandForm::OnCreate()
	{
		description_ = AddLabel(L"");
		run_ = AddButton(L"Run", [this] { Run(); });
		mistake_ = AddLabel(L"");
		Clear();
	}

	/** @brief Removes the fields. */
	void CommandForm::Clear()
	{
		command_ = {};
		fields_.clear();
		SetText(description_, L"");
		SetText(mistake_, L"");
		ShowWindow(run_, SW_HIDE);
	}

	/** @brief Shows the fields for the arguments of a command. */
	void CommandForm::Show(const CommandView& command, const std::wstring& character)
	{
		// What was already typed stays if only the character is another one
		const bool isSame = command_.name == command.name && character_.empty() == character.empty();
		character_ = character;
		SetText(description_, character.empty() ? command.description : std::format(L"{}: {}", character, command.description));
		SetText(mistake_, L"");
		if (isSame)
			return;

		command_ = command;
		fields_.clear();
		for (size_t i = 0; i < command.arguments.size(); i++)
		{
			if (i == 0 && !character.empty() && command.arguments[i].info.kind == ArgumentInfo::Kind::Player)
				continue;
			fields_.push_back(std::make_unique<Field>(*this, ToField(command.arguments[i])));
		}
		ShowWindow(run_, SW_SHOW);

		RECT area {};
		GetClientRect(Handle(), &area);
		Arrange(area.right);
	}

	/** @brief Moves the controls when the size of the panel has changed. */
	void CommandForm::OnSize(int width, int /*height*/)
	{
		Arrange(width);
	}

	/** @brief Places the fields next to each other, and below if there is not enough room. */
	int CommandForm::Arrange(int width)
	{
		const int gap = Scale(GAP);
		const int row = Scale(ROW);
		const int top = Scale(18) + gap;
		int x = 0;
		int y = top;
		MoveWindow(description_, 0, 0, width, Scale(18), TRUE);

		for (const auto& field : fields_)
		{
			const int fieldWidth = std::min(Scale(field->GetWidth()), width);
			if (x > 0 && x + fieldWidth > width)
			{
				x = 0;
				y += Scale(Field::HEIGHT) + gap;
			}
			field->Move(x, y, fieldWidth);
			x += fieldWidth + gap;
		}

		const int button = Scale(100);
		if (fields_.empty() || x + button > width)
		{
			x = 0;
			y += fields_.empty() ? 0 : Scale(Field::HEIGHT) + gap;
		}
		const int buttonTop = fields_.empty() || x == 0 ? y : y + Scale(Field::HEIGHT - ROW);
		MoveWindow(run_, x, buttonTop, button, row, TRUE);
		MoveWindow(mistake_, 0, buttonTop + row + gap / 2, width, row, TRUE);
		InvalidateRect(Handle(), nullptr, TRUE);

		// A form without fields is as high as one with a row of them, so that less moves when another command is chosen
		const int bottom = std::max(buttonTop + row, top + Scale(Field::HEIGHT));
		return command_.name.empty() ? 0 : bottom + gap / 2 + row;
	}

	/** @brief Runs the command, or tells what is wrong with what was entered. */
	void CommandForm::Run()
	{
		auto line = command_.name;
		if (!character_.empty())
			line += L" " + character_;

		// An argument can only be left out if all after it are left out as well
		bool isLeftOut = false;
		for (const auto& field : fields_)
		{
			auto mistake = field->GetMistake();
			const auto value = field->GetValue();
			if (isLeftOut && !value.empty())
				mistake = L"The optional values before this one are needed as well.";
			if (!mistake.empty())
			{
				SetText(mistake_, mistake);
				return;
			}

			isLeftOut = value.empty();
			if (!isLeftOut)
				line += L" " + value;
		}
		SetText(mistake_, L"");

		if (!command_.canBeUndone)
		{
			const auto question = std::format(L"{}\n\nDo you want to run \"{}\"?", command_.description, line);
			if (MessageBoxW(GetAncestor(Handle(), GA_ROOT), question.c_str(), L"FLHook", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
				return;
		}

		AdminConsole::Execute(line);
	}
} // namespace Window

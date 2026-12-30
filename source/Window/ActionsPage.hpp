#pragma once
#include "Window/CommandForm.hpp"
#include "Window/Pages.hpp"

namespace Window
{
	/** @brief A page with a table of characters, and buttons for what can be done with the selected one. The key of each row is the name of the character. */
	class ActionsPage : public Page
	{
		std::vector<HWND> buttons_;
		CommandForm form_;

		/**
		 * @brief Shows the form of a command for the selected character.
		 * @param commandName The name of the command.
		 */
		void Open(const std::wstring& commandName);

		/** @brief Gives the form the room that it needs, and the table the rest. The selected character stays in view. */
		void Arrange();

		/** @brief Switches the buttons on or off when another character is selected. */
		void OnSelect();
		void OnSize(int width, int height) final;

	  protected:
		/** @brief A button that opens the form of a command. */
		struct Action
		{
			const wchar_t* text;
			const wchar_t* command;
		};

		List list_;

		/**
		 * @brief Creates the table and the buttons.
		 * @param columns The columns of the table.
		 * @param actions The buttons.
		 */
		void CreateTable(const std::vector<Column>& columns, std::initializer_list<Action> actions);

		/**
		 * @brief Adds a button that does something else with the selected character. Those that are added before CreateTable are on the left.
		 * @param text The text on the button.
		 * @param handler The function.
		 */
		void AddAction(const std::wstring& text, std::function<void()> handler);

		/**
		 * @brief Moves what is above the table.
		 * @param width The width of the page in pixels.
		 * @return The height that it needs, which is 0 if there is nothing.
		 */
		virtual int ArrangeTop([[maybe_unused]] int width) { return 0; }
	};
} // namespace Window

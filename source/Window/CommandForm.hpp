#pragma once
#include "Window/Field.hpp"
#include "Window/Snapshot.hpp"

namespace Window
{
	/** @brief Has a field for each argument of an admin command, and a button to run it. */
	class CommandForm final : public Panel
	{
		CommandView command_;
		std::wstring character_;
		std::vector<std::unique_ptr<Field>> fields_;
		HWND description_ = nullptr;
		HWND run_ = nullptr;
		HWND mistake_ = nullptr;

		/** @brief Runs the command, or tells what is wrong with what was entered. */
		void Run();
		void OnCreate() override;
		void OnSize(int width, int height) override;

	  public:
		/**
		 * @brief Shows the fields for the arguments of a command.
		 * @param command The command.
		 * @param character The character that the command is about, if the page already knows it.
		 */
		void Show(const CommandView& command, const std::wstring& character = L"");

		/** @brief Removes the fields. */
		void Clear();

		/**
		 * @brief Places the fields next to each other, and below if there is not enough room.
		 * @param width The width of the form in pixels.
		 * @return The height that the form needs for them, which is 0 if no command is shown.
		 */
		int Arrange(int width);

		/**
		 * @brief The command whose fields are shown.
		 * @return The command, which has no name if there is none.
		 */
		const CommandView& GetCommand() const { return command_; }
	};
} // namespace Window

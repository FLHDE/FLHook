#pragma once
#include "Window/Field.hpp"
#include "Window/Snapshot.hpp"

namespace Window
{
	//! Has a field for each argument of an admin command, and a button to run it.
	class CommandForm final : public Panel
	{
		CommandView command_;
		std::wstring character_;
		std::vector<std::unique_ptr<Field>> fields_;
		HWND description_ = nullptr;
		HWND run_ = nullptr;
		HWND mistake_ = nullptr;

		void Run();
		void OnCreate() override;
		void OnSize(int width, int height) override;

	  public:
		//! If a character is given, the form does not ask for it.
		void Show(const CommandView& command, const std::wstring& character = L"");
		void Clear();
		const CommandView& GetCommand() const { return command_; }
	};
} // namespace Window

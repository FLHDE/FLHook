#pragma once
#include "Global.hpp"

class CConsole : public CCmds
{
  public:
	CConsole() { this->rights = RIGHT_SUPERADMIN; };
	EXPORT void DoPrint(const std::string& text) override;
	std::wstring GetAdminName() override;
};

//! The window of the server. It shows what FLHook does, and admins can type commands there.
namespace AdminConsole
{
	extern CConsole admin;

	void Open();
	//! Commands can be typed from now on.
	void StartReading();
	void Close();
	//! Executes the commands that have been typed.
	void ProcessCommands();
} // namespace AdminConsole

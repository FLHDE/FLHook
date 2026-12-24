#pragma once
#include "Global.hpp"

#include <functional>

class CConsole : public CCmds
{
  public:
	CConsole() { this->rights = RIGHT_SUPERADMIN; };
	EXPORT void DoPrint(const std::string& text) override;
	EXPORT void DoPrintError(const std::string& text) override;
	std::wstring GetAdminName() override;
};

//! What FLHook shows to the admins of the server, in its window or, if it has none, in a console. They can type commands there too.
namespace AdminConsole
{
	//! The bits are those of the console of Windows
	enum class Color : ushort
	{
		White = 7,
		StrongGreen = 8 | 2,
		StrongCyan = 8 | 3,
		StrongRed = 8 | 4,
		StrongYellow = 8 | 6,
		StrongWhite = 8 | 7,
	};

	extern CConsole admin;

	void Open();
	void Close();

	// These can be called from any thread

	//! Shows a line. Before the console is open, it is kept until then.
	void Write(Color color, const std::string& text);
	//! Runs a command as if it was typed.
	void Execute(const std::wstring& command);
	//! Runs something on the thread of the game, after the commands that are already waiting.
	void RunLater(std::function<void()> action);

	//! Runs what is waiting. Only for the thread of the game.
	void ProcessCommands();
} // namespace AdminConsole

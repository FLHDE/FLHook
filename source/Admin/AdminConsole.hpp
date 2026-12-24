#pragma once
#include "Global.hpp"

#include <functional>

/** @brief Somebody who types commands on the computer of the server. */
class CConsole : public CCmds
{
  public:
	/** @brief The console may do everything. */
	CConsole() { this->rights = RIGHT_SUPERADMIN; };
	EXPORT void DoPrint(const std::string& text) override;
	EXPORT void DoPrintError(const std::string& text) override;
	std::wstring GetAdminName() override;
};

/** @brief What FLHook shows to the admins of the server, in its window or, if it has none, in a console. They can type commands there too. */
namespace AdminConsole
{
	/** @brief The color of a line. The bits are those of the console of Windows. */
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

	/** @brief Opens the window of FLHook or the text console, and shows the lines that have waited for it. */
	void Open();

	/** @brief Closes the window or the text console. */
	void Close();

	// These can be called from any thread

	/**
	 * @brief Shows a line. Before the console is open, it is kept until then.
	 * @param color The color.
	 * @param text The line.
	 */
	void Write(Color color, const std::string& text);

	/**
	 * @brief Runs a command as if it was typed.
	 * @param command The command with its arguments.
	 */
	void Execute(const std::wstring& command);

	/**
	 * @brief Runs something on the thread of the game, after the commands that are already waiting.
	 * @param action The function that is called.
	 */
	void RunLater(std::function<void()> action);

	/** @brief Runs what is waiting. Only for the thread of the game. */
	void ProcessCommands();
} // namespace AdminConsole

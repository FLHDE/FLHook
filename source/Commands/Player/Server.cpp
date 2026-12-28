#include "Commands/Commands.hpp"
#include "Features/ShutdownTimer.hpp"

/**
 * @brief The command /nextrestart: shows how long it is until the server restarts.
 * @param client The player.
 */
static void UserCmd_NextRestart(ClientId client)
{
	const auto seconds = ShutdownTimer::GetSecondsUntilRestart();
	PrintUserCmdText(client, seconds ? std::format(L"The server restarts in {}.", ShutdownTimer::DescribeTime(*seconds)) : L"The server has no daily restart.");
}

/**
 * @brief The command /flhookinfo: shows the version of FLHook and the running plugins.
 * @param client The player.
 */
static void UserCmd_FLHookInfo(ClientId client)
{
	PrintUserCmdText(client, std::format(L"This server is running FLHook: HD Edition v{}.{}", CURRENT_VERSION.major, CURRENT_VERSION.minor));
	PrintUserCmdText(client, L"Running plugins:");

	bool isRunning = false;
	for (const auto& plugin : PluginManager::ir())
	{
		if (plugin->paused)
			continue;

		isRunning = true;
		PrintUserCmdText(client, std::format(L"- {}", stows(plugin->name)));
	}
	if (!isRunning)
		PrintUserCmdText(client, L"- none -");
}

std::vector<Command> PlayerCommands::Server()
{
	return {
	    PlayerCommand(L"/flhookinfo", L"", UserCmd_FLHookInfo, L"Shows the version of FLHook and the running plugins."),
	    PlayerCommand(L"/nextrestart", L"", UserCmd_NextRestart, L"Shows how long it is until the server restarts."),
	};
}

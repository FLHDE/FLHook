#include "Commands/Commands.hpp"
#include "Features/ShutdownTimer.hpp"

/**
 * @brief The command serverinfo: shows the load of the server, whether there are NPCs, and how long it has been running.
 * @param admin Who has typed the command.
 */
static void ServerInfo(CCmds* admin)
{
	const uint seconds = Hk::Time::GetUptimeInSeconds();
	const uint minutes = seconds / 60;
	const uint hours = minutes / 60;
	const uint days = hours / 24;
	const auto load = CoreGlobals::GetConst()->serverLoadInMs;
	const bool hasNpcs = !CoreGlobals::GetConst()->disableNpcs;

	admin->Print(
	    std::format("serverload={} npcspawn={} uptime={}:{}:{}:{}\nOK\n", load, hasNpcs ? "enabled" : "disabled", days, hours % 24, minutes % 60, seconds % 60),
	    std::format("The load is {} ms. {}The server has been running for {} days, {} hours and {} minutes.",
	        load,
	        hasNpcs ? "" : "There are no NPCs now. ",
	        days,
	        hours % 24,
	        minutes % 60));
}

/**
 * @brief The command shutdown: saves and kicks all players, and shuts the server down.
 * @param admin Who has typed the command.
 * @param minutes How long it waits and warns the players, if at all.
 */
static void Shutdown(CCmds* admin, std::optional<uint> minutes)
{
	if (minutes.value_or(0) == 0)
	{
		admin->Print("Shutting down Server", "The server shuts down now.");
		ShutdownTimer::ShutDownNow();
		return;
	}

	ShutdownTimer::Start(*minutes);
	admin->Print(std::format("The server shuts down in {} minutes. cancelshutdown stops this.", *minutes));
	admin->Ok();
}

/**
 * @brief The command cancelshutdown: stops a shutdown that is still waiting.
 * @param admin Who has typed the command.
 */
static void CancelShutdown(CCmds* admin)
{
	if (ShutdownTimer::Cancel())
		admin->Print("OK", "Cancelled the shutdown.");
	else
		admin->Fail("The server is not about to shut down.");
}

/** @brief The commands about the server. */
std::vector<Command> AdminCommands::Server()
{
	return {
	    AdminCommand(RIGHT_OTHER, L"serverinfo", L"", ServerInfo, L"Shows the load of the server, whether there are NPCs, and how long it has been running."),
	    CannotBeUndone(AdminCommand(RIGHT_SUPERADMIN,
	        L"shutdown",
	        L"[minutes]",
	        Shutdown,
	        L"Saves and kicks all players, and shuts the server down. With a number of minutes, it warns the players and waits that long.")),
	    AdminCommand(RIGHT_SUPERADMIN, L"cancelshutdown", L"", CancelShutdown, L"Stops a shutdown that is still waiting."),
	};
}

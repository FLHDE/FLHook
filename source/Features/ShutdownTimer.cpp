#include "Features/ShutdownTimer.hpp"

namespace ShutdownTimer
{
	static mstime shutdownTime = 0; // 0 if the server is not about to shut down
	static uint nextWarning = 0;    // how many seconds are left then

	//! When to warn the players, in seconds before the shutdown
	constexpr uint WARNINGS[] = {3600, 1800, 900, 600, 300, 120, 60, 30, 10};

	static uint GetNextWarning(uint secondsLeft)
	{
		const auto* warning = std::ranges::find_if(WARNINGS, [secondsLeft](uint time) { return time < secondsLeft; });
		return warning == std::end(WARNINGS) ? 0 : *warning;
	}

	static void Warn(uint secondsLeft)
	{
		const uint minutes = (secondsLeft + 30) / 60;
		const auto time = secondsLeft < 60 ? std::format(L"{} seconds", secondsLeft) : minutes == 1 ? L"1 minute" : std::format(L"{} minutes", minutes);
		Hk::Message::MsgU(std::format(L"The server shuts down in {}.", time));
		nextWarning = GetNextWarning(secondsLeft);
	}

	void ShutDownNow()
	{
		shutdownTime = 0;

		PlayerData* player = nullptr;
		while ((player = Players.traverse_active(player)))
		{
			Hk::Player::SaveChar(player->iOnlineId);
			Hk::Player::Kick(player->iOnlineId);
		}

		PostMessageA(GetFLServerHwnd(), WM_CLOSE, 0, 0);
	}

	void Start(uint minutes)
	{
		shutdownTime = Hk::Time::GetUnixMiliseconds() + static_cast<mstime>(minutes) * 60'000;
		Warn(minutes * 60);
	}

	bool Cancel()
	{
		if (!shutdownTime)
			return false;

		shutdownTime = 0;
		Hk::Message::MsgU(L"The server does not shut down after all.");
		return true;
	}

	std::optional<uint> GetSecondsLeft()
	{
		if (!shutdownTime)
			return std::nullopt;

		const auto time = Hk::Time::GetUnixMiliseconds();
		return shutdownTime > time ? static_cast<uint>((shutdownTime - time + 999) / 1000) : 0;
	}

	void Check()
	{
		const auto secondsLeft = GetSecondsLeft();
		if (!secondsLeft)
			return;

		if (*secondsLeft == 0)
			ShutDownNow();
		else if (*secondsLeft <= nextWarning)
			Warn(*secondsLeft);
	}
} // namespace ShutdownTimer

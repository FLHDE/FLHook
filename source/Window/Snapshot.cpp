#include "Window/Snapshot.hpp"

namespace Window
{
	std::shared_ptr<const Snapshot> TakeSnapshot()
	{
		const auto* globals = CoreGlobals::c();

		auto snapshot = std::make_shared<Snapshot>();
		snapshot->loadInMs = globals->serverLoadInMs;
		snapshot->playerCount = globals->playerCount;
		snapshot->maxPlayers = Players.GetMaxPlayerCount();
		snapshot->npcsDisabled = globals->disableNpcs;
		snapshot->uptimeInSeconds = Hk::Time::GetUptimeInSeconds();
		return snapshot;
	}
} // namespace Window

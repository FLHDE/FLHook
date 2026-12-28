#pragma once

// What FLHook keeps about the server while it runs

#include <FLHook/Data/Bases.hpp>
#include <FLHook/Export.hpp>
#include <FLHook/Singleton.hpp>
#include <FLHook/Types.hpp>

#include <list>
#include <memory>
#include <string>

/** @brief What FLHook knows about the server. */
struct DLL CoreGlobals : Singleton<CoreGlobals>
{
	uint damageToClientId = 0;

	bool messageSystem = false;
	bool messageUniverse = false;

	std::string accountsPath;

	uint serverLoadInMs = 0;
	uint playerCount = 0;
	bool disableNpcs = false;

	std::list<BaseInfo> allBases;

	bool flhookReady = false;
};

namespace IServerImplHook
{
	/** @brief What is known about a message while the server handles it. */
	struct SubmitData
	{
		bool inSubmitChat = false;
		uint client = 0; // who has written it, or 0 for the console
		std::wstring characterName;
	};
	const DLL extern std::unique_ptr<SubmitData> chatData;
} // namespace IServerImplHook

DLL extern bool nonGunHitsBase;
DLL extern float lastHitPoints;

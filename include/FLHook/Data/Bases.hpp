#pragma once

#include <FLHook/Types.hpp>

#include <list>
#include <string>

/** @brief Something that a base sells. */
struct DataMarketItem
{
	uint archId;
	float reputation;
};

/** @brief What is known about a base. */
struct BaseInfo
{
	uint baseId = 0;
	std::string baseName;
	uint objectId = 0;
	bool isDestroyed = false;
	std::list<DataMarketItem> marketMisc;
};

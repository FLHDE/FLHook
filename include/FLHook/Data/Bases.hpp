#pragma once

#include <FLHook/Types.hpp>

#include <list>
#include <string>

/** @brief Something that a base sells. */
struct DataMarketItem
{
	uint iArchId;
	float fRep;
};

/** @brief What is known about a base. */
struct BaseInfo
{
	uint baseId = 0;
	std::string scBasename;
	uint iObjectId = 0;
	bool bDestroyed = false;
	std::list<DataMarketItem> lstMarketMisc;
};

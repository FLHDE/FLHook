#pragma once

#include <FLHook/Types.hpp>

#include <list>
#include <string>

struct DataMarketItem
{
	uint iArchId;
	float fRep;
};

struct BaseInfo
{
	uint baseId = 0;
	std::string scBasename;
	uint iObjectId = 0;
	bool bDestroyed = false;
	std::list<DataMarketItem> lstMarketMisc;
};

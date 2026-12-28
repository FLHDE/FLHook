#include "Data/Bases.hpp"

/** @brief Finds all bases, and loads the systems that they are in. */
void LoadBases()
{
	CoreGlobals::Get()->allBases.clear();
	const Universe::IBase* base = Universe::GetFirstBase();
	while (base)
	{
		BaseInfo info;
		info.isDestroyed = false;
		info.objectId = base->lSpaceObjId;
		info.baseName = CallVirtual<const char*>(4, base);
		info.baseId = CreateID(info.baseName.c_str());
		CoreGlobals::Get()->allBases.push_back(info);
		pub::System::LoadSystem(base->systemId);

		base = Universe::GetNextBase();
	}
}

/** @brief Reads which goods the bases sell and buy, and at which price. */
bool LoadBaseMarket()
{
	INI_Reader ini;

	if (!ini.open(DataManager::Get()->GetPath("equipment\\market_misc.ini").c_str(), false))
		return false;

	while (ini.read_header())
	{
		if (!ini.is_header("BaseGood"))
			continue;
		if (!ini.read_value())
			continue;
		if (!ini.is_value("base"))
			continue;

		const char* baseName = ini.get_value_string();
		BaseInfo* foundBase = nullptr;
		for (auto& base : CoreGlobals::Get()->allBases)
		{
			if (!ToLower(base.baseName).compare(ToLower(baseName)))
			{
				foundBase = &base;
				break;
			}
		}

		if (!foundBase)
			continue;

		ini.read_value();

		foundBase->marketMisc.clear();
		if (!ini.is_value("MarketGood"))
			continue;

		do
		{
			DataMarketItem item {};
			const char* equipmentName = ini.get_value_string(0);
			item.archId = CreateID(equipmentName);
			item.reputation = ini.get_value_float(2);
			foundBase->marketMisc.push_back(item);
		} while (ini.read_value());
	}

	ini.close();
	return true;
}

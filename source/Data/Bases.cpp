#include "Data/Bases.hpp"

void LoadBases()
{
	CoreGlobals::i()->allBases.clear();
	Universe::IBase* base = Universe::GetFirstBase();
	while (base)
	{
		BaseInfo bi;
		bi.bDestroyed = false;
		bi.iObjectId = base->lSpaceObjId;
		char const* szBaseName = "";
		__asm {
            pushad
            mov ecx, [base]
            mov eax, [base]
            mov eax, [eax]
            call [eax+4]
            mov [szBaseName], eax
            popad
		}

		bi.scBasename = szBaseName;
		bi.baseId = CreateID(szBaseName);
		CoreGlobals::i()->allBases.push_back(bi);
		pub::System::LoadSystem(base->systemId);

		base = Universe::GetNextBase();
	}
}

bool LoadBaseMarket()
{
	INI_Reader ini;

	if (!ini.open("..\\data\\equipment\\market_misc.ini", false))
		return false;

	while (ini.read_header())
	{
		if (!ini.is_header("BaseGood"))
			continue;
		if (!ini.read_value())
			continue;
		if (!ini.is_value("base"))
			continue;

		const char* szBaseName = ini.get_value_string();
		BaseInfo* biBase = nullptr;
		for (auto& base : CoreGlobals::i()->allBases)
		{
			if (!ToLower(base.scBasename).compare(ToLower(szBaseName)))
			{
				biBase = &base;
				break;
			}
		}

		if (!biBase)
			continue; // base not found

		ini.read_value();

		biBase->lstMarketMisc.clear();
		if (!ini.is_value("MarketGood"))
			continue;

		do
		{
			DataMarketItem mi {};
			const char* szEquipName = ini.get_value_string(0);
			mi.iArchId = CreateID(szEquipName);
			mi.fRep = ini.get_value_float(2);
			biBase->lstMarketMisc.push_back(mi);
		} while (ini.read_value());
	}

	ini.close();
	return true;
}

#include "Global.hpp"

// The texts of the game, which are in the DLLs that freelancer.ini lists

namespace Hk::Message
{
	static std::vector<HINSTANCE> vDLLs;

	void UnloadStringDLLs()
	{
		for (auto* dll : vDLLs)
			FreeLibrary(dll);
		vDLLs.clear();
	}

	void LoadStringDLLs()
	{
		UnloadStringDLLs();

		HINSTANCE hDLL = LoadLibraryEx("resources.dll", nullptr,
		    LOAD_LIBRARY_AS_DATAFILE); // typically resources.dll
		if (hDLL)
			vDLLs.push_back(hDLL);

		INI_Reader ini;
		if (ini.open("freelancer.ini", false))
		{
			while (ini.read_header())
			{
				if (ini.is_header("Resources"))
				{
					while (ini.read_value())
					{
						if (ini.is_value("DLL"))
						{
							hDLL = LoadLibraryEx(ini.get_value_string(0), nullptr, LOAD_LIBRARY_AS_DATAFILE);
							if (hDLL)
								vDLLs.push_back(hDLL);
						}
					}
				}
			}
			ini.close();
		}
	}

	std::wstring GetWStringFromIdS(uint iIdS)
	{
		if (wchar_t wszBuf[1024]; iIdS >> 16 < vDLLs.size() && LoadStringW(vDLLs[iIdS >> 16], iIdS & 0xFFFF, wszBuf, 1024))
			return wszBuf;
		return L"";
	}

	std::wstring GetItemName(uint archId)
	{
		const auto* item = Archetype::GetEquipment(archId);
		return item ? GetWStringFromIdS(item->iIdsName) : L"";
	}

	std::wstring GetFactionName(const std::wstring& nickname)
	{
		uint faction = 0;
		uint name = 0;
		pub::Reputation::GetReputationGroup(faction, wstos(nickname).c_str());
		pub::Reputation::GetGroupName(faction, name);
		const auto text = GetWStringFromIdS(name);
		return text.empty() ? nickname : text;
	}

	std::wstring GetSystemName(const std::wstring& nickname)
	{
		uint systemId = 0;
		pub::GetSystemID(systemId, wstos(nickname).c_str());
		const auto* system = Universe::get_system(systemId);
		const auto text = system ? GetWStringFromIdS(system->strid_name) : L"";
		return text.empty() ? nickname : text;
	}

	void ForEachString(const std::function<void(uint id, const std::wstring& text)>& function)
	{
		// The texts are stored in blocks, whose names are numbers starting with 1
		constexpr uint BLOCK_SIZE = 16;

		for (uint dll = 0; dll < vDLLs.size(); dll++)
		{
			const auto readBlock = [&function, dll](uint block) {
				for (uint id = (block - 1) * BLOCK_SIZE; id < block * BLOCK_SIZE; id++)
				{
					if (const auto text = GetWStringFromIdS(dll << 16 | id); !text.empty())
						function(dll << 16 | id, text);
				}
			};
			using ReadBlock = decltype(readBlock);
			const auto onBlock = [](HMODULE, LPCWSTR, LPWSTR name, LONG_PTR parameter) -> BOOL {
				if (IS_INTRESOURCE(name))
					(*reinterpret_cast<ReadBlock*>(parameter))(reinterpret_cast<UINT_PTR>(name) & 0xFFFF);
				return TRUE;
			};
			EnumResourceNamesW(vDLLs[dll], MAKEINTRESOURCEW(6), onBlock, reinterpret_cast<LONG_PTR>(&readBlock)); // 6 is RT_STRING
		}
	}
} // namespace Hk::Message

#include "Global.hpp"

// The texts of the game, which are in the DLLs that freelancer.ini lists

namespace Hk::Message
{
	static std::vector<HINSTANCE> dlls;

	/** @brief Frees the DLLs with the texts of the game. */
	void UnloadStringDLLs()
	{
		for (auto* dll : dlls)
			FreeLibrary(dll);
		dlls.clear();
	}

	/** @brief Loads the DLLs with the texts of the game. */
	void LoadStringDLLs()
	{
		UnloadStringDLLs();

		HINSTANCE dll = LoadLibraryEx("resources.dll", nullptr,
		    LOAD_LIBRARY_AS_DATAFILE); // typically resources.dll
		if (dll)
			dlls.push_back(dll);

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
							dll = LoadLibraryEx(ini.get_value_string(0), nullptr, LOAD_LIBRARY_AS_DATAFILE);
							if (dll)
								dlls.push_back(dll);
						}
					}
				}
			}
			ini.close();
		}
	}

	/** @brief Finds a text of the game. */
	std::wstring GetWStringFromIdS(uint stringId)
	{
		if (wchar_t buffer[1024]; stringId >> 16 < dlls.size() && LoadStringW(dlls[stringId >> 16], stringId & 0xFFFF, buffer, 1024))
			return buffer;
		return L"";
	}

	/** @brief Finds what players call a good or a piece of equipment. */
	std::wstring GetItemName(uint archId)
	{
		const auto* item = Archetype::GetEquipment(archId);
		return item ? GetWStringFromIdS(item->iIdsName) : L"";
	}

	/** @brief Finds what players call a faction. */
	std::wstring GetFactionName(const std::wstring& nickname)
	{
		uint faction = 0;
		uint name = 0;
		pub::Reputation::GetReputationGroup(faction, ToNarrow(nickname).c_str());
		pub::Reputation::GetGroupName(faction, name);
		const auto text = GetWStringFromIdS(name);
		return text.empty() ? nickname : text;
	}

	/** @brief Finds what players call a system. */
	std::wstring GetSystemName(const std::wstring& nickname)
	{
		uint systemId = 0;
		pub::GetSystemID(systemId, ToNarrow(nickname).c_str());
		const auto* system = Universe::get_system(systemId);
		const auto text = system ? GetWStringFromIdS(system->strid_name) : L"";
		return text.empty() ? nickname : text;
	}

	/** @brief Calls a function for each text of the game. */
	void ForEachString(const std::function<void(uint id, const std::wstring& text)>& function)
	{
		// The texts are stored in blocks, whose names are numbers starting with 1
		constexpr uint BLOCK_SIZE = 16;

		for (uint dll = 0; dll < dlls.size(); dll++)
		{
			const auto readBlock = [&function, dll](uint block) {
				for (uint id = (block - 1) * BLOCK_SIZE; id < block * BLOCK_SIZE; id++)
				{
					if (const auto text = GetWStringFromIdS(dll << 16 | id); !text.empty())
						function(dll << 16 | id, text);
				}
			};
			using ReadBlock = decltype(readBlock);
			const auto onBlock = [](HMODULE, LPCWSTR, LPWSTR name, LONG_PTR parameter) {
				if (IS_INTRESOURCE(name))
					(*reinterpret_cast<ReadBlock*>(parameter))(reinterpret_cast<UINT_PTR>(name) & 0xFFFF);
				return TRUE;
			};
			EnumResourceNamesW(dlls[dll], MAKEINTRESOURCEW(6), onBlock, reinterpret_cast<LONG_PTR>(&readBlock)); // 6 is RT_STRING
		}
	}
} // namespace Hk::Message

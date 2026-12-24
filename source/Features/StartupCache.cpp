#include "Features/StartupCache.hpp"
#include <FLHook/Hooks/PatchList.hpp>

namespace StartupCache
{
	// What is only changed while the server starts
	static PatchList patches;

	static int chars_loaded = 0;

	// The function of server.dll that reads a name
	using _ReadCharacterName = int(__stdcall*)(const char* filename, st6::wstring* str);
	_ReadCharacterName ReadCharName;

	// The names of the characters, by the folder and the file
	static std::map<std::string, std::wstring> cache;

	/**
	 * @brief Replaces the function of server.dll that reads the name of a character from its file, which is slow. Names that are in the cache don't need the
	 * file.
	 * @param filename The path of the file.
	 * @param str Receives the name.
	 * @return 1 if it worked.
	 */
	static int __stdcall Cb_ReadCharacterName(const char* filename, st6::wstring* str)
	{
		Console::ConDebug("Read character - " + std::string(filename));

		std::string acc_path(&filename[CoreGlobals::c()->accPath.length()]);
		if (auto i = cache.find(acc_path); i != cache.end())
		{
			*str = st6::wstring(ToUShort(i->second.c_str()));
			return 1;
		}

		ReadCharName(filename, str);
		cache[acc_path] = ToWChar(str->c_str());
		return 1;
	}

	/** @brief An entry in the file with the names. */
	struct NameInfo
	{
		char acc_path[27]; // folder (11), slash, file (11), ".fl" and the end of the text
		wchar_t name[25];  // up to 24 letters, and the end of the text
	};

	/** @brief Reads the cache from its file. */
	static void LoadCache()
	{
		std::string scPath = CoreGlobals::c()->accPath + "namecache.bin";

		Console::ConInfo("Loading character name cache");
		FILE* file = nullptr;
		fopen_s(&file, scPath.c_str(), "rb");
		if (file)
		{
			NameInfo ni {};
			while (fread(&ni, sizeof(NameInfo), 1, file))
			{
				std::string acc_path(ni.acc_path);
				std::wstring name(ni.name);
				cache[acc_path] = name;
			}
			fclose(file);
		}
		Console::ConInfo(std::format("Loaded {} names", cache.size()));
	}

	/** @brief Writes the cache to its file. */
	static void SaveCache()
	{
		std::string scPath = CoreGlobals::c()->accPath + "namecache.bin";

		FILE* file = nullptr;
		fopen_s(&file, scPath.c_str(), "wb");
		if (file)
		{
			Console::ConInfo("Saving character name cache");
			for (const auto& [charPath, charName] : cache)
			{
				NameInfo ni {};
				memset(&ni, 0, sizeof(ni));
				strncpy_s(ni.acc_path, 27, charPath.c_str(), charPath.size());
				wcsncpy_s(ni.name, 25, charName.c_str(), charName.size());
				if (!fwrite(&ni, sizeof(NameInfo), 1, file))
				{
					Console::ConErr("Saving character name cache failed");
					break;
				}
			}
			fclose(file);
			Console::ConInfo(std::format("Saved {} names", cache.size()));
		}

		cache.clear();
	}

	void Init()
	{
		// Skip the search for the files that mark admins and banned accounts: pop the registers, restore esp, ret 4
		patches.Write(SRV_ADDR(0x76B3E), {0x5F, 0x5E, 0x5D, 0x5B, 0x81, 0xC4, 0x08, 0x11, 0x00, 0x00, 0xC2, 0x04, 0x00});

		// Read the names of characters from the cache
		patches.ReplaceCall(SRV_ADDR(0x717BE), Cb_ReadCharacterName, &ReadCharName);

		LoadCache();
	}

	void Done()
	{
		SaveCache();
		patches.Undo();
	}
} // namespace StartupCache

#include "Features/StartupCache.hpp"
#include <FLHook/Hooks/PatchList.hpp>

namespace StartupCache
{
	// What is only changed while the server starts
	static PatchList patches;

	static int charactersLoaded = 0;

	// The function of server.dll that reads a name
	using ReadCharacterNameFunction = int(__stdcall*)(const char* filename, st6::wstring* name);
	ReadCharacterNameFunction readCharacterName;

	// The names of the characters, by the folder and the file
	static std::map<std::string, std::wstring> cache;

	/**
	 * @brief Replaces the function of server.dll that reads the name of a character from its file, which is slow. Names that are in the cache don't need the
	 * file.
	 * @param filename The path of the file.
	 * @param name Receives the name.
	 * @return 1 if it worked.
	 */
	static int __stdcall ReadCachedCharacterName(const char* filename, st6::wstring* name)
	{
		Console::ConDebug("Read character - " + std::string(filename));

		std::string characterPath(&filename[CoreGlobals::GetConst()->accountsPath.length()]);
		if (auto i = cache.find(characterPath); i != cache.end())
		{
			*name = st6::wstring(ToUShort(i->second.c_str()));
			return 1;
		}

		readCharacterName(filename, name);
		cache[characterPath] = ToWChar(name->c_str());
		return 1;
	}

	/** @brief An entry in the file with the names. */
	struct NameInfo
	{
		char characterPath[27]; // folder (11), slash, file (11), ".fl" and the end of the text
		wchar_t name[25];       // up to 24 letters, and the end of the text
	};

	/** @brief Reads the cache from its file. */
	static void LoadCache()
	{
		std::string path = CoreGlobals::GetConst()->accountsPath + "namecache.bin";

		Console::ConInfo("Loading character name cache");
		FILE* file = nullptr;
		fopen_s(&file, path.c_str(), "rb");
		if (file)
		{
			NameInfo entry {};
			while (fread(&entry, sizeof(NameInfo), 1, file))
			{
				std::string characterPath(entry.characterPath);
				std::wstring name(entry.name);
				cache[characterPath] = name;
			}
			fclose(file);
		}
		Console::ConInfo(std::format("Loaded {} names", cache.size()));
	}

	/** @brief Writes the cache to its file. */
	static void SaveCache()
	{
		std::string path = CoreGlobals::GetConst()->accountsPath + "namecache.bin";

		FILE* file = nullptr;
		fopen_s(&file, path.c_str(), "wb");
		if (file)
		{
			Console::ConInfo("Saving character name cache");
			for (const auto& [characterPath, characterName] : cache)
			{
				NameInfo entry {};
				memset(&entry, 0, sizeof(entry));
				strncpy_s(entry.characterPath, 27, characterPath.c_str(), characterPath.size());
				wcsncpy_s(entry.name, 25, characterName.c_str(), characterName.size());
				if (!fwrite(&entry, sizeof(NameInfo), 1, file))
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

	/** @brief Makes the start of the server faster. */
	void Init()
	{
		// Skip the search for the files that mark admins and banned accounts: pop the registers, restore esp, ret 4
		patches.Write(SRV_ADDR(0x76B3E), {0x5F, 0x5E, 0x5D, 0x5B, 0x81, 0xC4, 0x08, 0x11, 0x00, 0x00, 0xC2, 0x04, 0x00});

		// Read the names of characters from the cache
		patches.ReplaceCall(SRV_ADDR(0x717BE), ReadCachedCharacterName, &readCharacterName);

		LoadCache();
	}

	/** @brief Undoes this after the start of the server, and saves the cache. */
	void Done()
	{
		SaveCache();
		patches.Undo();
	}
} // namespace StartupCache

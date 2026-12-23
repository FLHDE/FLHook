#include "Hooks/PatchList.hpp"

namespace StartupCache
{
	// What is only changed while the server starts
	static PatchList patches;

	// The number of characters loaded.
	static int chars_loaded = 0;

	// The original function read charname function
	using _ReadCharacterName = int(__stdcall*)(const char* filename, st6::wstring* str);
	_ReadCharacterName ReadCharName;

	// map of acc_char_path to char name
	static std::map<std::string, std::wstring> cache;

	static std::string scBaseAcctPath;

	// length of the user data path + accts\multiplayer to remove so that
	// we can search only for the acc_char_path
	static int acc_path_prefix_length = 0;

	// A fast alternative to the built in read character name function in server.dll
	static int __stdcall Cb_ReadCharacterName(const char* filename, st6::wstring* str)
	{
		Console::ConDebug("Read character - " + std::string(filename));

		// If this account/charfile can be found in the character return
		// then name immediately.
		std::string acc_path(&filename[acc_path_prefix_length]);
		if (auto i = cache.find(acc_path); i != cache.end())
		{
			*str = st6::wstring(ToUShort(i->second.c_str()));
			return 1;
		}

		// Otherwise use the original FL function to load the char name
		// and cache the result and report that this is an uncached file
		ReadCharName(filename, str);
		cache[acc_path] = ToWChar(str->c_str());
		return 1;
	}

	struct NameInfo
	{
		char acc_path[27]; // accdir(11)/charfile(11).fl + terminator
		wchar_t name[25];  // max name is 24 chars + terminator
	};

	static void LoadCache()
	{
		// Open the name cache file and load it into memory.
		std::string scPath = scBaseAcctPath + "namecache.bin";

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

	static void SaveCache()
	{
		// Save the name cache file
		std::string scPath = scBaseAcctPath + "namecache.bin";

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

	// Call from Startup
	void Init()
	{
		// Skip the search for the files that mark admins and banned accounts: pop the registers, restore esp, ret 4
		patches.Write(SRV_ADDR(0x76B3E), {0x5F, 0x5E, 0x5D, 0x5B, 0x81, 0xC4, 0x08, 0x11, 0x00, 0x00, 0xC2, 0x04, 0x00});

		// Read the names of characters from the cache
		patches.ReplaceCall(SRV_ADDR(0x717BE), Cb_ReadCharacterName, &ReadCharName);

		// Calculate our base path
		char szDataPath[MAX_PATH];
		GetUserDataPath(szDataPath);
		scBaseAcctPath = std::string(szDataPath) + "\\Accts\\MultiPlayer\\";
		acc_path_prefix_length = scBaseAcctPath.length();

		// Load the cache
		LoadCache();
	}

	// Call from Startup_AFTER
	void Done()
	{
		SaveCache();
		patches.Undo();
	}
} // namespace StartupCache

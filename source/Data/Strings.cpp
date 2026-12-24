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
} // namespace Hk::Message

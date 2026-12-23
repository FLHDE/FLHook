#include "Hooks/Engine/Engine.hpp"
#include "Helpers/Helpers.hpp"

/* The game writes the character files itself. This adds the [flhook] section with what FLHook and the plugins have stored. */
namespace IEngineHook
{
	static PlayerData* CurrPlayer;
	FARPROC g_OldUpdateFile;

	int __stdcall UpdateFile(char* filename, const wchar_t* savetime, int b)
	{
		// Call the original save charfile function
		int retv = 0;
		if (!CurrPlayer || !filename || !g_OldUpdateFile)
			return 0;

		__asm {
			pushad
			mov ecx, [CurrPlayer]
			push b
			push savetime
			push filename
			mov eax, g_OldUpdateFile
			call eax
			mov retv, eax
			popad
		}

		// Readd the flhook section.
		// This runs inside a native FLServer callback, so nothing may escape here.
		if (retv)
		{
			try
			{
				ClientId client = CurrPlayer->iOnlineId;
				if (!Hk::Client::IsValidClientID(client))
					return retv;

				const std::string path = Hk::Client::GetAccountFolder(Players[client].Account) + filename;

				const bool encryptFiles = !FLHookConfig::c()->general.disableCharfileEncryption;

				std::fstream saveFile;
				std::string data;
				if (encryptFiles)
				{
					saveFile.open(path, std::ios::ate | std::ios::in | std::ios::out | std::ios::binary);
					if (!saveFile.is_open())
						return retv;

					// Copy old version that we plan to rewrite.
					// tellg() returns pos_type(-1) if the stream failed. Casting
					// that to a size_t yields SIZE_MAX, which makes the
					// std::string below throw std::length_error("string too long").
					const std::streampos endPos = saveFile.tellg();
					if (endPos == std::streampos(-1))
						return retv;

					const size_t size = static_cast<size_t>(endPos);
					std::string buffer(size, ' ');
					saveFile.seekg(0);
					saveFile.read(buffer.data(), size);

					// Reset the file pointer so we can start overwriting
					saveFile.seekg(0);
					buffer = FlcDecode(buffer);
					buffer += Hk::Ini::GetSavedLines(client);
					data = FlcEncode(buffer);
				}
				else
				{
					saveFile.open(path, std::ios::app | std::ios::binary);
					if (!saveFile.is_open())
						return retv;

					data = Hk::Ini::GetSavedLines(client);
				}

				saveFile.write(data.data(), data.size());
				saveFile.close();
			}
			catch (...)
			{
				return retv;
			}
		}

		return retv;
	}

	__declspec(naked) void Naked__UpdateFile()
	{
		__asm {
        mov CurrPlayer, ecx
        jmp UpdateFile
		}
	}
} // namespace IEngineHook

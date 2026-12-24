#include "Hooks/Engine/Engine.hpp"
#include "Helpers/Helpers.hpp"

/* The game writes the character files itself. This adds the [flhook] section with what FLHook and the plugins have stored. */
namespace IEngineHook
{
	FARPROC g_OldUpdateFile;

	int __fastcall UpdateFile(PlayerData* player, void*, char* filename, const wchar_t* savetime, int b)
	{
		if (!player || !filename || !g_OldUpdateFile)
			return 0;

		// Call the original save charfile function
		const int retv = CallMember<int>(g_OldUpdateFile, player, filename, savetime, b);

		// Readd the flhook section.
		// This runs inside a native FLServer callback, so nothing may escape here.
		if (retv)
		{
			try
			{
				ClientId client = player->iOnlineId;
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
} // namespace IEngineHook

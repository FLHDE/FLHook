#include "Hooks/Engine/Engine.hpp"
#include "Helpers/Helpers.hpp"

/** @brief The game writes the character files itself. This adds the [flhook] section with what FLHook and the plugins have stored. */
namespace IEngineHook
{
	FARPROC originalUpdateFile;

	/** @brief Replaces the function that saves a character. */
	int __fastcall UpdateFile(PlayerData* player, void*, char* filename, const wchar_t* saveTime, int unknown)
	{
		if (!player || !filename || !originalUpdateFile)
			return 0;

		const int result = CallMember<int>(originalUpdateFile, player, filename, saveTime, unknown);

		// Add the section again, which the server has not saved. The server has called this, so no exception may get out of it.
		if (result)
		{
			try
			{
				ClientId client = player->iOnlineId;
				if (!Hk::Client::IsValidClientID(client))
					return result;

				const std::string path = Hk::Client::GetAccountFolder(Players[client].Account) + filename;

				const bool encryptFiles = !FLHookConfig::GetConst()->general.disableCharfileEncryption;

				std::fstream saveFile;
				std::string data;
				if (encryptFiles)
				{
					saveFile.open(path, std::ios::ate | std::ios::in | std::ios::out | std::ios::binary);
					if (!saveFile.is_open())
						return result;

					// The file is read first, because all of it is written again. tellg returns -1 if it can't be read, which would be an enormous size.
					const std::streampos endPos = saveFile.tellg();
					if (endPos == std::streampos(-1))
						return result;

					const auto size = static_cast<size_t>(endPos);
					std::string buffer(size, ' ');
					saveFile.seekg(0);
					saveFile.read(buffer.data(), size);

					saveFile.seekg(0);
					buffer = FlcDecode(buffer);
					buffer += Hk::Ini::GetSavedLines(client);
					data = FlcEncode(buffer);
				}
				else
				{
					saveFile.open(path, std::ios::app | std::ios::binary);
					if (!saveFile.is_open())
						return result;

					data = Hk::Ini::GetSavedLines(client);
				}

				saveFile.write(data.data(), data.size());
				saveFile.close();
			}
			catch (...)
			{
				return result;
			}
		}

		return result;
	}
} // namespace IEngineHook

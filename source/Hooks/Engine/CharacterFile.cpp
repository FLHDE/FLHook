#include "Hooks/Engine/Engine.hpp"
#include "Helpers/Helpers.hpp"

/** @brief How often FLHook tries again if another program uses a file, and how many milliseconds it waits before that. The server stands still meanwhile. */
constexpr int ATTEMPTS = 20;
constexpr DWORD PAUSE = 10;

/**
 * @brief The game writes the character files itself. This adds the [flhook] section with what FLHook and the plugins have stored, and makes sure that the file
 * is really replaced. The game first writes a file for all characters, temp.fl, deletes the old file of the character, and gives the new one its name.
 */
namespace IEngineHook
{
	FARPROC originalUpdateFile;
	static uint savedClient = 0; // whose character the game is saving at the moment

	/**
	 * @brief Tries something with a file again for a moment. Virus scanners, for example, like to open files that have just been written.
	 * @param action Does it, and returns true if it worked.
	 * @return True if it worked in the end.
	 */
	static bool TryForAMoment(const std::function<bool()>& action)
	{
		for (int attempt = 1; !action(); attempt++)
		{
			if (attempt == ATTEMPTS)
				return false;
			Sleep(PAUSE);
		}
		return true;
	}

	/**
	 * @brief Adds what FLHook and the plugins have stored for a character, because the server does not save it.
	 * @param path The file.
	 * @param client The player.
	 * @return False if another program uses the file, or if the disk is full.
	 */
	static bool AddSavedLines(const std::string& path, ClientId client)
	{
		std::fstream file;
		const auto open = [&file, &path](std::ios::openmode mode) {
			return TryForAMoment([&] {
				file.open(path, mode | std::ios::binary);
				return file.is_open();
			});
		};

		std::string data = Hk::Ini::GetSavedLines(client);
		if (FLHookConfig::GetConst()->general.disableCharfileEncryption)
		{
			if (!open(std::ios::app))
				return false;
		}
		else
		{
			if (!open(std::ios::ate | std::ios::in | std::ios::out))
				return false;

			// The file is read first, because all of it is written again. tellg returns -1 if it can't be read, which would be an enormous size.
			const std::streampos end = file.tellg();
			if (end == std::streampos(-1))
				return false;

			std::string buffer(static_cast<size_t>(end), ' ');
			file.seekg(0);
			file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
			file.seekg(0);
			buffer = FlcDecode(buffer) + data;
			data = FlcEncode(buffer);
		}
		file.write(data.data(), static_cast<std::streamsize>(data.size()));
		file.close();
		return file.good();
	}

	/** @brief Replaces the function that saves a character. */
	int __fastcall UpdateFile(PlayerData* player, void*, char* filename, const wchar_t* saveTime, int unknown)
	{
		if (!player || !filename || !originalUpdateFile)
			return 0;

		savedClient = player->iOnlineId;
		const int result = CallMember<int>(originalUpdateFile, player, filename, saveTime, unknown);
		savedClient = 0;
		return result;
	}

	/** @brief Opens the file into which the game writes a character. */
	FILE* __cdecl OpenNewCharacterFile(const char* path, const char* mode)
	{
		// The game writes and closes the file with the same old library
		const auto open = *reinterpret_cast<decltype(&fopen)*>(SRV_ADDR(0x84BD8));
		FILE* file = nullptr;
		if (!TryForAMoment([&] { return (file = open(path, mode)) != nullptr; }))
			AddLog(LogType::Normal, LogLevel::Err, std::format("A character could not be saved. Another program uses {}.", path));
		return file;
	}

	/** @brief Completes the new file of a character, and puts it in the place of the old one. */
	int __cdecl ReplaceCharacterFile(const char* newFile, const char* characterFile)
	{
		// The server has called this, so no exception may get out of it
		try
		{
			if ((!Hk::Client::IsValidClientID(savedClient) || AddSavedLines(newFile, savedClient)) &&
			    TryForAMoment([&] { return MoveFileExA(newFile, characterFile, MOVEFILE_REPLACE_EXISTING) != FALSE; }))
				return 0;

			AddLog(LogType::Normal, LogLevel::Err, std::format("A character could not be saved. Another program uses {}, or the disk is full.", characterFile));
		}
		catch (const std::exception& exception)
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("A character could not be saved: {}", exception.what()));
		}
		return -1;
	}
} // namespace IEngineHook

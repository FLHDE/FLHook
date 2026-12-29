#include <FLHook/Hooks/PatchList.hpp>
#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	/** @brief Finds the file of a character, which is the active one if the player is given by client ID. */
	cpp::result<std::string, Error> GetCharFilePath(const PlayerRef& player)
	{
		const auto account = Hk::Client::ExtractAccount(player);
		if (account.has_error() || !account.value())
			return cpp::fail(Error::CharacterDoesNotExist);

		const auto file = Hk::Client::GetCharFileName(player);
		if (file.has_error())
			return cpp::fail(file.error());

		std::string path = Hk::Client::GetAccountFolder(account.value()) + ToNarrow(file.value()) + ".fl";
		if (!std::filesystem::exists(path))
			return cpp::fail(Error::CharacterDoesNotExist);

		return path;
	}

	/** @brief Reads the file of a character. */
	cpp::result<std::list<std::wstring>, Error> ReadCharFile(const PlayerRef& player)
	{
		return ReadFromCharFile(player, [](const std::string& file) {
			std::list<std::wstring> lines;
			std::ifstream input(file);
			for (std::string line; getline(input, line);)
				lines.emplace_back(ToWide(line));
			return lines;
		});
	}

	/** @brief Replaces the file of a character. */
	cpp::result<void, Error> WriteCharFile(const PlayerRef& player, std::wstring data)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX)
		{
			return cpp::fail(Error::InvalidClientId);
		}

		const auto file = GetCharFilePath(player);
		if (file.has_error())
			return cpp::fail(file.error());

		const std::string& characterFile = file.value();
		const bool encode = Hk::Client::IsEncoded(characterFile);
		const std::string fileToWrite = encode ? characterFile + ".ini" : characterFile;

		std::ofstream output;
		output.open(fileToWrite.c_str(), std::ios_base::out);
		if (!output.is_open())
			return cpp::fail(Error::UnknownError);

		size_t end = 0;
		while ((end = data.find(L"\\n")) != -1)
		{
			std::wstring line = data.substr(0, end);
			output << ToNarrow(line) << '\n';
			data.erase(0, end + 2);
		}

		if (!data.empty())
			output << ToNarrow(data);

		output.close();
		if (encode)
		{
			// The copy is only deleted when the new file is there. Otherwise the player would have no character if this fails.
			if (!FlcEncodeFile(fileToWrite.c_str(), characterFile.c_str()))
				return cpp::fail(Error::UnknownError);

			DeleteFile(fileToWrite.c_str());
		}
		return {};
	}

	/** @brief Saves the character of a player. */
	cpp::result<void, Error> SaveChar(const PlayerRef& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		// Meanwhile, the server saves although this is not single player
		PatchList alwaysSave;
		alwaysSave.Write(SRV_ADDR(0x7EFA8), {0x90, 0x90});

		// The server puts characters on their last base if they are neither on one nor in space, which is so while their game still loads. They would fly
		// after that, but also be on the base for the server.
		const uint baseId = Players[client].baseId;
		pub::Save(client, 1);
		if (Hk::Client::IsValidClientID(client))
			Players[client].baseId = baseId;
		return {};
	}

	/** @brief Saves the character of a player. */
	void SaveChar(ClientId client)
	{
		SaveChar(PlayerRef(client));
	}

	/** @brief Lets the server calculate again what the ship and the equipment of a player are worth, which its check for cheaters compares. */
	cpp::result<void, Error> PlayerRecalculateCRC(ClientId client)
	{
		if (!Hk::Client::IsValidClientID(client))
			return cpp::fail(Error::InvalidClientId);

		// Stores in iWorth what the ship and the equipment are worth
		CallMember<void>(SRV_ADDR(0x6F560), &Players[client]);
		return {};
	}
} // namespace Hk::Player

/** @brief Finds a file next to the file of a character. */
std::string GetUserFilePath(const PlayerRef& player, const std::string& extension)
{
	const auto account = Hk::Client::ExtractAccount(player);
	if (account.has_error() || !account.value())
		return "";

	const auto file = Hk::Client::GetCharFileName(player);
	if (file.has_error())
		return "";

	return Hk::Client::GetAccountFolder(account.value()) + ToNarrow(file.value()) + extension;
}

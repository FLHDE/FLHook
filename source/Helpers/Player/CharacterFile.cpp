#include <FLHook/Hooks/PatchList.hpp>
#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	cpp::result<std::string, Error> GetCharFilePath(const std::variant<uint, std::wstring>& player)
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

	cpp::result<std::list<std::wstring>, Error> ReadCharFile(const std::variant<uint, std::wstring>& player)
	{
		return ReadFromCharFile(player, [](const std::string& file) {
			std::list<std::wstring> lines;
			std::ifstream input(file);
			for (std::string line; getline(input, line);)
				lines.emplace_back(ToWide(line));
			return lines;
		});
	}

	cpp::result<void, Error> WriteCharFile(const std::variant<uint, std::wstring>& player, std::wstring data)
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

	cpp::result<void, Error> SaveChar(const std::variant<uint, std::wstring>& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		// Meanwhile, the server saves although this is not single player
		PatchList alwaysSave;
		alwaysSave.Write(SRV_ADDR(0x7EFA8), {0x90, 0x90});
		pub::Save(client, 1);
		return {};
	}

	void SaveChar(ClientId client)
	{
		SaveChar(std::variant<uint, std::wstring>(client));
	}

	cpp::result<void, Error> PlayerRecalculateCRC(ClientId client)
	{
		if (!Hk::Client::IsValidClientID(client))
			return cpp::fail(Error::InvalidClientId);

		// Stores in iWorth what the ship and the equipment are worth
		CallMember<void>(SRV_ADDR(0x6F560), &Players[client]);
		return {};
	}
} // namespace Hk::Player

std::string GetUserFilePath(const std::variant<uint, std::wstring>& player, const std::string& extension)
{
	const auto account = Hk::Client::ExtractAccount(player);
	if (account.has_error() || !account.value())
		return "";

	const auto file = Hk::Client::GetCharFileName(player);
	if (file.has_error())
		return "";

	return Hk::Client::GetAccountFolder(account.value()) + ToNarrow(file.value()) + extension;
}

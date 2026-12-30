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

	/** @brief Reads the file of a character, as the server has last saved it. */
	cpp::result<CharacterFile, Error> ReadCharacter(const PlayerRef& player)
	{
		const auto path = GetCharFilePath(player);
		if (path.has_error())
			return cpp::fail(path.error());

		auto file = CharacterFile::Read(path.value());
		if (!file.IsValid())
			return cpp::fail(Error::CouldNotDecodeCharFile);
		return file;
	}

	/** @brief Reads the lines of the file of a character. */
	cpp::result<std::list<std::wstring>, Error> ReadCharFile(const PlayerRef& player)
	{
		const auto file = ReadCharacter(player);
		if (file.has_error())
			return cpp::fail(file.error());

		std::list<std::wstring> lines;
		std::istringstream text(file.value().ToText());
		for (std::string line; std::getline(text, line);)
			lines.push_back(ToWide(line.substr(0, line.find('\r'))));
		return lines;
	}

	/**
	 * @brief Finds the copy of the file of a character from before the last change. It is not in the folder of the account, so the server doesn't see it.
	 * @param character The name of the character.
	 * @return The path of the copy, whether it exists or not.
	 */
	static std::filesystem::path GetCopyPath(const std::wstring& character)
	{
		const std::filesystem::path accounts = CoreGlobals::GetConst()->accountsPath + "..\\..";
		return accounts / "Character copies" / (Client::GetFileNameByCharName(character) + L".fl");
	}

	/** @brief Changes the file of a character. Whoever is on the account is kicked first. */
	cpp::result<void, Error> EditCharFile(const std::wstring& character, const std::function<cpp::result<void, Error>(CharacterFile&)>& edit)
	{
		const auto account = Client::GetAccountByCharName(character);
		if (account.has_error())
			return cpp::fail(account.error());

		if (Client::GetClientIdFromAccount(account.value()).has_value())
		{
			Client::LockAccountAccess(account.value(), true); // this kicks the player too
			Client::UnlockAccountAccess(account.value());
		}

		const std::filesystem::path path = Client::GetCharFilePath(account.value(), character);
		auto file = CharacterFile::Read(path);
		if (!file.IsValid())
			return cpp::fail(Error::CouldNotDecodeCharFile);
		if (auto result = edit(file); result.has_error())
			return result;
		if (!file.IsValid())
			return cpp::fail(Error::CouldNotEncodeCharFile);

		const auto copy = GetCopyPath(character);
		std::error_code error;
		std::filesystem::create_directories(copy.parent_path(), error);
		std::filesystem::copy_file(path, copy, std::filesystem::copy_options::overwrite_existing, error);
		if (error || !file.Write(path))
			return cpp::fail(Error::CouldNotEncodeCharFile);

		// Otherwise it would be the time at which the server has saved the character
		std::filesystem::last_write_time(copy, std::filesystem::file_time_type::clock::now(), error);
		return {};
	}

	/** @brief Undoes what EditCharFile has last changed. */
	cpp::result<void, Error> RestoreCharFile(const std::wstring& character)
	{
		const auto copy = CharacterFile::Read(GetCopyPath(character));
		if (!copy.IsValid())
			return cpp::fail(Error::NoCopyOfCharacter);
		return EditCharFile(character, [&copy](CharacterFile& file) -> cpp::result<void, Error> {
			file = copy;
			return {};
		});
	}

	/** @brief Replaces the file of a character. */
	cpp::result<void, Error> WriteCharFile(const PlayerRef& player, std::wstring data)
	{
		std::wstring character;
		if (ClientId client = Client::ExtractClientID(player); client != UINT_MAX)
		{
			const auto name = Client::GetCharacterNameByID(client);
			if (name.has_error())
				return cpp::fail(name.error());
			character = name.value();
		}
		else if (const auto* name = std::get_if<std::wstring>(&player))
			character = *name;
		else
			return cpp::fail(Error::InvalidClientId);

		std::string text;
		for (size_t end = 0; (end = data.find(L"\\n")) != std::wstring::npos; data.erase(0, end + 2))
			text += ToNarrow(data.substr(0, end)) + "\n";
		text += ToNarrow(data);
		return EditCharFile(character, [&text](CharacterFile& file) -> cpp::result<void, Error> {
			file = CharacterFile(text);
			return {};
		});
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

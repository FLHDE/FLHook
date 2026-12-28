#include "Global.hpp"

/** @brief Kicks some characters, and makes a change after all of them have left. */
void OfflineChanges::Add(
    const std::string& description, const std::vector<std::wstring>& characters, const std::wstring& kickMessage, const std::function<void()>& change)
{
	pending.emplace_back(description, characters, change);

	for (const auto& character : characters)
		Hk::Player::KickReason(character, kickMessage);
}

/** @brief Makes the changes to the characters that are offline by now. */
void OfflineChanges::Process()
{
	const auto isOnline = [](const std::wstring& character) {
		return Hk::Client::GetClientIdFromCharName(character).has_value();
	};

	for (auto it = pending.begin(); it != pending.end();)
	{
		if (std::ranges::any_of(it->characters, isOnline))
		{
			++it;
			continue;
		}

		const Change change = std::move(*it);
		it = pending.erase(it);

		try
		{
			change.apply();
			AddLog(LogType::Normal, LogLevel::Info, change.description);
		}
		catch (const std::exception& ex)
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("{} failed ({})", change.description, ex.what()));
		}
	}
}

/** @brief Decrypts the file of a character for a change, and encrypts it again unless the server is set up not to. */
void OfflineChanges::EditCharFile(const std::string& path, const std::function<void()>& edit)
{
	if (!std::filesystem::exists(path))
		throw std::runtime_error("the character has no file");

	FlcDecodeFile(path.c_str(), path.c_str()); // This does nothing if the file is not encrypted
	edit();

	if (!FLHookConfig::Get()->general.disableCharfileEncryption)
		FlcEncodeFile(path.c_str(), path.c_str());
}

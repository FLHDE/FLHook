#include "Window/CharacterReader.hpp"
#include "Data/CharacterFile.hpp"

namespace Window
{
	namespace fs = std::filesystem;

	/**
	 * @brief Reads the name of a character, which is written as numbers with four digits for each letter.
	 * @param text The numbers.
	 * @return The name.
	 */
	static std::wstring DecodeName(const std::string& text)
	{
		std::wstring name;
		for (size_t i = 0; i + 4 <= text.size(); i += 4)
			name += static_cast<wchar_t>(strtoul(text.substr(i, 4).c_str(), nullptr, 16));
		return name;
	}

	/**
	 * @brief Writes when a character was saved last. This stays the same if an admin changes the file.
	 * @param text The time in the file: the upper and the lower half of a FILETIME.
	 * @return The date and the time where the server is, or an empty text if nobody has played with the character yet.
	 */
	static std::wstring DescribeTime(const std::string& text)
	{
		const auto comma = text.find(',');
		if (comma == std::string::npos)
			return L"";

		const FILETIME time {strtoul(text.c_str() + comma + 1, nullptr, 10), strtoul(text.c_str(), nullptr, 10)};
		FILETIME local {};
		SYSTEMTIME parts {};
		if (!FileTimeToLocalFileTime(&time, &local) || !FileTimeToSystemTime(&local, &parts))
			return L"";
		return std::format(L"{:04}-{:02}-{:02} {:02}:{:02}", parts.wYear, parts.wMonth, parts.wDay, parts.wHour, parts.wMinute);
	}

	/**
	 * @brief Reads the file of a character.
	 * @param path The path of the file.
	 * @return The character, or nothing if the file can't be read.
	 */
	static std::optional<CharacterView> ReadCharacter(const fs::path& path)
	{
		const auto file = CharacterFile::Read(path);
		if (!file.IsValid())
			return std::nullopt;

		CharacterView character;
		character.name = DecodeName(file.Get("name"));
		character.account = path.parent_path().filename().wstring();
		character.ship = ToWide(file.Get("ship_archetype"));
		character.system = ToWide(file.Get("system"));
		character.base = ToWide(file.Get("base"));
		character.credits = strtoul(file.Get("money").c_str(), nullptr, 10);
		character.level = strtoul(file.Get("rank").c_str(), nullptr, 10);
		character.lastSeen = DescribeTime(file.Get("tstamp"));
		return character;
	}

	/** @brief Reads all files that have changed. */
	CharacterViews CharacterReader::ReadAll(const fs::path& accounts, const std::stop_token& stop)
	{
		auto characters = std::make_shared<std::vector<CharacterView>>();
		std::map<fs::path, KnownFile> files;
		std::error_code error;
		for (const auto& account : fs::directory_iterator(accounts, error))
		{
			const auto first = characters->size();
			bool isBanned = false;
			for (const auto& entry : fs::directory_iterator(account.path(), error)) // nothing if it is no folder
			{
				if (stop.stop_requested())
					return characters;

				isBanned = isBanned || entry.path().filename() == L"banned";
				if (entry.path().extension() != L".fl")
					continue;

				KnownFile file {entry.last_write_time(error), entry.file_size(error)};
				const auto known = files_.find(entry.path());
				const bool isSame = known != files_.end() && known->second.changed == file.changed && known->second.size == file.size;
				file.character = isSame ? known->second.character : ReadCharacter(entry.path());
				if (file.character)
					characters->push_back(*file.character);
				files.emplace(entry.path(), std::move(file));
			}
			for (size_t i = first; i < characters->size(); i++)
				(*characters)[i].isBanned = isBanned;
		}
		files_ = std::move(files);
		return characters;
	}

	/** @brief Reads the files until the window closes. */
	void CharacterReader::Run(const fs::path& accounts, const std::stop_token& stop)
	{
		using namespace std::chrono;

		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
		while (!stop.stop_requested())
		{
			{
				std::unique_lock guard(lock_);
				if (!wake_.wait(guard, stop, [this] { return isWanted_; }))
					return;
				isWanted_ = false;
				isUrgent_ = false;
			}

			const auto start = steady_clock::now();
			CharacterViews characters;
			TRY_HOOK
			{
				characters = ReadAll(accounts, stop);
			}
			CATCH_HOOK({}) // for example if the folder of an account was deleted meanwhile
			const auto pause = std::max<steady_clock::duration>(3s, (steady_clock::now() - start) * 20); // so that the server hardly notices it

			std::unique_lock guard(lock_);
			if (characters && (!characters_ || *characters != *characters_))
				characters_ = std::move(characters);
			wake_.wait_for(guard, stop, pause, [this] { return isUrgent_; });
		}
	}

	/** @brief Finds the characters. */
	CharacterViews CharacterReader::Get(const fs::path& accounts)
	{
		if (!thread_.joinable() && !accounts.empty())
		{
			thread_ = std::jthread([this, accounts](const std::stop_token& stop) { Run(accounts, stop); });
		}

		const std::scoped_lock guard(lock_);
		isWanted_ = true;
		wake_.notify_all();
		return characters_;
	}

	/** @brief Reads the files soon, because one of them was changed. */
	void CharacterReader::Hurry()
	{
		const std::scoped_lock guard(lock_);
		isWanted_ = true;
		isUrgent_ = true;
		wake_.notify_all();
	}
} // namespace Window

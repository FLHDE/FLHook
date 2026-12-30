#pragma once
#include "Global.hpp"

#include <condition_variable>
#include <mutex>
#include <thread>

namespace Window
{
	/** @brief A character, as the window shows it in the table with all of them. */
	struct CharacterView
	{
		std::wstring name;
		std::wstring account; // the name of its folder
		std::wstring ship;    // the ID, or the nickname if nobody has played with the character yet
		std::wstring system;  // the nickname, like that of the base
		std::wstring base;    // empty if the character is in space
		uint credits = 0;
		uint level = 0;
		std::wstring lastSeen;
		bool isBanned = false;

		bool operator==(const CharacterView&) const = default;
	};

	using CharacterViews = std::shared_ptr<const std::vector<CharacterView>>;

	/**
	 * @brief Reads the files of all characters, again and again as long as somebody looks at them. This can take long the first time, so it has a thread of its
	 * own. After that, only the files that have changed are read.
	 */
	class CharacterReader
	{
		/** @brief What is known about a file. */
		struct KnownFile
		{
			std::filesystem::file_time_type changed;
			uintmax_t size = 0;
			std::optional<CharacterView> character; // Some files can't be read
		};

		std::mutex lock_;
		std::condition_variable_any wake_;
		bool isWanted_ = false;
		bool isUrgent_ = false;
		CharacterViews characters_;
		std::map<std::filesystem::path, KnownFile> files_; // only for the thread
		std::jthread thread_;                              // has to be the last one, because it uses the others

		/**
		 * @brief Reads all files that have changed.
		 * @param accounts The folder with the accounts.
		 * @param stop Tells when the window closes.
		 * @return The characters.
		 */
		CharacterViews ReadAll(const std::filesystem::path& accounts, const std::stop_token& stop);

		/**
		 * @brief Reads the files until the window closes.
		 * @param accounts The folder with the accounts.
		 * @param stop Tells when that is.
		 */
		void Run(const std::filesystem::path& accounts, const std::stop_token& stop);

	  public:
		/**
		 * @brief Finds the characters. Has to be called regularly, otherwise the files are not read any more.
		 * @param accounts The folder with the accounts.
		 * @return The characters, or null until all files were read once. It is the same pointer as long as nothing has changed.
		 */
		CharacterViews Get(const std::filesystem::path& accounts);

		/** @brief Reads the files soon, because one of them was changed. */
		void Hurry();
	};
} // namespace Window

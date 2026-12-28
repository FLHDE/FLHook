#pragma once

#include <FLHook/Diagnostics/Logging.hpp>
#include <FLHook/FLCore.hpp>

#include <SQLiteCpp/SQLiteCpp.h>

#include <filesystem>
#include <format>
#include <string>

namespace SqlHelpers
{
	/**
	 * @brief Opens a database, and creates it if there is none. If that is not possible, the database is only in memory, see IsTemporary.
	 * @param path The path of the file, in the folder with the accounts.
	 * @return The database.
	 */
	inline SQLite::Database Create(const std::string_view& path)
	{
		char dataPath[MAX_PATH] {};
		if (!GetUserDataPath(dataPath))
		{
			Console::ConWarn(std::format("Unable to resolve the Freelancer user data path while opening {}.", path));
			return {":memory:", SQLite::OPEN_CREATE | SQLite::OPEN_READWRITE};
		}

		const auto dir = std::format("{}\\{}", dataPath, path);

		std::error_code error;
		std::filesystem::create_directories(std::filesystem::path(dir).parent_path(), error);

		try
		{
			return {dir, SQLite::OPEN_CREATE | SQLite::OPEN_READWRITE};
		}
		catch (const std::exception& ex)
		{
			// The save data path is configurable via dacom.ini and is regularly somewhere the account
			// running FLServer cannot write to. Fall back to an in-memory database so that the feature
			// stays usable for this session rather than throwing out of whoever asked for it - which, for
			// anything constructed from a Singleton, means terminating the process.
			Console::ConWarn(std::format("Unable to open the database {} ({}). Falling back to an in-memory database; "
			                             "changes made this session will not be saved.",
			    dir,
			    ex.what()));
			return {":memory:", SQLite::OPEN_CREATE | SQLite::OPEN_READWRITE};
		}
	};

	/**
	 * @brief Checks whether Create could not open the file, which means everything in this database is lost at the next restart. Anything that holds what
	 * players own should refuse to work in that case.
	 * @param database The database.
	 * @return True if that is the case.
	 */
	inline bool IsTemporary(const SQLite::Database& database)
	{
		return database.getFilename() == ":memory:";
	}
}; // namespace SqlHelpers

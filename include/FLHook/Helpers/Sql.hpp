#pragma once

#include <FLHook/FLCore.hpp>

#include <SQLiteCpp/SQLiteCpp.h>

#include <filesystem>
#include <format>
#include <string>

/// Console is declared further down the include chain than this header, so database warnings are
/// routed through this shim instead. Defined in Diagnostics/Logging.cpp.
DLL void LogDatabaseWarning(const std::string& message);

namespace SqlHelpers
{
	inline SQLite::Database Create(const std::string_view& path)
	{
		char dataPath[MAX_PATH] {};
		if (!GetUserDataPath(dataPath))
		{
			LogDatabaseWarning(std::format("Unable to resolve the Freelancer user data path while opening {}.", path));
			return {":memory:", SQLite::OPEN_CREATE | SQLite::OPEN_READWRITE};
		}

		const auto dir = std::format("{}\\{}", dataPath, path);

		std::error_code ec;
		std::filesystem::create_directories(std::filesystem::path(dir).parent_path(), ec);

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
			LogDatabaseWarning(std::format("Unable to open the database {} ({}). Falling back to an in-memory database; "
			                               "changes made this session will not be saved.",
			    dir,
			    ex.what()));
			return {":memory:", SQLite::OPEN_CREATE | SQLite::OPEN_READWRITE};
		}
	};

	//! True if Create could not open the file, which means everything in this database is lost at the next restart. Anything that
	//! holds what players own should refuse to work in that case.
	inline bool IsTemporary(const SQLite::Database& database)
	{
		return database.getFilename() == ":memory:";
	}
}; // namespace SqlHelpers

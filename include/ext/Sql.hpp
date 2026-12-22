#pragma once

#include <filesystem>
#include <format>
#include <string>

#pragma warning(push)
#pragma warning(disable : 4067)
#include <SQLiteCpp/SQLiteCpp.h>
#pragma warning(pop)

#pragma comment(lib, "sqlite3.lib")
#pragma comment(lib, "SQLiteCpp.lib")

/// Console is declared further down the include chain than this header, so database warnings are
/// routed through this shim instead. Defined in Features/Logging.cpp.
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
}; // namespace SqlHelpers

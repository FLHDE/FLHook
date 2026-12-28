#include "Fixes/CrashLog.hpp"

namespace Fixes
{
	/** @brief Writes a crash that was prevented to logs\crashes.log. */
	void AddCrashLog(const char* format, ...)
	{
		char text[1024];
		va_list arguments = nullptr;
		va_start(arguments, format);
		_vsnprintf_s(text, _TRUNCATE, format, arguments);
		va_end(arguments);

		FILE* file = nullptr;
		fopen_s(&file, "logs\\crashes.log", "a");
		if (!file)
			return;

		const time_t now = time(nullptr);
		tm local {};
		localtime_s(&local, &now);
		char date[64];
		strftime(date, sizeof(date), "%d.%m.%Y %H:%M:%S", &local);
		fprintf(file, "[%s] %s\n", date, text);
		fclose(file);
	}

	/** @brief Writes the details of a crash to the normal log. */
	int LogDetails(EXCEPTION_POINTERS* crash)
	{
		SEHException ex(crash->ExceptionRecord->ExceptionCode, crash);
		AddExceptionInfoLog(&ex);
		return EXCEPTION_EXECUTE_HANDLER;
	}
} // namespace Fixes

#pragma once
#include "Global.hpp"

namespace Fixes
{
	/**
	 * @brief Writes a crash that was prevented to logs\crashes.log. This only does what is safe even if the crash has damaged something.
	 * @param format The text, as for printf.
	 */
	void AddCrashLog(const char* format, ...);

	/**
	 * @brief Writes the details of a crash to the normal log. It has to be in the filter of __except, because they are only known there.
	 * @param crash The details.
	 * @return That the crash is handled.
	 */
	int LogDetails(EXCEPTION_POINTERS* crash);
} // namespace Fixes

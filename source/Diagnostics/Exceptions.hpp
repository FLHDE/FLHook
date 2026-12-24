#pragma once
#include "Global.hpp"

/**
 * @brief Writes a file about a crash that nobody has caught. After that, the server ends.
 * @param exception The crash.
 * @return What Windows does next.
 */
LONG WINAPI WriteDumpOfCrash(EXCEPTION_POINTERS* exception);

/**
 * @brief Replaces the function of Windows that sets a function for crashes, so that ours stays.
 * @param filter The function that would replace ours.
 * @return Always null.
 */
LPTOP_LEVEL_EXCEPTION_FILTER WINAPI KeepExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER filter);

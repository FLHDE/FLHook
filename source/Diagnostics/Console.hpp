#pragma once
#include "Global.hpp"

// What the console and the log need from each other. AddLog writes to both, and so do ConWarn and ConErr, but each line has to be in both only once.

/**
 * @brief Writes a line to the console, in the color for its importance, and not to the log.
 * @param level How important it is. Debug messages are only shown if the debug mode is on.
 * @param text The line.
 * @param caller An address in the DLL that writes the line.
 */
void PrintToConsole(LogLevel level, const std::string& text, void* caller);

/**
 * @brief Writes a warning or an error of the console to the log of FLHook. If it repeats, it is only written once an hour. Lines from before the log is open
 * are written later.
 * @param level How important it is.
 * @param text The line.
 */
void WriteToLog(LogLevel level, const std::string& text);

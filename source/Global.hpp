#pragma once

// What all files of FLHook need. Plugins only include FLHook.hpp.
#include <FLHook.hpp>
#include "Features/PluginManager.hpp"

// FLHook.cpp

/** @brief The name of FLHook with its version, for titles and messages. */
extern const wchar_t* const FULL_NAME;

/** @brief Prepares FLHook before the server starts. */
void InitFLHookBeforeStartup();

/** @brief Finishes the preparation when the server is running. */
void InitFLHookBeforeFirstUpdate();

/** @brief Removes everything that FLHook has changed when the server stops. */
void FLHookShutdown();

/** @brief Runs the commands that wait in the console and on the admin socket, and updates the window. */
void ProcessPendingCommands();

// Settings.cpp

/** @brief Reads the settings of FLHook. */
void LoadSettings();

/**
 * @brief Describes the settings of FLHook.
 * @return The description, with the default values.
 */
SettingInfo DescribeSettings();

/** @brief Writes what plugins or admins have changed to FLHook.json. */
void SaveSettings();

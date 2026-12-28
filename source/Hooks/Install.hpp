#pragma once
#include "Global.hpp"

/** @brief Installs the hooks that are needed before the server starts. */
void InstallHooksWhenLoaded();

/** @brief Installs the hooks that are needed while the server starts. */
void InstallHooksBeforeStartup();

/** @brief Installs all other hooks. Some of them need Content.dll, which is loaded when the server starts. */
void InstallHooksBeforeFirstUpdate();

/** @brief Writes those settings to the game that are values in its code. This can be called again when the settings have changed. */
void WriteSettingsToGame();

/** @brief Removes all hooks. */
void RemoveHooks();

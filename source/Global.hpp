#pragma once

// What all files of FLHook need. Plugins only include FLHook.hpp.
#include <FLHook.hpp>
#include "Features/PluginManager.hpp"

// FLHook.cpp
//! Called before the server starts
void FLHookInit_Pre();
//! Called when the server runs
void FLHookInit();
void FLHookShutdown();
void ProcessPendingCommands();

// Settings.cpp
void LoadSettings();
SettingInfo DescribeSettings();
//! Writes what plugins or admins have changed to FLHook.json.
void SaveSettings();

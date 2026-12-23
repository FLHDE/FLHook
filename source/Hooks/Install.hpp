#pragma once
#include "Global.hpp"

void InstallHooksWhenLoaded();
void InstallHooksBeforeStartup();
//! For what needs Content.dll, which is loaded when the server starts
void InstallHooksBeforeFirstUpdate();
void RemoveHooks();

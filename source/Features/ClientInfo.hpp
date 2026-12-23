#pragma once
#include "Global.hpp"

void ClearClientInfo(ClientId client);
//! Loads what the player has set with commands like /set and /ignore.
void LoadUserSettings(ClientId client);

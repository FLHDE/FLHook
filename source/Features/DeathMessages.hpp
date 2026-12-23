#pragma once
#include "Global.hpp"

//! Tells the players, and the admin socket with an event, who killed the player.
void AnnounceDeath(ClientId client, DamageList dmg);

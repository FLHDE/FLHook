#pragma once

// Windows.h without what gets in the way. Include this instead.

#include <WinSock2.h> // has to come first, because Windows.h would include an older version of it
#include <Windows.h>
#undef GetCurrentTime // a macro of Windows, but also a function of the game

#pragma once

// DLL marks what FLHook.dll offers to plugins

#ifdef FLHOOK
	#define DLL __declspec(dllexport)
#else
	#define DLL __declspec(dllimport)
#endif

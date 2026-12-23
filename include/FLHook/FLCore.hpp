#pragma once

// What the game offers. Include this instead of the headers in the folder FLCore, which only work in a certain order.

#include <FLHook/Export.hpp>
#include <FLHook/Types.hpp>
#include <FLHook/Windows.hpp>

#include <string>

// The memory functions of the game. Lists and texts that the game frees have to be created with them.
using st6_malloc_t = void* (*)(size_t);
using st6_free_t = void (*)(void*);
extern DLL st6_malloc_t st6_malloc;
extern DLL st6_free_t st6_free;
#define ST6_ALLOCATION_DEFINED

#include <FLCore/FLCoreCommon.h>
#include <FLCore/FLCoreServer.h>
#include <FLCore/FLCoreRemoteClient.h>
#include <FLCore/FLCoreDALib.h>

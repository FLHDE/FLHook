#pragma once

#include <Global.hpp>

class SaveGameDetour
{
	std::string path;

	static bool GetUserDataPathDetour(char* retPtr);
	static std::string GetSaveDataPath();

  protected:
	void InitHook();
	static void DestroyHook();
};

class MemoryManager final : public SaveGameDetour, public Singleton<MemoryManager>
{
  public:
	MemoryManager() = default;
	void AddHooks();
	static void RemoveHooks();
};

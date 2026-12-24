#include "Test.hpp"

TEST_CASE("Crash Catcher: the server goes on after a crash")
{
	const LoadedPlugin plugin("crash_catcher");

	// Where the game finds two of the functions that crash sometimes. They get something that is not an object.
	const auto findRoot = *reinterpret_cast<CObject*(__cdecl**)(void*)>(SRV_ADDR(0x84018));
	void* noObject = reinterpret_cast<void*>(0x10);
	CHECK(findRoot(noObject) == noObject);

	const auto functionOfObject = *reinterpret_cast<char(__fastcall**)(void*, void*, int)>(CONTENT_ADDR(0x11C970));
	CHECK(functionOfObject(noObject, nullptr, 0) == 0);
}

TEST_CASE("Crash Catcher: a distance of 0 leaves the one of the game")
{
	const auto getDistance = [] {
		return *reinterpret_cast<const float*>(SRV_ADDR(0x86AEC));
	};
	const float distanceOfGame = getDistance();
	{
		const LoadedPlugin plugin("crash_catcher", R"({"npcVisibilityDistance": 100})");
		CHECK(getDistance() == 100 * 100);
	}
	{
		const LoadedPlugin plugin("crash_catcher", R"({"npcVisibilityDistance": 0})");
		CHECK(getDistance() == distanceOfGame);
	}
	CHECK(getDistance() == distanceOfGame);
}

#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{
	FARPROC originalInitCShip;

	/** @brief Replaces the function that creates a ship. */
	int __fastcall InitCShip(CShip* ship, void*, const void* parameters)
	{
		const int result = CallMember<int>(originalInitCShip, ship, parameters);
		CallPluginsAfter(HookedCall::IEngine__CShip__Init, ship);
		return result;
	}

	FARPROC originalDestroyCShip;

	/** @brief Replaces the function that removes a ship. */
	void* __fastcall DestroyCShip(CShip* ship, void*, uint flags)
	{
		CallPluginsBefore(HookedCall::IEngine__CShip__Destroy, ship);
		return CallMember<void*>(originalDestroyCShip, ship, flags);
	}
} // namespace IEngineHook

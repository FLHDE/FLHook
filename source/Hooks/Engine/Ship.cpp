#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{
	FARPROC g_OldInitCShip;

	int __fastcall CShip__Init(CShip* ship, void*, const void* parameters)
	{
		const int result = CallMember<int>(g_OldInitCShip, ship, parameters);
		CallPluginsAfter(HookedCall::IEngine__CShip__Init, ship);
		return result;
	}

	FARPROC g_OldDestroyCShip;

	void* __fastcall CShip__Destroy(CShip* ship, void*, uint flags)
	{
		CallPluginsBefore(HookedCall::IEngine__CShip__Destroy, ship);
		return CallMember<void*>(g_OldDestroyCShip, ship, flags);
	}
} // namespace IEngineHook

#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{
	FARPROC originalInitCShip;

	int __fastcall CShip__Init(CShip* ship, void*, const void* parameters)
	{
		const int result = CallMember<int>(originalInitCShip, ship, parameters);
		CallPluginsAfter(HookedCall::IEngine__CShip__Init, ship);
		return result;
	}

	FARPROC originalDestroyCShip;

	void* __fastcall CShip__Destroy(CShip* ship, void*, uint flags)
	{
		CallPluginsBefore(HookedCall::IEngine__CShip__Destroy, ship);
		return CallMember<void*>(originalDestroyCShip, ship, flags);
	}
} // namespace IEngineHook

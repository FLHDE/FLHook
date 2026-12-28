#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{
	FARPROC originalInitCShip;

	int __fastcall InitCShip(CShip* ship, void*, const void* parameters)
	{
		const int result = CallMember<int>(originalInitCShip, ship, parameters);
		CallPluginsAfter(HookedCall::IEngine__CShip__Init, ship);
		return result;
	}

	FARPROC originalDestroyCShip;

	void* __fastcall DestroyCShip(CShip* ship, void*, uint flags)
	{
		CallPluginsBefore(HookedCall::IEngine__CShip__Destroy, ship);
		return CallMember<void*>(originalDestroyCShip, ship, flags);
	}
} // namespace IEngineHook

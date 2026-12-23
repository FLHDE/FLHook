#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{
	FARPROC g_OldInitCShip;

	void __stdcall CShip__Init(CShip* ship)
	{
		CallPluginsAfter(HookedCall::IEngine__CShip__Init, ship);
	}

	__declspec(naked) void Naked__CShip__Init()
	{
		__asm {
        push ecx
        push [esp+8]
        call g_OldInitCShip
        call CShip__Init
        ret 4
		}
	}

	FARPROC g_OldDestroyCShip;

	void __stdcall CShip__Destroy(CShip* ship)
	{
		CallPluginsBefore(HookedCall::IEngine__CShip__Destroy, ship);
	}

	__declspec(naked) void Naked__CShip__Destroy()
	{
		__asm {
        push ecx
        push ecx
        call CShip__Destroy
        pop ecx
        jmp g_OldDestroyCShip
		}
	}
} // namespace IEngineHook

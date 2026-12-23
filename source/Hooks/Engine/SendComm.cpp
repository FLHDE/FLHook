#include <Global.hpp>
#include <Tools/Detour.hpp>
#include <Tools/Typedefs.hpp>

using SendCommType = int(__cdecl*)(uint, uint, uint, const Costume*, uint, uint*, int, uint, float, bool);
const std::unique_ptr<FunctionDetour<SendCommType>> func = std::make_unique<FunctionDetour<SendCommType>>(pub::SpaceObj::SendComm);

int SendComm(uint fromShipId, uint toShipId, uint voiceId, const Costume* costume, uint infocardId, uint* a5, int a6, uint infocardId2, float a8, bool a9)
{
	if (auto* ship = static_cast<CShip*>(CObject::Find(toShipId, CObject::Class::CSHIP_OBJECT)); ship)
	{
		if (ship->is_player())
		{
			const auto client = ship->GetOwnerPlayer();

			const auto& ci = ClientInfo[client];
			const auto* conf = FLHookConfig::c();

			static std::array<byte, 8> num1RewriteBytes = {0xBA, 0x00, 0x00, 0x00, 0x00, 0x90, 0x90, 0x90};

			const HMODULE content = GetModuleHandle("content.dll");
			constexpr DWORD factionOffset = 0x6fb632c + 18 - 0x6ea0000;
			constexpr DWORD numberOffset1 = 0x6eeb49b - 0x6ea0000;
			constexpr DWORD numberOffset2 = 0x6eeb523 + 1 - 0x6ea0000;
			constexpr DWORD formationOffset = 0x6fb7524 + 25 - 0x6ea0000;

			const auto playerFactionAddr = ModuleAddress(content, factionOffset);
			const auto playerNumber1 = ModuleAddress(content, numberOffset1);
			const auto playerNumber2 = ModuleAddress(content, numberOffset2);
			const auto playerFormation = ModuleAddress(content, formationOffset);

			if (!conf->callsign.disableRandomisedFormations)
			{
				memcpy(num1RewriteBytes.data() + 1, &ci.formationNumber1, 4);
				WriteProcMem(playerNumber1, num1RewriteBytes.data(), num1RewriteBytes.size());
				WriteProcMem(playerNumber2, &ci.formationNumber2, 1);
				DWORD _ = 0;
				VirtualProtect(playerFormation, 2, PAGE_READWRITE, &_);
				std::sprintf(playerFormation, "%02d", ci.formationTag);
			}

			if (!conf->callsign.disableUsingAffiliationForCallsign)
			{
				// Without its _grp the faction has to fit into the space of "player".
				std::string faction = "player";
				if (const auto affiliation = Hk::Player::GetAffiliation(client);
				    affiliation.has_value() && affiliation.value().ends_with(L"_grp") && affiliation.value().size() <= 10)
				{
					faction = wstos(affiliation.value().substr(0, affiliation.value().size() - 4));
				}

				// Including the end of the string, or the rest of a longer one would remain behind it.
				WriteProcMem(playerFactionAddr, faction.c_str(), faction.size() + 1);
			}
		}

		ship->Release();
	}

	func->UnDetour();
	const int res = func->GetOriginalFunc()(fromShipId, toShipId, voiceId, costume, infocardId, a5, a6, infocardId2, a8, a9);
	func->Detour(SendComm);
	return res;
}

void DetourSendComm()
{
	func->Detour(SendComm);
}

void UnDetourSendComm()
{
	func->UnDetour();
}

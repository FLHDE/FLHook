/**
 * @date Feb 2010
 * @author Cannon, ported by Raikkonen
 * @defgroup SpinProtection Spin Protection
 * @brief
 * The plugin tries to normalize the multiplayer specific unnatural physics.
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

// Includes
#include "SpinProtection.h"

namespace Plugins::SpinProtection
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	// Load configuration file
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(config);
	}

	void SPObjCollision(struct SSPObjCollisionInfo const& ci, ClientId& client)
	{
		if (ci.iColliderObjectId == 0)
			return;

		// Both can be destroyed by the collision
		const auto ship = Hk::Player::GetShip(client);
		if (ship.has_error())
			return;

		const auto mass = Hk::Solar::GetMass(ship.value());
		const auto targetMass = Hk::Solar::GetMass(ci.iColliderObjectId);
		if (mass.has_error() || targetMass.has_error())
			return;

		// Don't do spin protect unless the hit ship is big, and 2 times larger than the hitter
		const float clientMass = mass.value();
		if (targetMass.value() < global->config->minimumMass || targetMass.value() < clientMass * 2)
			return;

		auto motion = Hk::Solar::GetMotion(ci.iColliderObjectId);
		if (motion.has_error())
		{
			Console::ConWarn(wstos(Hk::Err::ErrGetText(motion.error())));
			return;
		}
		auto [V1, V2] = motion.value();
		// crash prevention in case of null vectors
		if (V1.x == 0.0f && V1.y == 0.0f && V1.z == 0.0f && V2.x == 0.0f && V2.y == 0.0f && V2.z == 0.0f)
			return;
		// Push it into the opposite direction
		const float impulse = -global->config->strength * clientMass;
		V1.x *= impulse;
		V1.y *= impulse;
		V1.z *= impulse;
		V2.x *= impulse;
		V2.y *= impulse;
		V2.z *= impulse;
		pub::SpaceObj::AddImpulse(ci.iColliderObjectId, V1, V2);
	}
} // namespace Plugins::SpinProtection

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////
using namespace Plugins::SpinProtection;

DefaultDllMainSettings(LoadSettings);

REFL_AUTO(type(Config),
    field(minimumMass, AttrHelp("Only ships with at least this mass are protected. They also need twice the mass of the ship that hits them.")),
    field(strength, AttrHelp("How much of the push is taken back. 1 is all of it, and 0.5 is half of it.")));

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Spin Protection");
	pi->shortName("spin_protection");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__SPObjCollision, &SPObjCollision);
}

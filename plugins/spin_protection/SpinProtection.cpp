#include "SpinProtection.hpp"

namespace Plugins::SpinProtection
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}

	/**
	 * @brief Called when a ship collides with something. Stops the big one from spinning.
	 * @param collisionInfo What it has collided with.
	 * @param client The player.
	 */
	void SPObjCollision(struct SSPObjCollisionInfo const& collisionInfo, ClientId& client)
	{
		if (collisionInfo.iColliderObjectId == 0)
			return;

		// Both can be destroyed by the collision
		const auto ship = Hk::Player::GetShip(client);
		if (ship.has_error())
			return;

		const auto mass = Hk::Solar::GetMass(ship.value());
		const auto targetMass = Hk::Solar::GetMass(collisionInfo.iColliderObjectId);
		if (mass.has_error() || targetMass.has_error())
			return;

		// Only large ships are protected, and only from ships that are much smaller
		const float clientMass = mass.value();
		if (targetMass.value() < global->config.minimumMass || targetMass.value() < clientMass * 2)
			return;

		auto motion = Hk::Solar::GetMotion(collisionInfo.iColliderObjectId);
		if (motion.has_error())
		{
			Console::ConWarn(ToNarrow(Hk::Err::ErrGetText(motion.error())));
			return;
		}
		auto [V1, V2] = motion.value();
		// Without a direction, the server would crash
		if (V1.x == 0.0f && V1.y == 0.0f && V1.z == 0.0f && V2.x == 0.0f && V2.y == 0.0f && V2.z == 0.0f)
			return;
		// Push it into the opposite direction
		const float impulse = -global->config.strength * clientMass;
		V1.x *= impulse;
		V1.y *= impulse;
		V1.z *= impulse;
		V2.x *= impulse;
		V2.y *= impulse;
		V2.z *= impulse;
		pub::SpaceObj::AddImpulse(collisionInfo.iColliderObjectId, V1, V2);
	}
} // namespace Plugins::SpinProtection

using namespace Plugins::SpinProtection;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Spin Protection");
	info->SetShortName("spin_protection");
	info->SetDescription("Stops large ships from spinning wildly after a much smaller ship has hit them.");
	info->SetSettings<Config>();
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	info->AddHook(HookedCall::IServerImpl__SPObjCollision, &SPObjCollision);
}

#include "DailyTasks.hpp"

namespace Plugins::DailyTasks
{
	void GetGoodBaseValues()
	{
		for (auto& good : *GoodList_get()->get_list())
		{
			if ((good->iType == 0 || good->iType == 1) && good->fPrice != 0 && global->itemRewards.contains(good->iArchId))
			{
				global->goodList.insert({good->iArchId, good->fPrice});
				auto ids = good->iIdSName;

				auto var = Hk::Message::GetWStringFromIdS(ids);
				AddLog(LogType::Normal, LogLevel::Debug, std::format("Load prices in for {}", wstos(var)));
			}
		}
		AddLog(LogType::Normal, LogLevel::Debug, std::format("Loaded {} goods into the reward pool", global->goodList.size()));
	}

	/**
	 * @brief Gives a player the reward for a task. What does not fit into the cargo hold is paid in credits.
	 * @param client The player.
	 * @param holdSize The space in the cargo hold.
	 */
	static void GenerateReward(ClientId client, float holdSize)
	{
		auto creditReward = global->config.creditsReward.GetRandom();
		if (global->itemRewards.empty())
		{
			Hk::Player::AddCash(client, creditReward);
			PrintUserCmdText(client, std::format(L"Task completed! You have been awarded {} credits.", creditReward));
			return;
		}

		auto itemReward = RandomIdKey(global->itemRewards);
		auto itemQuantity = global->itemRewards[itemReward].GetRandom();
		int surplusCreditReward = 0;

		if (itemQuantity > static_cast<int>(holdSize))
		{
			surplusCreditReward = (itemQuantity - static_cast<int>(holdSize)) * static_cast<int>(global->goodList[itemReward]);
			itemQuantity = static_cast<int>(holdSize);
		}

		Hk::Player::AddCash(client, creditReward + surplusCreditReward);
		if (itemQuantity)
		{
			Hk::Player::AddCargo(client, itemReward, itemQuantity, false);
			if (const auto& equip = Players[client].equipDescList.equip; &equip != &Players[client].lShadowEquipDescList.equip)
			{
				Players[client].lShadowEquipDescList.equip = equip;
			}
		}
		PrintUserCmdText(client,
		    std::format(L"Task completed! You have been awarded {} credits and {} units of {}.",
		        creditReward + surplusCreditReward,
		        itemQuantity,
		        Hk::Message::GetWStringFromIdS(Archetype::GetEquipment(itemReward)->iIdsName)));
	}

	/**
	 * @brief Finds how much space there is in the cargo hold.
	 * @param client The player.
	 * @return The space.
	 */
	static float GetRemainingHoldSize(ClientId client)
	{
		float remainingHoldSize = 0;
		pub::Player::GetRemainingHoldSize(client, remainingHoldSize);
		return remainingHoldSize;
	}

	/**
	 * @brief Completes a task, and gives the player the reward.
	 * @param client The player.
	 * @param task The task.
	 * @param remainingHoldSize The space in the cargo hold.
	 */
	static void CompleteTask(ClientId client, Task& task, float remainingHoldSize)
	{
		task.isCompleted = true;
		SaveTasks(Hk::Client::GetAccountByClientID(client));
		PrintUserCmdText(client, std::format(L"You have completed {}", stows(task.taskDescription)));
		Hk::Client::PlaySoundEffect(client, CreateID("ui_gain_level"));
		GenerateReward(client, remainingHoldSize);
	}

	/**
	 * @brief Counts a kill for the tasks of a player.
	 * @param killer The player.
	 * @param taskType Which tasks it is for.
	 * @param npcFaction The faction of the ship, or 0 if a player was killed.
	 */
	static void CountKill(ClientId killer, TaskType taskType, uint npcFaction)
	{
		for (auto& task : GetTasks(Hk::Client::GetAccountByClientID(killer)))
		{
			if (task.isCompleted || task.taskType != taskType || task.npcFactionTarget != npcFaction)
				continue;

			task.quantityCompleted++;
			if (task.quantityCompleted >= task.quantity)
				CompleteTask(killer, task, GetRemainingHoldSize(killer));
		}
	}

	void ShipDestroyed(DamageList** damage, const DWORD** ecx, const uint& kill)
	{
		if (kill != 1)
			return;

		const CShip* ship = Hk::Player::CShipFromShipDestroyed(ecx);
		const ClientId killer = Hk::Player::GetKiller(*damage, ship);
		if (!killer)
			return;

		if (ship->GetOwnerPlayer())
		{
			CountKill(killer, TaskType::KillPlayer, 0);
			return;
		}

		int reputation = 0;
		pub::SpaceObj::GetRep(ship->get_id(), reputation);
		uint affiliation = 0;
		pub::Reputation::GetAffiliation(reputation, affiliation);
		CountKill(killer, TaskType::KillNpc, affiliation);
	}

	void ItemSold(const struct SGFGoodSellInfo& gsi, ClientId& client)
	{
		auto base = Hk::Player::GetCurrentBase(client);
		auto account = Hk::Client::GetAccountByClientID(client);
		const float remainingHoldSize = GetRemainingHoldSize(client);
		for (auto& task : GetTasks(account))
		{
			if (task.isCompleted)
			{
				continue;
			}

			if (task.taskType == TaskType::SellItem && task.itemTarget == gsi.iArchId && task.baseTarget == base.value())
			{
				task.quantityCompleted += gsi.iCount;
				if (task.quantityCompleted >= task.quantity)
					CompleteTask(client, task, remainingHoldSize);
			}
			else if (task.taskType == TaskType::GetItem && task.itemTarget == gsi.iArchId)
			{
				task.quantityCompleted = std::clamp(task.quantityCompleted - gsi.iCount, 0, task.quantity);
				SaveTasks(account);
			}
		}
	}

	void ItemPurchased(SGFGoodBuyInfo const& gbi, ClientId& client)
	{
		auto base = Hk::Player::GetCurrentBase(client);
		auto account = Hk::Client::GetAccountByClientID(client);
		const float remainingHoldSize = GetRemainingHoldSize(client);
		for (auto& task : GetTasks(account))
		{
			if (task.isCompleted)
			{
				continue;
			}

			if (task.taskType == TaskType::GetItem && task.itemTarget == gbi.iGoodId)
			{
				task.quantityCompleted += gbi.iCount;
				if (task.quantityCompleted >= task.quantity)
					CompleteTask(client, task, remainingHoldSize - static_cast<float>(gbi.iCount));
			}
			else if (task.taskType == TaskType::SellItem && task.baseTarget == base.value() && task.itemTarget == gbi.iGoodId)
			{
				task.quantityCompleted = std::clamp(task.quantityCompleted - gbi.iCount, 0, task.quantity);
				SaveTasks(account);
			}
		}
	}
} // namespace Plugins::DailyTasks

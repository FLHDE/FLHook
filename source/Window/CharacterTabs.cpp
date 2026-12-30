#include "Window/CharacterTabs.hpp"
#include "Window/Field.hpp"
#include "Window/Pages.hpp"
#include "Window/Picker.hpp"

namespace Window
{
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// CharacterTab
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Moves the controls when the size of the panel has changed. */
	void CharacterTab::OnSize(int width, int height)
	{
		const int gap = Scale(GAP);
		const int row = Scale(ROW);
		const int top = height - row;
		const int textTop = top + Scale(4); // so that it is as high as the text in a field
		list_.Move(0, 0, width, top - gap);
		int x = 0;
		for (const auto& control : controls_)
		{
			MoveWindow(control.handle, x, control.isText ? textTop : top, Scale(control.width), row, TRUE);
			x += Scale(control.width) + gap;
		}
		MoveWindow(note_, x, textTop, std::max(width - x, 0), row, TRUE);
	}

	/** @brief Places a control below the table, next to the ones before. */
	HWND CharacterTab::Place(HWND control, int width, bool isText)
	{
		controls_.push_back({control, width, isText});
		return control;
	}

	/** @brief Places a field for a number of the selected row, with a button that takes it over. */
	void CharacterTab::PlaceNumber(const std::wstring& text, int width, std::function<void()> onSet)
	{
		onSet_ = std::move(onSet);
		Place(AddLabel(text), width, true);
		number_ = Place(AddTextField(), 80);
		set_ = Place(AddButton(L"Set", onSet_), 60);
	}

	/** @brief Shows a number in the field. */
	void CharacterTab::SetNumber(const std::wstring& text, bool canChange) const
	{
		SetText(number_, text);
		EnableWindow(number_, canChange);
		EnableWindow(set_, canChange);
	}

	/** @brief Lets the admin type another number at once. */
	void CharacterTab::FocusNumber() const
	{
		SetFocus(number_);
		SendMessageW(number_, EM_SETSEL, 0, -1);
	}

	/** @brief Sees the keys before the controls do. */
	bool CharacterTab::OnKey(HWND control, WPARAM key)
	{
		if (!number_ || control != number_ || key != VK_RETURN)
			return false;
		onSet_();
		return true;
	}

	/** @brief Finds which row is selected, if the keys are numbers. */
	std::optional<size_t> CharacterTab::GetIndex() const
	{
		const auto* row = list_.GetSelected();
		return row ? std::optional<size_t>(std::stoul(row->key)) : std::nullopt;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// EquipmentTab
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Lets the admin choose what is at the selected place. */
	void EquipmentTab::Change()
	{
		const auto index = GetIndex();
		if (!index)
			return;

		auto& slot = layout_.slots[*index];
		std::vector<GameListItem> items;
		for (const uint choice : slot.choices)
		{
			if (const auto* item = GetSnapshot().Find(GameList::Equipment, choice))
				items.push_back(*item);
		}
		if (const auto chosen = PickFromItems(Handle(), items))
		{
			slot.item = {.archetype = *chosen, .hardpoint = slot.hardpoint};
			ShowSlots();
		}
	}

	/** @brief Removes what is at the selected place. */
	void EquipmentTab::RemoveItem()
	{
		if (const auto index = GetIndex())
			layout_.slots[*index].item = {};
		ShowSlots();
	}

	/** @brief Shows what is mounted. */
	void EquipmentTab::ShowSlots()
	{
		std::vector<Row> rows;
		for (size_t i = 0; i < layout_.slots.size(); i++)
		{
			const auto& slot = layout_.slots[i];
			rows.push_back({std::to_wstring(i),
			    {ToWide(slot.kind),
			        slot.hardpoint.empty() ? L"inside" : ToWide(slot.hardpoint),
			        slot.item.archetype ? GetSnapshot().GetName(GameList::Equipment, slot.item.archetype) : L""}});
		}
		list_.SetRows(std::move(rows));
		OnSelect();
	}

	/** @brief Switches the buttons on or off when another place is selected. */
	void EquipmentTab::OnSelect() const
	{
		const auto index = GetIndex();
		EnableWindow(change_, index && !layout_.slots[*index].choices.empty());
		EnableWindow(remove_, index && layout_.slots[*index].item.archetype != 0);
	}

	/** @brief Creates the controls of the panel. */
	void EquipmentTab::OnCreate()
	{
		list_.Create(*this, {{L"What", 130}, {L"Where", 200}, {L"Equipment", 200, true}});
		list_.OnSelect([this] { OnSelect(); });
		list_.OnDoubleClick([this] { Change(); });
		change_ = Place(AddButton(L"Change...", [this] { Change(); }), 100);
		remove_ = Place(AddButton(L"Remove", [this] { RemoveItem(); }), 100);
		Place(AddButton(L"Standard equipment", [this] { onStandard_(); }), 150);
		AddNote();
		SetNote(L"Without a power plant and an engine, the ship can't fly.");
	}

	/** @brief Shows another ship or other equipment. */
	void EquipmentTab::Set(ShipLayout layout)
	{
		layout_ = std::move(layout);
		ShowSlots();
	}

	/** @brief Finds what is mounted. */
	std::vector<CharacterItem> EquipmentTab::GetEquipment() const
	{
		std::vector<CharacterItem> equipment;
		for (const auto& slot : layout_.slots)
		{
			if (slot.item.archetype)
				equipment.push_back(slot.item);
		}
		return equipment;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// CargoTab
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Shows the cargo. */
	void CargoTab::ShowCargo()
	{
		std::vector<Row> rows;
		float volume = 0;
		for (size_t i = 0; i < cargo_.size(); i++)
		{
			const auto& item = cargo_[i];
			const auto type = std::ranges::find(types_, item.archetype, &CargoType::archetype);
			const float itemVolume = type == types_.end() ? 0 : type->volume * static_cast<float>(item.count);
			volume += itemVolume;
			rows.push_back({std::to_wstring(i),
			    {GetSnapshot().GetName(GameList::Equipment, item.archetype),
			        std::to_wstring(item.count),
			        std::format(L"{:g}", itemVolume),
			        item.isMission ? L"yes" : L""}});
		}
		list_.SetRows(std::move(rows));
		SetNote(std::format(L"{:g} of {:g} used{}", volume, holdSize_, volume > holdSize_ ? L", which is too much" : L""));
		OnSelect();
	}

	/** @brief Adds something that the admin chooses. */
	void CargoTab::AddItem()
	{
		std::vector<GameListItem> items;
		for (const auto& type : types_)
		{
			if (const auto* item = GetSnapshot().Find(GameList::Equipment, type.archetype))
				items.push_back(*item);
		}
		const auto chosen = PickFromItems(Handle(), items);
		if (!chosen)
			return;

		Hk::ShipEquipment::AddCargo(cargo_, *std::ranges::find(types_, *chosen, &CargoType::archetype), 1, false);
		ShowCargo();
		const auto added = std::ranges::find(cargo_ | std::views::reverse, *chosen, &CharacterItem::archetype).base() - cargo_.begin() - 1;
		list_.Select(std::to_wstring(added));
		OnSelect();
		FocusNumber();
	}

	/** @brief Changes how many there are of the selected cargo. */
	void CargoTab::SetCount()
	{
		const auto index = GetIndex();
		const auto count = GetNumber();
		if (!index || !count || *count < 1 || *count > 1e6)
		{
			SetNote(L"The number has to be at least 1.");
			return;
		}
		cargo_[*index].count = static_cast<uint>(*count);
		ShowCargo();
	}

	/** @brief Removes the selected cargo. */
	void CargoTab::RemoveItem()
	{
		if (const auto index = GetIndex())
			cargo_.erase(cargo_.begin() + static_cast<ptrdiff_t>(*index));
		list_.Select(L"");
		ShowCargo();
	}

	/** @brief Switches the buttons on or off when other cargo is selected. */
	void CargoTab::OnSelect() const
	{
		const auto index = GetIndex();
		const auto type = index ? std::ranges::find(types_, cargo_[*index].archetype, &CargoType::archetype) : types_.end();
		const bool canCount = type != types_.end() && type->isCombinable;
		SetNumber(index ? std::to_wstring(cargo_[*index].count) : L"", canCount);
		EnableWindow(remove_, index.has_value());
	}

	/** @brief Creates the controls of the panel. */
	void CargoTab::OnCreate()
	{
		list_.Create(*this, {{L"Name", 200, true}, {L"Number", 80}, {L"Room", 80}, {L"For a mission", 100}});
		list_.OnSelect([this] { OnSelect(); });
		Place(AddButton(L"Add...", [this] { AddItem(); }), 100);
		remove_ = Place(AddButton(L"Remove", [this] { RemoveItem(); }), 100);
		PlaceNumber(L"Number", 50, [this] { SetCount(); });
		AddNote();
	}

	/** @brief Shows cargo. */
	void CargoTab::Set(std::vector<CharacterItem> cargo, std::vector<CargoType> types)
	{
		cargo_ = std::move(cargo);
		types_ = std::move(types);
		ShowCargo();
	}

	/** @brief Shows how much room another ship has. */
	void CargoTab::SetHoldSize(float size)
	{
		holdSize_ = size;
		ShowCargo();
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// ReputationTab
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Shows what the factions think. */
	void ReputationTab::ShowReputation()
	{
		std::vector<Row> rows;
		for (const auto& faction : GetSnapshot().GetList(GameList::Factions))
		{
			const auto nickname = ToLower(faction.nickname);
			const auto found = reputation_.find(nickname);
			const float value = found == reputation_.end() ? 0 : found->second;
			rows.push_back(
			    {ToWide(nickname), {faction.name.empty() ? ToWide(faction.nickname) : faction.name, ToWide(faction.nickname), std::format(L"{:.2f}", value)}});
		}
		list_.SetRows(std::move(rows));
		SetNote(L"From -1 (hostile) to 1 (friendly)");
		OnSelect();
	}

	/** @brief Changes what the selected faction thinks. */
	void ReputationTab::SetValue()
	{
		const auto* row = list_.GetSelected();
		const auto value = GetNumber();
		if (!row || !value || *value < -1 || *value > 1)
		{
			SetNote(L"The number has to be from -1 (hostile) to 1 (friendly).");
			return;
		}
		reputation_[ToNarrow(row->key)] = static_cast<float>(*value);
		ShowReputation();
	}

	/** @brief Lets all factions think what they think of a new character. */
	void ReputationTab::Reset()
	{
		for (const auto& [faction, value] : first_)
			reputation_[faction] = value;
		ShowReputation();
	}

	/** @brief Switches the buttons on or off when another faction is selected. */
	void ReputationTab::OnSelect() const
	{
		const auto* row = list_.GetSelected();
		SetNumber(row ? row->cells[2] : L"", row != nullptr);
	}

	/** @brief Creates the controls of the panel. */
	void ReputationTab::OnCreate()
	{
		list_.Create(*this, {{L"Faction", 200, true}, {L"Nickname", 200}, {L"Reputation", 100}});
		list_.OnSelect([this] { OnSelect(); });
		PlaceNumber(L"Reputation", 65, [this] { SetValue(); });
		Place(AddButton(L"Like a new character", [this] { Reset(); }), 150);
		AddNote();
	}

	/** @brief Shows the reputation of a character. */
	void ReputationTab::Set(std::map<std::string, float> reputation, std::map<std::string, float> first)
	{
		reputation_ = std::move(reputation);
		first_ = std::move(first);
		ShowReputation();
	}
} // namespace Window

#include "Window/CharacterWindow.hpp"
#include "Admin/AdminConsole.hpp"
#include "Features/CharacterEditor.hpp"
#include "Window/Field.hpp"
#include "Window/Pages.hpp"
#include "Window/Picker.hpp"
#include "Window/Popup.hpp"

namespace Window
{
	constexpr auto ON_BASE = L"On a base";
	constexpr auto IN_SPACE = L"In space";

	/**
	 * @brief Finds what players call something of the game.
	 * @param list The list of the game that it is from.
	 * @param id The ID.
	 * @return The name, or the nickname if it has none, or the ID if the game doesn't have it.
	 */
	static std::wstring GetNameOf(GameList list, uint id)
	{
		const auto* item = GetSnapshot().Find(list, id);
		if (!item)
			return std::format(L"{} (unknown)", id);
		return item->name.empty() ? ToWide(item->nickname) : item->name;
	}

	/**
	 * @brief Reads a number that was entered.
	 * @param text The text.
	 * @return The number, or nothing if it is none.
	 */
	static std::optional<float> ReadNumber(const std::wstring& text)
	{
		wchar_t* end = nullptr;
		const float value = wcstof(text.c_str(), &end);
		return text.empty() || *end ? std::nullopt : std::optional(value);
	}

	/** @brief One of the tabs of the window: a table, and a row of controls below it. */
	class CharacterTab : public Panel
	{
		/** @brief A control below the table. */
		struct Control
		{
			HWND handle = nullptr;
			int width = 0; // on a normal screen
			bool isText = false;
		};

		std::vector<Control> controls_;
		HWND note_ = nullptr; // gets the room that is left

		/** @brief Moves the controls when the size of the panel has changed. */
		void OnSize(int width, int height) override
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

	  protected:
		List list_;

		/**
		 * @brief Places a control below the table, next to the ones before.
		 * @param control The control.
		 * @param width The width on a normal screen.
		 * @param isText Whether it is only a text.
		 * @return The control.
		 */
		HWND Place(HWND control, int width, bool isText = false)
		{
			controls_.push_back({control, width, isText});
			return control;
		}

		/** @brief Creates the text at the end of the row. */
		void AddNote() { note_ = AddLabel(L""); }

		/**
		 * @brief Shows a text at the end of the row.
		 * @param text The text.
		 */
		void SetNote(const std::wstring& text) const { SetText(note_, text); }

		/**
		 * @brief Finds which row is selected, if the keys are numbers.
		 * @return The number, or nothing if none is selected.
		 */
		std::optional<size_t> GetIndex() const
		{
			const auto* row = list_.GetSelected();
			return row ? std::optional<size_t>(std::stoul(row->key)) : std::nullopt;
		}
	};

	/** @brief What is mounted on the ship. */
	class EquipmentTab final : public CharacterTab
	{
		ShipLayout layout_;
		HWND change_ = nullptr;
		HWND remove_ = nullptr;

		/** @brief Lets the admin choose what is at the selected place. */
		void Change()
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
		void RemoveItem()
		{
			if (const auto index = GetIndex())
				layout_.slots[*index].item = {};
			ShowSlots();
		}

		/** @brief Shows what is mounted. */
		void ShowSlots()
		{
			std::vector<Row> rows;
			for (size_t i = 0; i < layout_.slots.size(); i++)
			{
				const auto& slot = layout_.slots[i];
				rows.push_back({std::to_wstring(i),
				    {ToWide(slot.kind),
				        slot.hardpoint.empty() ? L"inside" : ToWide(slot.hardpoint),
				        slot.item.archetype ? GetNameOf(GameList::Equipment, slot.item.archetype) : L""}});
			}
			list_.SetRows(std::move(rows));
			OnSelect();
		}

		/** @brief Switches the buttons on or off when another place is selected. */
		void OnSelect() const
		{
			const auto index = GetIndex();
			EnableWindow(change_, index && !layout_.slots[*index].choices.empty());
			EnableWindow(remove_, index && layout_.slots[*index].item.archetype != 0);
		}

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			list_.Create(*this, {{L"What", 130}, {L"Where", 200}, {L"Equipment", 200, true}});
			list_.OnSelect([this] { OnSelect(); });
			list_.OnDoubleClick([this] { Change(); });
			change_ = Place(AddButton(L"Change...", [this] { Change(); }), 100);
			remove_ = Place(AddButton(L"Remove", [this] { RemoveItem(); }), 100);
			standard = Place(AddButton(L"Standard equipment", [this] { onStandard(); }), 150);
			AddNote();
			SetNote(L"Without a power plant and an engine, the ship can't fly.");
		}

	  public:
		HWND standard = nullptr;
		std::function<void()> onStandard;

		/**
		 * @brief Shows another ship or other equipment.
		 * @param layout What the ship can have, and what is mounted.
		 */
		void Set(ShipLayout layout)
		{
			layout_ = std::move(layout);
			ShowSlots();
		}

		/**
		 * @brief The ship with its equipment.
		 * @return What was set last, with the changes of the admin.
		 */
		const ShipLayout& Get() const { return layout_; }

		/**
		 * @brief Finds what is mounted.
		 * @return The equipment.
		 */
		std::vector<CharacterItem> GetEquipment() const
		{
			std::vector<CharacterItem> equipment;
			for (const auto& slot : layout_.slots)
			{
				if (slot.item.archetype)
					equipment.push_back(slot.item);
			}
			return equipment;
		}
	};

	/** @brief What is in the cargo hold. */
	class CargoTab final : public CharacterTab
	{
		std::vector<CharacterItem> cargo_;
		std::vector<CargoType> types_;
		float holdSize_ = 0;
		HWND count_ = nullptr;
		HWND set_ = nullptr;
		HWND remove_ = nullptr;

		/** @brief Shows the cargo. */
		void ShowCargo()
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
				    {GetNameOf(GameList::Equipment, item.archetype),
				        std::to_wstring(item.count),
				        std::format(L"{:g}", itemVolume),
				        item.isMission ? L"yes" : L""}});
			}
			list_.SetRows(std::move(rows));
			SetNote(std::format(L"{:g} of {:g} used{}", volume, holdSize_, volume > holdSize_ ? L", which is too much" : L""));
			OnSelect();
		}

		/** @brief Adds something that the admin chooses. */
		void AddItem()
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

			CharacterEditor::AddCargo(cargo_, *std::ranges::find(types_, *chosen, &CargoType::archetype), 1, false);
			ShowCargo();
			const auto added = std::ranges::find(cargo_ | std::views::reverse, *chosen, &CharacterItem::archetype).base() - cargo_.begin() - 1;
			list_.Select(std::to_wstring(added));
			OnSelect();
			SetFocus(count_);
			SendMessageW(count_, EM_SETSEL, 0, -1);
		}

		/** @brief Changes how many there are of the selected cargo. */
		void SetCount()
		{
			const auto index = GetIndex();
			const auto count = ReadNumber(Trim(GetText(count_)));
			if (!index || !count || *count < 1 || *count > 1e6f)
			{
				SetNote(L"The number has to be at least 1.");
				return;
			}
			cargo_[*index].count = static_cast<uint>(*count);
			ShowCargo();
		}

		/** @brief Removes the selected cargo. */
		void RemoveItem()
		{
			if (const auto index = GetIndex())
				cargo_.erase(cargo_.begin() + static_cast<ptrdiff_t>(*index));
			list_.Select(L"");
			ShowCargo();
		}

		/** @brief Switches the buttons on or off when other cargo is selected. */
		void OnSelect() const
		{
			const auto index = GetIndex();
			const auto type = index ? std::ranges::find(types_, cargo_[*index].archetype, &CargoType::archetype) : types_.end();
			const bool canCount = type != types_.end() && type->isCombinable;
			SetText(count_, index ? std::to_wstring(cargo_[*index].count) : L"");
			EnableWindow(count_, canCount);
			EnableWindow(set_, canCount);
			EnableWindow(remove_, index.has_value());
		}

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			list_.Create(*this, {{L"Name", 200, true}, {L"Number", 80}, {L"Room", 80}, {L"For a mission", 100}});
			list_.OnSelect([this] { OnSelect(); });
			Place(AddButton(L"Add...", [this] { AddItem(); }), 100);
			remove_ = Place(AddButton(L"Remove", [this] { RemoveItem(); }), 100);
			Place(AddLabel(L"Number"), 50, true);
			count_ = Place(AddTextField(), 80);
			set_ = Place(AddButton(L"Set", [this] { SetCount(); }), 60);
			AddNote();
		}

		/** @brief Sees the keys before the controls do. */
		bool OnKey(HWND control, WPARAM key) override
		{
			if (control != count_ || key != VK_RETURN)
				return false;
			SetCount();
			return true;
		}

	  public:
		/**
		 * @brief Shows cargo.
		 * @param cargo The cargo.
		 * @param types What can be in a cargo hold.
		 */
		void Set(std::vector<CharacterItem> cargo, std::vector<CargoType> types)
		{
			cargo_ = std::move(cargo);
			types_ = std::move(types);
			ShowCargo();
		}

		/**
		 * @brief Shows how much room another ship has.
		 * @param size The size of its cargo hold.
		 */
		void SetHoldSize(float size)
		{
			holdSize_ = size;
			ShowCargo();
		}

		/**
		 * @brief Finds what is in the cargo hold.
		 * @return The cargo.
		 */
		const std::vector<CharacterItem>& Get() const { return cargo_; }
	};

	/** @brief What the factions think of the character. */
	class ReputationTab final : public CharacterTab
	{
		std::map<std::string, float> reputation_;
		std::map<std::string, float> first_; // of new characters
		HWND value_ = nullptr;
		HWND set_ = nullptr;

		/**
		 * @brief Finds what a faction thinks.
		 * @param faction The nickname in lower case.
		 * @return From -1 (hostile) to 1 (friendly).
		 */
		float GetValue(const std::string& faction) const
		{
			const auto found = reputation_.find(faction);
			return found == reputation_.end() ? 0 : found->second;
		}

		/** @brief Shows what the factions think. */
		void ShowReputation()
		{
			std::vector<Row> rows;
			for (const auto& faction : GetSnapshot().GetList(GameList::Factions))
			{
				const auto nickname = ToLower(faction.nickname);
				rows.push_back({ToWide(nickname),
				    {faction.name.empty() ? ToWide(faction.nickname) : faction.name, ToWide(faction.nickname), std::format(L"{:.2f}", GetValue(nickname))}});
			}
			list_.SetRows(std::move(rows));
			SetNote(L"From -1 (hostile) to 1 (friendly)");
			OnSelect();
		}

		/** @brief Changes what the selected faction thinks. */
		void SetValue()
		{
			const auto* row = list_.GetSelected();
			const auto value = ReadNumber(Trim(GetText(value_)));
			if (!row || !value || *value < -1 || *value > 1)
			{
				SetNote(L"The number has to be from -1 (hostile) to 1 (friendly).");
				return;
			}
			reputation_[ToNarrow(row->key)] = *value;
			ShowReputation();
		}

		/** @brief Switches the buttons on or off when another faction is selected. */
		void OnSelect() const
		{
			const auto* row = list_.GetSelected();
			SetText(value_, row ? row->cells[2] : L"");
			EnableWindow(value_, row != nullptr);
			EnableWindow(set_, row != nullptr);
		}

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			list_.Create(*this, {{L"Faction", 200, true}, {L"Nickname", 200}, {L"Reputation", 100}});
			list_.OnSelect([this] { OnSelect(); });
			Place(AddLabel(L"Reputation"), 65, true);
			value_ = Place(AddTextField(), 80);
			set_ = Place(AddButton(L"Set", [this] { SetValue(); }), 60);
			Place(AddButton(L"Like a new character",
			          [this] {
				          for (const auto& [faction, value] : first_)
					          reputation_[faction] = value;
				          ShowReputation();
			          }),
			    150);
			AddNote();
		}

		/** @brief Sees the keys before the controls do. */
		bool OnKey(HWND control, WPARAM key) override
		{
			if (control != value_ || key != VK_RETURN)
				return false;
			SetValue();
			return true;
		}

	  public:
		/**
		 * @brief Shows the reputation of a character.
		 * @param reputation The reputation.
		 * @param first The reputation of new characters.
		 */
		void Set(std::map<std::string, float> reputation, std::map<std::string, float> first)
		{
			reputation_ = std::move(reputation);
			first_ = std::move(first);
			ShowReputation();
		}

		/**
		 * @brief Finds what the factions think.
		 * @return The reputation.
		 */
		const std::map<std::string, float>& Get() const { return reputation_; }
	};

	/** @brief Everything that the window needs from the server. */
	struct CharacterAnswer
	{
		std::wstring mistake; // why the character can't be read, or empty
		CharacterDetails details;
		ShipLayout layout;
		std::vector<CargoType> cargoTypes;
		std::map<std::string, float> firstReputation;
	};

	/** @brief The window to change a character. */
	class CharacterWindow final : public Popup
	{
		std::wstring name_;
		std::optional<CharacterDetails> before_; // once the server has read the character

		std::unique_ptr<Field> credits_;
		std::unique_ptr<Field> place_;
		std::unique_ptr<Field> base_;
		std::unique_ptr<Field> system_;
		std::vector<std::unique_ptr<Field>> position_;
		HWND shipLabel_ = nullptr;
		HWND ship_ = nullptr;
		HWND changeShip_ = nullptr;
		HWND tabs_ = nullptr;
		EquipmentTab equipment_;
		CargoTab cargo_;
		ReputationTab reputation_;
		std::array<CharacterTab*, 3> pages_ = {&equipment_, &cargo_, &reputation_};
		size_t current_ = 0;
		HWND note_ = nullptr;
		HWND mistake_ = nullptr;
		HWND save_ = nullptr;
		HWND cancel_ = nullptr;

		/** @brief Asks the server for the character. */
		void Load()
		{
			SetText(mistake_, L"Reading the character...");
			AskServer([this, name = name_, lists = GetSnapshot().gameLists]() -> std::function<void()> {
				auto answer = std::make_shared<CharacterAnswer>();
				if (const auto details = CharacterEditor::Read(name); details.has_error() || !lists)
					answer->mistake = Hk::Err::ErrGetText(details.has_error() ? details.error() : Error::UnknownError);
				else
				{
					answer->details = details.value();
					answer->layout = CharacterEditor::GetLayout(answer->details.ship, answer->details.equipment, *lists);
					answer->cargoTypes = CharacterEditor::GetCargoTypes(*lists);
					answer->firstReputation = CharacterEditor::GetFirstReputation();
				}
				return [this, answer] {
					ShowCharacter(*answer);
				};
			});
		}

		/**
		 * @brief Shows the character when the server has read it.
		 * @param answer What the server has answered.
		 */
		void ShowCharacter(const CharacterAnswer& answer)
		{
			SetText(mistake_, answer.mistake);
			if (!answer.mistake.empty())
				return;

			const auto& details = answer.details;
			before_ = details;
			credits_->SetValue(std::to_wstring(details.credits));
			place_->SetValue(details.base.empty() ? IN_SPACE : ON_BASE);
			base_->SetValue(ToWide(details.base));
			system_->SetValue(ToWide(details.system));
			const auto& position = details.position;
			for (size_t i = 0; i < position_.size(); i++)
				position_[i]->SetValue(std::format(L"{}", std::array {position.x, position.y, position.z}[i]));
			ShowShip(answer.layout);
			cargo_.Set(details.cargo, answer.cargoTypes);
			reputation_.Set(details.reputation, answer.firstReputation);
			ShowPlace();
			SetReady(true);
		}

		/**
		 * @brief Shows another ship or other equipment.
		 * @param layout What the ship can have, and what is mounted.
		 */
		void ShowShip(const ShipLayout& layout)
		{
			SetText(ship_, GetNameOf(GameList::Ships, layout.ship));
			equipment_.Set(layout);
			cargo_.SetHoldSize(layout.holdSize);
		}

		/**
		 * @brief Switches the controls on or off, because nothing can be changed while the server is busy with it.
		 * @param isReady Whether they are on.
		 */
		void SetReady(bool isReady) const
		{
			for (HWND control : {save_, changeShip_, equipment_.Handle(), cargo_.Handle(), reputation_.Handle()})
				EnableWindow(control, isReady);
		}

		/** @brief Shows the fields for a base or those for space. */
		void ShowPlace()
		{
			const bool isInSpace = place_->GetValue() == IN_SPACE;
			base_->Show(!isInSpace);
			system_->Show(isInSpace);
			for (const auto& field : position_)
				field->Show(isInSpace);
		}

		/** @brief Lets the admin choose another ship. */
		void ChangeShip()
		{
			if (const auto ship = PickFromItems(Handle(), GetSnapshot().GetList(GameList::Ships)))
				MountStandard(*ship);
		}

		/**
		 * @brief Gives the character a ship as it is sold.
		 * @param ship The ship.
		 */
		void MountStandard(uint ship)
		{
			SetReady(false);
			AskServer([this, ship, current = equipment_.GetEquipment(), lists = GetSnapshot().gameLists]() -> std::function<void()> {
				auto equipment = CharacterEditor::GetStandardEquipment(ship);
				if (equipment.empty()) // Nobody sells it. It needs an engine nevertheless.
					std::ranges::copy_if(current, std::back_inserter(equipment), [](const CharacterItem& item) { return item.hardpoint.empty(); });
				auto layout = CharacterEditor::GetLayout(ship, equipment, *lists);
				return [this, layout = std::move(layout)] {
					ShowShip(layout);
					SetReady(true);
				};
			});
		}

		/**
		 * @brief Finds what is wrong with what was entered.
		 * @return The reason, or an empty text.
		 */
		std::wstring GetMistake() const
		{
			const bool isInSpace = place_->GetValue() == IN_SPACE;
			std::vector<const Field*> fields = {credits_.get(), isInSpace ? system_.get() : base_.get()};
			for (const auto& field : position_)
			{
				if (isInSpace)
					fields.push_back(field.get());
			}
			for (const auto* field : fields)
			{
				if (const auto mistake = field->GetMistake(); !mistake.empty())
					return mistake;
				if (const auto& info = field->GetInfo(); info.list != GameList::None && !IsKnown(info.list, field->GetValue()))
					return std::format(L"{} is not in the list.", info.name);
			}
			if (isInSpace && std::ranges::all_of(position_, [](const auto& field) { return ReadNumber(field->GetValue()) == 0.f; }))
				return L"There is a sun in the middle of most systems. Enter another position.";
			return L"";
		}

		/** @brief Saves what was changed, and closes the window if it worked. */
		void Save()
		{
			const auto mistake = GetMistake();
			SetText(mistake_, mistake);
			if (!before_ || !mistake.empty())
				return;

			auto after = *before_;
			after.credits = wcstoul(credits_->GetValue().c_str(), nullptr, 10);
			after.base.clear();
			if (place_->GetValue() == IN_SPACE)
			{
				after.system = ToNarrow(system_->GetValue());
				const auto getNumber = [this](size_t index) {
					return wcstof(position_[index]->GetValue().c_str(), nullptr);
				};
				after.position = {getNumber(0), getNumber(1), getNumber(2)};
			}
			else if (after.base = ToNarrow(base_->GetValue()); _stricmp(after.base.c_str(), before_->base.c_str()) == 0)
				after.system = before_->system;
			after.ship = equipment_.Get().ship;
			after.equipment = equipment_.GetEquipment();
			after.cargo = cargo_.Get();
			after.reputation = reputation_.Get();

			SetReady(false);
			SetText(mistake_, L"Saving...");
			AskServer([this, before = *before_, after]() -> std::function<void()> {
				const auto result = CharacterEditor::Save(before, after);
				const auto name = ToNarrow(before.name);
				AddLog(LogType::AdminCmds, LogLevel::Info, std::format("Admin console: {} {} in the window", result ? "changed" : "could not change", name));
				AdminConsole::admin.Answer(result, std::format("Saved {}.", name));
				return [this, text = result.has_error() ? Hk::Err::ErrGetText(result.error()) : L""] {
					SetText(mistake_, text);
					SetReady(true);
					if (text.empty())
						Finish();
				};
			});
		}

		/**
		 * @brief Shows another tab.
		 * @param index The number of the tab.
		 */
		void ShowTab(size_t index)
		{
			current_ = index;
			for (size_t i = 0; i < pages_.size(); i++)
				ShowWindow(pages_[i]->Handle(), i == index ? SW_SHOW : SW_HIDE);
			SetWindowPos(pages_[index]->Handle(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
		}

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			shipLabel_ = AddLabel(L"Ship");
			ship_ = AddTextField(ES_AUTOHSCROLL | ES_READONLY);
			changeShip_ = AddButton(L"Change...", [this] { ChangeShip(); });

			using Kind = FieldInfo::Kind;
			credits_ = std::make_unique<Field>(*this, FieldInfo {.name = L"Credits", .kind = Kind::Number, .isOneWord = true});
			place_ = std::make_unique<Field>(*this, FieldInfo {.name = L"Place", .kind = Kind::Choice, .choices = {ON_BASE, IN_SPACE}});
			place_->OnChoice([this] { ShowPlace(); });
			base_ = std::make_unique<Field>(*this, FieldInfo {.name = L"Base", .isOneWord = true, .list = GameList::Bases});
			system_ = std::make_unique<Field>(*this, FieldInfo {.name = L"System", .isOneWord = true, .list = GameList::Systems});
			for (const auto* axis : {L"X", L"Y", L"Z"})
				position_.push_back(std::make_unique<Field>(*this, FieldInfo {.name = axis, .kind = Kind::Number, .isOneWord = true}));

			tabs_ = Add(WC_TABCONTROLW, L"", WS_TABSTOP | WS_CLIPSIBLINGS);
			OnNotify(tabs_, [this](const NMHDR& message) {
				if (message.code == TCN_SELCHANGE)
					ShowTab(SendMessageW(tabs_, TCM_GETCURSEL, 0, 0));
				return 0;
			});
			constexpr std::array titles = {L"Equipment", L"Cargo", L"Reputation"};
			for (size_t i = 0; i < pages_.size(); i++)
			{
				TCITEMW tab {TCIF_TEXT};
				tab.pszText = const_cast<wchar_t*>(titles[i]);
				SendMessageW(tabs_, TCM_INSERTITEMW, i, reinterpret_cast<LPARAM>(&tab));
				pages_[i]->Create(Handle());
			}
			equipment_.onStandard = [this] {
				MountStandard(equipment_.Get().ship);
			};

			note_ = AddLabel(L"If someone is on this account, they are kicked when you save. The tab Characters can undo the last change.");
			mistake_ = AddLabel(L"");
			save_ = AddButton(L"Save", [this] { Save(); });
			cancel_ = AddButton(L"Cancel", [this] { Finish(); });
			ShowTab(0);
			ShowPlace();
			SetReady(false);
			Load();
		}

		/** @brief Moves the controls when the size of the panel has changed. */
		void OnSize(int width, int height) override
		{
			const int gap = Scale(GAP);
			const int row = Scale(ROW);
			const int field = Scale(Field::HEIGHT);
			const int label = field - row;
			const int button = Scale(100);

			const int ship = Scale(300);
			MoveWindow(shipLabel_, gap, gap, ship, label, TRUE);
			MoveWindow(ship_, gap, gap + label, ship, row, TRUE);
			MoveWindow(changeShip_, 2 * gap + ship, gap + label, button, row, TRUE);
			credits_->Move(4 * gap + ship + button, gap, Scale(130));

			const int second = 2 * gap + field;
			const int place = Scale(110);
			const int list = Scale(300);
			place_->Move(gap, second, place);
			base_->Move(2 * gap + place, second, list);
			system_->Move(2 * gap + place, second, list);
			for (size_t i = 0; i < position_.size(); i++)
				position_[i]->Move(3 * gap + place + list + static_cast<int>(i) * (Scale(90) + gap), second, Scale(90));

			const int top = second + field + gap;
			const int buttons = height - row - gap;
			const int note = buttons - row;
			MoveWindow(tabs_, gap, top, width - 2 * gap, note - top - gap, TRUE);
			RECT area {gap, top, width - gap, note - gap};
			SendMessageW(tabs_, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&area));
			InflateRect(&area, -gap / 2, -gap / 2);
			for (const auto* page : pages_)
				MoveWindow(page->Handle(), area.left, area.top, area.right - area.left, area.bottom - area.top, TRUE);

			MoveWindow(note_, gap, note, width - 2 * gap, row, TRUE);
			MoveWindow(mistake_, gap, buttons + Scale(4), width - 2 * button - 4 * gap, row, TRUE);
			MoveWindow(save_, width - 2 * (button + gap), buttons, button, row, TRUE);
			MoveWindow(cancel_, width - button - gap, buttons, button, row, TRUE);
		}

		/** @brief Sees the keys before the controls do. */
		bool OnKey(HWND control, WPARAM key) override { return pages_[current_]->OnKey(control, key) || Popup::OnKey(control, key); }

	  public:
		explicit CharacterWindow(std::wstring name) : name_(std::move(name)) {}

		/**
		 * @brief Shows the window until it is closed.
		 * @param parent The window that it is a part of.
		 */
		void Edit(HWND parent) { Run(parent, L"Edit " + name_, {800, 620}); }
	};

	/** @brief Opens the window to change a character. */
	void EditCharacter(HWND parent, const std::wstring& character)
	{
		CharacterWindow(character).Edit(parent);
	}
} // namespace Window

#include "Window/CharacterWindow.hpp"
#include "Admin/AdminConsole.hpp"
#include "Features/CharacterEditor.hpp"
#include "Window/CharacterTabs.hpp"
#include "Window/Field.hpp"
#include "Window/Pages.hpp"
#include "Window/Picker.hpp"
#include "Window/Popup.hpp"

namespace Window
{
	constexpr auto ON_BASE = L"On a base";
	constexpr auto IN_SPACE = L"In space";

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
		EquipmentTab equipment_ {[this] { MountStandard(equipment_.GetShip()); }};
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
					answer->layout = ShipEquipment::GetLayout(answer->details.ship, answer->details.equipment, *lists);
					answer->cargoTypes = ShipEquipment::GetCargoTypes(*lists);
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
			SetText(ship_, GetSnapshot().GetName(GameList::Ships, layout.ship));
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
				auto equipment = ShipEquipment::GetStandard(ship);
				if (equipment.empty()) // Nobody sells it. It needs an engine nevertheless.
					std::ranges::copy_if(current, std::back_inserter(equipment), [](const CharacterItem& item) { return item.hardpoint.empty(); });
				auto layout = ShipEquipment::GetLayout(ship, equipment, *lists);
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
			if (isInSpace && std::ranges::all_of(position_, [](const auto& field) { return ReadNumber(field->GetValue()) == 0; }))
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
					return static_cast<float>(ReadNumber(position_[index]->GetValue()).value_or(0));
				};
				after.position = {getNumber(0), getNumber(1), getNumber(2)};
			}
			else if (after.base = ToNarrow(base_->GetValue()); _stricmp(after.base.c_str(), before_->base.c_str()) == 0)
				after.system = before_->system;
			after.ship = equipment_.GetShip();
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

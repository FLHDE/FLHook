#pragma once
#include "Helpers/Player/ShipEquipment.hpp"
#include "Window/Controls.hpp"

namespace Window
{
	/** @brief One of the tabs of the window to change a character: a table, and a row of controls below it. */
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
		HWND number_ = nullptr;
		HWND set_ = nullptr;
		std::function<void()> onSet_;
		HWND note_ = nullptr; // gets the room that is left

		void OnSize(int width, int height) override;

	  protected:
		List list_;

		/**
		 * @brief Places a control below the table, next to the ones before.
		 * @param control The control.
		 * @param width The width on a normal screen.
		 * @param isText Whether it is only a text.
		 * @return The control.
		 */
		HWND Place(HWND control, int width, bool isText = false);

		/**
		 * @brief Places a field for a number of the selected row, with a button that takes it over. The Enter key does the same.
		 * @param text The text in front of it.
		 * @param width The width of the text on a normal screen.
		 * @param onSet Is called to take the number over.
		 */
		void PlaceNumber(const std::wstring& text, int width, std::function<void()> onSet);

		/**
		 * @brief Shows a number in the field.
		 * @param text The number, or an empty text.
		 * @param canChange Whether it can be changed.
		 */
		void SetNumber(const std::wstring& text, bool canChange) const;

		/**
		 * @brief Reads the number in the field.
		 * @return The number, or nothing if it is none.
		 */
		std::optional<double> GetNumber() const { return ReadNumber(Trim(GetText(number_))); }

		/** @brief Lets the admin type another number at once. */
		void FocusNumber() const;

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
		std::optional<size_t> GetIndex() const;

	  public:
		bool OnKey(HWND control, WPARAM key) override;
	};

	/** @brief What is mounted on the ship. */
	class EquipmentTab final : public CharacterTab
	{
		ShipLayout layout_;
		std::function<void()> onStandard_;
		HWND change_ = nullptr;
		HWND remove_ = nullptr;

		/** @brief Lets the admin choose what is at the selected place. */
		void Change();

		/** @brief Removes what is at the selected place. */
		void RemoveItem();

		/** @brief Shows what is mounted. */
		void ShowSlots();

		/** @brief Switches the buttons on or off when another place is selected. */
		void OnSelect() const;
		void OnCreate() override;

	  public:
		/**
		 * @brief Creates the tab.
		 * @param onStandard Is called when the admin wants the equipment with which the ship is sold.
		 */
		explicit EquipmentTab(std::function<void()> onStandard) : onStandard_(std::move(onStandard)) {}

		/**
		 * @brief Shows another ship or other equipment.
		 * @param layout What the ship can have, and what is mounted.
		 */
		void Set(ShipLayout layout);

		/**
		 * @brief The ship.
		 * @return The archetype of the ship that was set last.
		 */
		uint GetShip() const { return layout_.ship; }

		/**
		 * @brief Finds what is mounted.
		 * @return The equipment.
		 */
		std::vector<CharacterItem> GetEquipment() const;
	};

	/** @brief What is in the cargo hold. */
	class CargoTab final : public CharacterTab
	{
		std::vector<CharacterItem> cargo_;
		std::vector<CargoType> types_;
		float holdSize_ = 0;
		HWND remove_ = nullptr;

		/** @brief Shows the cargo. */
		void ShowCargo();

		/** @brief Adds something that the admin chooses. */
		void AddItem();

		/** @brief Changes how many there are of the selected cargo. */
		void SetCount();

		/** @brief Removes the selected cargo. */
		void RemoveItem();

		/** @brief Switches the buttons on or off when other cargo is selected. */
		void OnSelect() const;
		void OnCreate() override;

	  public:
		/**
		 * @brief Shows cargo.
		 * @param cargo The cargo.
		 * @param types What can be in a cargo hold.
		 */
		void Set(std::vector<CharacterItem> cargo, std::vector<CargoType> types);

		/**
		 * @brief Shows how much room another ship has.
		 * @param size The size of its cargo hold.
		 */
		void SetHoldSize(float size);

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

		/** @brief Shows what the factions think. */
		void ShowReputation();

		/** @brief Changes what the selected faction thinks. */
		void SetValue();

		/** @brief Lets all factions think what they think of a new character. */
		void Reset();

		/** @brief Switches the buttons on or off when another faction is selected. */
		void OnSelect() const;
		void OnCreate() override;

	  public:
		/**
		 * @brief Shows the reputation of a character.
		 * @param reputation The reputation.
		 * @param first The reputation of new characters.
		 */
		void Set(std::map<std::string, float> reputation, std::map<std::string, float> first);

		/**
		 * @brief Finds what the factions think.
		 * @return The reputation.
		 */
		const std::map<std::string, float>& Get() const { return reputation_; }
	};
} // namespace Window

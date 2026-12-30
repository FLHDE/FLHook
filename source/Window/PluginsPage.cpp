#include "Admin/AdminConsole.hpp"
#include "Window/Pages.hpp"

namespace Window
{
	/** @brief The page with the plugins, where they can be switched on and off. */
	class PluginsPage final : public Page
	{
		List list_;
		HWND switch_ = nullptr;
		HWND reload_ = nullptr;
		HWND note_ = nullptr;
		HWND description_ = nullptr;

		/**
		 * @brief Finds the selected plugin.
		 * @return The plugin, or null if none is selected.
		 */
		const PluginView* GetSelected() const
		{
			const auto* row = list_.GetSelected();
			const auto& plugins = GetSnapshot().plugins;
			const auto plugin = row ? std::ranges::find(plugins, row->key, &PluginView::file) : plugins.end();
			return plugin == plugins.end() ? nullptr : &*plugin;
		}

		/**
		 * @brief Checks whether a plugin is switched on. If it can't be loaded or unloaded now, the switch is about the next start.
		 * @param plugin The plugin.
		 * @return True if that is the case.
		 */
		static bool IsOn(const PluginView& plugin) { return plugin.isLoaded && !plugin.mayUnload ? plugin.IsLoadedOnStart : plugin.isLoaded; }

		/** @brief Switches the selected plugin on or off. */
		void Switch() const
		{
			if (const auto* plugin = GetSelected())
				AdminConsole::Execute((IsOn(*plugin) ? L"disableplugin " : L"enableplugin ") + plugin->file);
		}

		/** @brief Loads the selected plugin again. */
		void Reload() const
		{
			if (const auto* plugin = GetSelected())
				AdminConsole::Execute(L"reloadplugin " + ToWide(plugin->shortName));
		}

		/** @brief Shows what can be done with the selected plugin. */
		void ShowButtons() const
		{
			const auto* plugin = GetSelected();
			SetText(switch_, plugin && IsOn(*plugin) ? L"Switch off" : L"Switch on");
			EnableWindow(switch_, plugin != nullptr);
			EnableWindow(reload_, plugin && plugin->isLoaded);

			if (!plugin)
				SetText(description_, L"");
			else
				SetText(description_, plugin->name.empty() ? L"This is not a plugin for this version of FLHook." : ToWide(plugin->description));
			if (!plugin)
				SetText(note_, L"Choose a plugin. What you switch on or off stays like that when the server starts again.");
			else if (plugin->isLoaded && !plugin->mayUnload)
				SetText(note_, L"This plugin can only be switched on and off when the server starts.");
			else
				SetText(note_, plugin->isLoaded ? L"Reload makes it read its settings again." : L"");
		}

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			list_.Create(*this, {{L"Plugin", 200, true}, {L"File", 220}, {L"Now", 80}, {L"When the server starts", 160}});
			list_.OnSelect([this] { ShowButtons(); });
			list_.OnDoubleClick([this] { Switch(); });
			switch_ = AddButton(L"Switch on", [this] { Switch(); });
			reload_ = AddButton(L"Reload", [this] { Reload(); });
			note_ = AddLabel(L"");
			description_ = AddLabel(L"");
			ShowButtons();
		}

		/** @brief Moves the controls when the size of the panel has changed. */
		void OnSize(int width, int height) override
		{
			const int gap = Scale(GAP);
			const int row = Scale(ROW);
			const int button = Scale(110);
			const int buttons = height - row;
			const int description = buttons - gap - 2 * row; // it has up to two lines
			list_.Move(0, 0, width, description - gap);
			MoveWindow(description_, 0, description, width, 2 * row, TRUE);
			MoveWindow(switch_, 0, buttons, button, row, TRUE);
			MoveWindow(reload_, button + gap, buttons, button, row, TRUE);
			MoveWindow(note_, 2 * (button + gap), buttons + Scale(4), width - 2 * (button + gap), row, TRUE);
		}

	  public:
		/** @brief Finds the text on the tab of this page. */
		const wchar_t* GetTitle() const override { return L"Plugins"; }

		/** @brief Shows new information. */
		void Refresh() override
		{
			std::vector<Row> rows;
			for (const auto& plugin : GetSnapshot().plugins)
			{
				rows.push_back({plugin.file,
				    {plugin.name.empty() ? plugin.file : ToWide(plugin.name),
				        plugin.file,
				        plugin.isLoaded ? L"On" : L"Off",
				        plugin.IsLoadedOnStart ? L"On" : L"Off"}});
			}
			list_.SetRows(std::move(rows));
			ShowButtons();
		}
	};

	/** @brief Creates the page with the plugins. */
	std::unique_ptr<Page> CreatePluginsPage()
	{
		return std::make_unique<PluginsPage>();
	}
} // namespace Window

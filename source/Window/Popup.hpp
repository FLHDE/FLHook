#pragma once
#include "Window/Controls.hpp"

#include <mutex>

namespace Window
{
	/** @brief A window in front of another one, which can't be used until this one is closed. */
	class Popup : public Panel
	{
		/** @brief What the thread of the game has left for the window. It stays valid if the window is closed before the answer is there. */
		struct Answers
		{
			std::mutex lock;
			std::vector<std::function<void()>> functions;
		};

		bool isOpen_ = true;
		HWND action_ = nullptr;
		HWND cancel_ = nullptr;
		std::shared_ptr<Answers> answers_ = std::make_shared<Answers>();

	  protected:
		/** @brief Closes the window. */
		void Finish() { isOpen_ = false; }

		/**
		 * @brief Creates the button for what the window is there for, and one to cancel.
		 * @param text The text on the first one.
		 * @param onClick Is called when the first one is clicked.
		 */
		void AddButtons(const std::wstring& text, std::function<void()> onClick);

		/**
		 * @brief Switches the first of these buttons on or off.
		 * @param isEnabled Whether it is on.
		 */
		void EnableAction(bool isEnabled) const { EnableWindow(action_, isEnabled); }

		/**
		 * @brief Moves these buttons to the lower right corner.
		 * @param width The width of the window in pixels.
		 * @param height The height of the window in pixels.
		 * @return Where they start, in pixels from the left.
		 */
		int MoveButtons(int width, int height) const;

		/**
		 * @brief Asks the server for something, without waiting for the answer.
		 * @param question Runs on the thread of the game, and must not use the window. It returns a function that shows the answer, which runs on the thread of
		 * the window, but only if the window is still open.
		 */
		void AskServer(std::function<std::function<void()>()> question) const;

		std::optional<LRESULT> OnMessage(UINT message, WPARAM wParam, LPARAM lParam) override;

	  public:
		/**
		 * @brief Shows the window until it is closed. The other windows go on, but can't be used meanwhile.
		 * @param parent A control in the window that it belongs to.
		 * @param title The title.
		 * @param size The size on a normal screen.
		 */
		void Run(HWND parent, const std::wstring& title, SIZE size);

		bool OnKey(HWND control, WPARAM key) override;
	};
} // namespace Window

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
		std::shared_ptr<Answers> answers_ = std::make_shared<Answers>();

	  protected:
		/** @brief Closes the window. */
		void Finish() { isOpen_ = false; }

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

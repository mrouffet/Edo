// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#include <cmath>

#define EDO_RHI_IMPLEMENTATION 1
#include "RenderTest.hpp"

namespace edo::UT::RHI
{
	void RenderTest::LoopRender()
	{
		bool bIsRunning = true;
		float totalTime = 0.0f;
		float accumulateTime = 0.0f;
		auto start = std::chrono::steady_clock::now();

		while (bIsRunning)
		{
			auto end = std::chrono::steady_clock::now();
			float deltaTime = std::chrono::duration_cast<std::chrono::duration<float, std::milli>>(end - start).count();
			accumulateTime += deltaTime;
			totalTime += deltaTime;
			start = end;

			// Fixed Update
			if (accumulateTime >= fixedTime)
			{
				accumulateTime = std::fmod(accumulateTime, fixedTime);

				// Process Events
				{
				#if !defined(EDO_RHI_UT_SELECT_TEST) || EDO_RHI_UT_SELECT_TEST == -1
					// Timeout
					if (totalTime >= maxTestTime)
					{
						bIsRunning = false;
					}
				#endif // EDO_RHI_UT_SELECT_TEST

				#if EDO_RHI_UT_SDL3
					SDL_Event e;
					if (SDL_PollEvent(&e))
					{
						if (e.type == SDL_EVENT_WINDOW_RESIZED)
						{
							int width = 0;
							int height = 0;
							SDL_GetWindowSize(window, &width, &height);

							device.WaitIdle();
							swapchain.Resize(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
						}

						if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_UP && e.key.key == SDLK_ESCAPE))
						{
							bIsRunning = false;
						}

						if (e.type == SDL_EVENT_KEY_UP && e.key.key == SDLK_F1)
						{
							SDL_SetWindowRelativeMouseMode(window, !SDL_GetWindowRelativeMouseMode(window));
						}
					}
				#elif EDO_RHI_UT_GLFW
					glfwPollEvents();

					// Resize handled by callback.

					static bool bEscPressed = false;
					if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
					{
						bEscPressed = true;
					}
					else if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_RELEASE && bEscPressed)
					{
						bEscPressed = false;
						bIsRunning = false;
					}

					static bool bF1Pressed = false;
					if (glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS)
					{
						bF1Pressed = true;
					}
					else if (glfwGetKey(window, GLFW_KEY_F1) == GLFW_RELEASE && bF1Pressed)
					{
						bF1Pressed = false;
						int mode = glfwGetInputMode(window, GLFW_CURSOR);
						glfwSetInputMode(window, GLFW_CURSOR, mode == GLFW_CURSOR_DISABLED ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_DISABLED);
					}
				#elif EDO_RHI_UT_SFML
					while (const std::optional event = window.pollEvent())
					{
						if (const auto* resized = event->getIf<sf::Event::Resized>())
						{
							device.WaitIdle();
							swapchain.Resize(resized->size.x, resized->size.y);
						}

						if (const auto* keyR = event->getIf<sf::Event::KeyReleased>())
						{
							if (keyR->scancode == sf::Keyboard::Scancode::Escape)
							{
								bIsRunning = false;
							}
							if (keyR->scancode == sf::Keyboard::Scancode::F1)
							{
								static bool grabbed = true;
								grabbed = !grabbed;
								window.setMouseCursorGrabbed(grabbed);
								window.setMouseCursorVisible(!grabbed);
							}
						}
						if (event->is<sf::Event::Closed>())
						{
							bIsRunning = false;
						}
					}
				#else
					bIsRunning = false;
				#endif
				}
			}

			rhi::Command cmd = commands.Begin();

			Render(cmd);

			commands.EndnSubmit(device.gfxQueue, &swapchain);

		#if !defined(EDO_CI)
			swapchain.Present(device);
		#endif // !defined(EDO_CI)

			EDO_LOG_END_OF_FRAME()
		}

		device.WaitIdle();
	}
}

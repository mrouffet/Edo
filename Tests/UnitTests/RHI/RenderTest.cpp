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
						if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_UP && e.key.key == SDLK_ESCAPE))
						{
							bIsRunning = false;
						}
					}
				#elif EDO_RHI_UT_GLFW
					glfwPollEvents();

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
				#elif EDO_RHI_UT_SFML
					while (const std::optional event = window.pollEvent())
					{
						if (event->is<sf::Event::Closed>() || sf::Keyboard::isKeyReleased(sf::Keyboard::Key::Escape))
						{
							bIsRunning = false;
						}
					}
				#else
					bIsRunning = false;
				#endif
				}
			}

			Render(cmdLists[frameIndex]);

		#if !defined(EDO_CI)
			swapchain.Present(device);
		#endif // !defined(EDO_CI)

			frameIndex = (frameIndex + 1) % bufferingCount;
		}

		device.WaitIdle();
	}
}

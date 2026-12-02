// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#define EDO_RHI_UT_TEST_ID 0

#include "RendererTest.hpp"

namespace edo::UT::RHI
{
	TEST(EDO_RHI_TS_NAME, InitAPI)
	{
		rhi::APIOptions options{};

#if defined(EDO_CI)
		options.bForceOffScreenRenderingOnly = true;
#endif // defined(EDO_CI)

		rhi::Initialize(options);
	}

	TEST(EDO_RHI_TS_NAME, InitWindow)
	{
#if !defined(EDO_CI)

		const char* windowName = "Edo_RHI_Window_" EDO_RHI_GFX_WIN_NAME_STR;

#if EDO_RHI_UT_SDL3

		bool bInit = SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
		EDO_ASSERT(bInit, Edo.SDL3, L"SDL3 API init failed!");

		window = SDL_CreateWindow(windowName, windowSize.x, windowSize.y, 0);
		SDL_SetWindowResizable(window, true);
		SDL_SetWindowRelativeMouseMode(window, true);

		surface = new rhi::SDL3SurfaceHandle(window);

#elif EDO_RHI_UT_GLFW

		auto GLFWErrorCallback = [](int32_t error, const char* description) {
			EDO_LOG((L"GLFW Error [%1]: %2", error, description), Error, Edo.GLFW.API);
		};

		glfwSetErrorCallback(GLFWErrorCallback);
		glfwInit();

		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
		window = glfwCreateWindow(windowSize.x, windowSize.y, windowName, nullptr, nullptr);

		if (!window)
		{
			EDO_LOG(L"GLFW create window failed!", Error, Edo.GLFW);
			return;
		}
		else
		{
			EDO_LOG("GLFW create window success.", Verbose, Edo.GLFW, window);
		}

		glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

		surface = new rhi::GLFWSurfaceHandle(window);

#elif EDO_RHI_UT_SFML

		window = sf::Window(sf::VideoMode({ windowSize.x, windowSize.y }), windowName);
		window.setMouseCursorGrabbed(true);
		window.setMouseCursorVisible(false);

		surface = new rhi::SFMLSurfaceHandle(window);

#endif

#endif // !defined(EDO_CI)
	}

	TEST(EDO_RHI_TS_NAME, CreateDevice)
	{
		device.Create(surface);
	}

	TEST(EDO_RHI_TS_NAME, CreateSwapchain)
	{
#if !defined(EDO_CI)

		rhi::SwapchainDesc scDesc{
			.bufferingCount = bufferingCount,
			.surface = *surface
		};

		swapchain.Create(device, scDesc);

#if EDO_RHI_UT_SDL3
		
		// Resize handled by pollevent.

#elif EDO_RHI_UT_GLFW
		auto GLFWResizeCallback = [](GLFWwindow* _window, int _width, int _height) {
			(void)_window;

			device.WaitIdle();
			swapchain.Resize(static_cast<uint32_t>(_width), static_cast<uint32_t>(_height));
		};

		glfwSetWindowSizeCallback(window, GLFWResizeCallback);
#elif EDO_RHI_UT_SFML

		// Resize handled by pollevent.
#endif

#endif // !defined(EDO_CI)
	}

	TEST(EDO_RHI_TS_NAME, CreateCommandLists)
	{
		commands.Create(device, bufferingCount);
	}
}

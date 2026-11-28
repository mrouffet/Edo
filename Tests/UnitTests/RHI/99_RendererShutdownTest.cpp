// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#define EDO_RHI_UT_TEST_ID 99

#include "RendererTest.hpp"

namespace edo::UT::RHI
{
	TEST(EDO_RHI_TS_NAME, DestroyCommandLists)
	{
		for (auto& cmd : cmdLists)
		{
			device.DestroyCommandList(cmd);
		}
	}

	TEST(EDO_RHI_TS_NAME, DestroySwapchain)
	{
#if !defined(EDO_CI)

		swapchain.Destroy(device);

#endif // !defined(EDO_CI)
	}

	TEST(EDO_RHI_TS_NAME, DestroyDevice)
	{
		device.Destroy();
	}

	TEST(EDO_RHI_TS_NAME, ShutdownWindow)
	{
#if !defined(EDO_CI)

#if EDO_RHI_UT_SDL3

		if (surface)
			delete surface;

		SDL_DestroyWindow(window);
		window = nullptr;

		SDL_Quit();

#elif EDO_RHI_UT_GLFW

		glfwSetWindowShouldClose(window, true);

		if (surface)
			delete surface;

		glfwDestroyWindow(window);
		EDO_LOG(L"Destroy Window success", Verbose, GLFW, window);
		window = nullptr;

		glfwTerminate();

#elif EDO_RHI_UT_SFML

		window.close();

		if (surface)
			delete surface;

		window.~Window();

#endif

#endif // !defined(EDO_CI)
	}

	TEST(EDO_RHI_TS_NAME, ShutdownAPI)
	{
		rhi::Shutdown();
	}
}

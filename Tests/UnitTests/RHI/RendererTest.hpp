// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#pragma once

#ifndef EDO_RHI_RENDERER_TEST_GUARD
#define EDO_RHI_RENDERER_TEST_GUARD

#include "CommonTest.hpp"

namespace edo::UT::RHI
{
	constexpr Vec2ui windowSize = { 1200, 900 };

	/// Fixed update time (ms)
	constexpr float fixedTime = 1.0f / 60.0f;

	/// Maximum test time (ms) before timeout
	constexpr float maxTestTime = 1000.0f;

	constexpr uint32_t bufferingCount = 3u;
	inline uint32_t frameIndex = 0u;

#if EDO_RHI_UT_SDL3
	inline SDL_Window* window = nullptr;
#elif EDO_RHI_UT_GLFW
	inline GLFWwindow* window = nullptr;
#elif EDO_RHI_UT_SFML
	inline sf::Window window;
#endif

	inline rhi::ISurfaceHandle* surface = nullptr;

	inline rhi::Device device;

	inline rhi::Swapchain swapchain;

	inline std::array<rhi::CommandList, bufferingCount> cmdLists;
}

#define EDO_RHI_UT_TS_CONCAT_I(_id, _gfx, _win) t##_id##_##_gfx##_##_win
#define EDO_RHI_UT_TS_CONCAT(_id, _gfx, _win) EDO_RHI_UT_TS_CONCAT_I(_id, _gfx, _win)
#define EDO_RHI_TS_NAME EDO_RHI_UT_TS_CONCAT(EDO_RHI_UT_TEST_ID, EDO_RHI_UT_GFX_NAME, EDO_RHI_UT_WINDOW_NAME)

#endif // EDO_RHI_RENDERER_TEST_GUARD

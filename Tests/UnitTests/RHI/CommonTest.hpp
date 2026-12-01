// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#pragma once

#ifndef EDO_RHI_COMMON_TEST_GUARD
#define EDO_RHI_COMMON_TEST_GUARD

#include <gtest/gtest.h>

#include <edo_debug.hpp>
#include <edo_maths.hpp>
using namespace edo;


/**
* Select Graphics API based on CMake Target
*/
#if EDO_RHI_UT_DX12
	#define EDO_RHI_DX12 1
	#define EDO_RHI_UT_GFX_NAME DX12
#elif EDO_RHI_UT_VK
	#define EDO_RHI_VK 1
	#define EDO_RHI_UT_GFX_NAME VK
#elif EDO_RHI_UT_GL
	#define EDO_RHI_GL 1
	#define EDO_RHI_UT_GFX_NAME GL
#elif EDO_RHI_UT_CPU
	#define EDO_RHI_CPU 1
	#define EDO_RHI_UT_GFX_NAME CPU
#else
	#define EDO_RHI_UT_GFX_NAME NONEG
#endif


/**
* Select Window API based on CMake Target
*/
#if EDO_RHI_UT_SDL3
	#define EDO_RHI_SDL3 1
	#define EDO_RHI_UT_WINDOW_NAME SDL3
#elif EDO_RHI_UT_GLFW
	#define EDO_RHI_GLFW 1
	#define EDO_RHI_UT_WINDOW_NAME GLFW
#elif EDO_RHI_UT_SFML
	#define EDO_RHI_SFML 1
	#define EDO_RHI_UT_WINDOW_NAME SFML
#else
	#define EDO_RHI_UT_WINDOW_NAME NONEW
#endif

#include <edo_rhi.hpp>

#endif // EDO_RHI_COMMON_TEST_GUARD

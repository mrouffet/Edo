// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#pragma once

#ifndef EDO_THREAD_COMMON_TEST_GUARD
#define EDO_THREAD_COMMON_TEST_GUARD

#include <array>
#include <chrono>
using namespace std::literals;

#include <gtest/gtest.h>

#include <edo_thread.hpp>
using namespace edo::thread;

namespace edo::UT::Thread
{
	inline std::chrono::milliseconds RandSleepTime(uint8_t _thNum)
	{
		static std::atomic<uint32_t> count;

		const uint32_t time = ++count % (_thNum + 1);

		return std::chrono::milliseconds{ time };
	}

	inline void RandSleep(uint8_t _thNum)
	{
		std::this_thread::sleep_for(RandSleepTime(_thNum));
	}
}

#endif // EDO_THREAD_COMMON_TEST_GUARD

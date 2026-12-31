// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#include "CommonTests.hpp"

#define TEST_ENABLED 1

namespace edo::UT::Thread
{
#if TEST_ENABLED
	TEST(ThreadSPMCTests, RingBuffer)
	{
		constexpr uint8_t threadNum = 2u;

		RingBufferSPMC<uint32_t> fifo;

		auto Consume = [&fifo](std::stop_token _st) {
			uint64_t cache = 0u;

			while (!_st.stop_requested())
			{
				uint32_t i = uint32_t(-1);

				if (fifo.TryPop(i, cache) == PopResult::Success)
				{
					RandSleep(threadNum);
				}
				else
				{
					std::this_thread::yield();
				}
			}
		};

		std::array<std::jthread, threadNum> workers{ std::jthread(Consume), std::jthread(Consume) };

		for (int i = 0; i < 500; ++i)
		{
			fifo.Push(i);
		}

		fifo.WaitEmpty(threadNum);

		for (int i = 500; i < 1000; ++i)
		{
			fifo.Push(i);
		}

		workers[0].request_stop();
		workers[1].request_stop();

		if (workers[0].joinable())
			workers[0].join();
		if (workers[1].joinable())
			workers[1].join();

		fifo.Reset();
	}


	TEST(ThreadSPMCTests, ThreadPool)
	{
		constexpr uint8_t threadNum = 4u;

		{
			ThreadPoolSPMC pool(threadNum);

			std::this_thread::sleep_for(30ms);

			pool.Join();

			pool.Push([]() { RandSleep(threadNum); });

			pool.Join();

			pool.Push([]() { RandSleep(threadNum); });

			std::this_thread::sleep_for(30ms);

			pool.Join();

			for (int i = 0; i < 500; ++i)
			{
				pool.Push([]() { RandSleep(threadNum); });
			}

			pool.Join();

			for (int i = 0; i < 500; ++i)
			{
				pool.Push([]() { RandSleep(threadNum); });
			}
		}
	}
#endif
}

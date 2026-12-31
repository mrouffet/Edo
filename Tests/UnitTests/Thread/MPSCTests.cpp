// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#include "CommonTests.hpp"

#define TEST_ENABLED 1

namespace edo::UT::Thread
{
#if TEST_ENABLED
	TEST(ThreadMPSCTests, RingBuffer)
	{
		constexpr uint8_t threadNum = 2u;

		RingBufferMPSC<uint32_t> fifo;

		auto Produce = [&fifo]() {
			for (uint32_t i = 0; i < 500; ++i)
			{
				if (fifo.TryPush(i))
				{
					RandSleep(threadNum);
				}
				else
				{
					std::this_thread::yield();
				}
			}
		};

		auto Consume = [&fifo](std::stop_token _st) {
			uint64_t cache = 0u;

			while (!_st.stop_requested())
			{
				uint32_t i = uint32_t(-1);

				if (fifo.TryPop(i, cache) == PopResult::Success)
				{
					RandSleep(1u);
				}
				else
				{
					std::this_thread::yield();
				}
			}
		};

		std::array<std::jthread, threadNum> workers{ std::jthread(Produce), std::jthread(Consume) };

		Produce();

		fifo.WaitEmpty();

		if (workers[0].joinable())
		{
			workers[0].join();
		}
		if (workers[1].joinable())
		{
			workers[1].request_stop();
			workers[1].join();
		}

		fifo.Reset();
	}


	TEST(ThreadMPSCTests, ThreadPool)
	{
		constexpr uint8_t threadNum = 4u;

		{
			ThreadPoolMPSC pool;

			auto Produce = [&pool]() {
				for (uint32_t i = 0; i < 100; ++i)
				{
					pool.Push([]() { RandSleep(threadNum); });
				}
			};


			std::this_thread::sleep_for(30ms);

			pool.Join();

			std::array<std::jthread, threadNum - 1> workers{ std::jthread(Produce), std::jthread(Produce), std::jthread(Produce) };

			Produce();

			if (workers[0].joinable())
			{
				workers[0].join();
			}
			if (workers[1].joinable())
			{
				workers[1].join();
			}
			if (workers[2].joinable())
			{
				workers[2].join();
			}

			pool.Join();

			Produce();
		}
	}
#endif
}

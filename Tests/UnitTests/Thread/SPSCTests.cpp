// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#include "CommonTests.hpp"

#define TEST_ENABLED 1

namespace edo::UT::Thread
{
#if TEST_ENABLED
	TEST(ThreadSPSCTests, RingBuffer)
	{
		RingBufferSPSC<uint32_t> fifo;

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

		std::jthread worker = std::jthread(Consume);

		for (int i = 0; i < 500; ++i)
		{
			fifo.Push(i);
		}

		fifo.WaitEmpty();

		for (int i = 500; i < 1000; ++i)
		{
			fifo.Push(i);
		}

		worker.request_stop();

		if (worker.joinable())
			worker.join();

		fifo.Reset();
	}


	TEST(ThreadSPSCTests, ThreadPool)
	{
		{
			ThreadPoolSPSC pool;

			std::this_thread::sleep_for(30ms);

			pool.Join();

			pool.Push([]() { RandSleep(1u); });

			pool.Join();

			pool.Push([]() { RandSleep(1u); });

			std::this_thread::sleep_for(30ms);

			pool.Join();

			for (int i = 0; i < 500; ++i)
			{
				pool.Push([]() { RandSleep(1u); });
			}

			pool.Join();

			for (int i = 0; i < 500; ++i)
			{
				pool.Push([]() { RandSleep(1u); });
			}
		}
	}
#endif
}

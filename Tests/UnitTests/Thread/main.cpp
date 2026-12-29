// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#include <array>
#include <chrono>
using namespace std::literals;

#define EDO_DEBUG_IMPLEMENTATION
#include <edo_debug.hpp>

#define EDO_THREAD_IMPLEMENTATION
#include <edo_thread.hpp>
using namespace edo::thread;

int main()
{
	edo::Debug::InitDefaultLogger();

	if(false)
	{
		static RingBufferSPSC<uint32_t> fifo;

		auto Consume = [](std::stop_token _st) {
			uint64_t cache = 0u;

			while (!_st.stop_requested())
			{
				uint32_t i = uint32_t(-1);

				if (fifo.TryPop(i, cache) == PopResult::ValidObj)
				{
					EDO_LOG(i);
				}
				else
				{
					std::this_thread::yield();
				}
			}
		};

		std::jthread worker = std::jthread(Consume);

		for (int i = 0; i < 1000; ++i)
		{
			fifo.Push(i);
		}

		fifo.PWaitEmpty();

		for (int i = 1000; i < 2000; ++i)
		{
			fifo.Push(i);
		}

		worker.request_stop();

		if (worker.joinable())
			worker.join();

		fifo.PReset();
	}

	EDO_LOG("\n==========================================================================================================================================================\
		\n==========================================================================================================================================================\
		\n==========================================================================================================================================================\
		\n==========================================================================================================================================================");

	if(false)
	{
		static std::atomic<uint32_t> ci = 0;
		
		ThreadPoolSPSC pool;

		std::this_thread::sleep_for(30ms);

		pool.Join();

		pool.Push([]() { EDO_LOG(ci++) });

		pool.Join();
		
		pool.Push([]() { EDO_LOG(ci++) });
		
		std::this_thread::sleep_for(30ms);

		pool.Join();

		for (int i = 0; i < 1000; ++i)
		{
			pool.Push([]() { EDO_LOG(ci++) });
		}
		
		pool.Join();
		
		for (int i = 0; i < 1000; ++i)
		{
			pool.Push([]() { EDO_LOG(ci++) });
		}
	}

	EDO_LOG("\n==========================================================================================================================================================\
		\n==========================================================================================================================================================\
		\n==========================================================================================================================================================\
		\n==========================================================================================================================================================");

	if (true)
	{
		static RingBufferSPMC<uint32_t> fifo;

		auto Consume = [](std::stop_token _st) {
			uint64_t cache = 0u;

			while (!_st.stop_requested())
			{
				uint32_t i = uint32_t(-1);

				if (fifo.TryPop(i, cache) == PopResult::ValidObj)
				{
					EDO_LOG(i);
				}
				else
				{
					std::this_thread::yield();
				}
			}
			};

		std::array<std::jthread, 2> workers { std::jthread(Consume), std::jthread(Consume) };

		for (int i = 0; i < 1000; ++i)
		{
			fifo.Push(i);
		}

		fifo.PWaitEmpty(uint8_t(workers.size()));

		for (int i = 1000; i < 2000; ++i)
		{
			fifo.Push(i);
		}

		workers[0].request_stop();
		workers[1].request_stop();

		if (workers[0].joinable())
			workers[0].join();
		if (workers[1].joinable())
			workers[1].join();

		fifo.PReset();
	}

	EDO_LOG("\n==========================================================================================================================================================\
		\n==========================================================================================================================================================\
		\n==========================================================================================================================================================\
		\n==========================================================================================================================================================");

	if (true)
	{
		static std::atomic<uint32_t> ci = 0;

		ThreadPoolSPMC pool(4u);

		std::this_thread::sleep_for(30ms);

		pool.Join();

		pool.Push([]() { EDO_LOG(ci++) });

		pool.Join();

		pool.Push([]() { EDO_LOG(ci++) });

		std::this_thread::sleep_for(30ms);

		pool.Join();

		for (int i = 0; i < 1000; ++i)
		{
			pool.Push([]() { EDO_LOG(ci++) });
		}

		pool.Join();

		for (int i = 0; i < 1000; ++i)
		{
			pool.Push([]() { EDO_LOG(ci++) });
		}
	}

	return 0;
}

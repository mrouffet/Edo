// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#define EDO_DEBUG_IMPLEMENTATION
#include <edo_debug.hpp>

#define EDO_THEAD_IMPLEMENTATION
#include <edo_thread.hpp>
using namespace edo::thread;

int main()
{
	edo::Debug::InitDefaultLogger();

	if(false)
	{
		static RingBufferSPSC<uint32_t> fifo;
		static std::atomic<bool> bPushCompleted = false;

		auto Consume = []() {
			while (true)
			{
				uint32_t i = uint32_t(-1);
				bool bPopped = fifo.TryPop(i);

				if (bPopped)
				{
					std::cout << i << std::endl;
				}
				else if (bPushCompleted)
				{
					return;
				}
			}
		};

		std::thread worker = std::thread(Consume);

		for (int i = 0; i < 10000; ++i)
		{
			fifo.Push(i);
		}

		bPushCompleted = true;
		if (worker.joinable())
			worker.join();
	}

	if(true)
	{
		static std::atomic<uint32_t> ci = 0;
		
		ThreadPoolSPSC pool;

		for (int i = 0; i < 1000; ++i)
		{
			pool.Push([]() { std::cout << ci++ << std::endl; });
		}
	}

	return 0;
}

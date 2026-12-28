// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#define EDO_DEBUG_IMPLEMENTATION
#include <edo_debug.hpp>

#define EDO_THEAD_IMPLEMENTATION
#include <edo_thread.hpp>
using namespace edo::thread;

int main()
{
	edo::Debug::InitDefaultLogger();

	if(true)
	{
		static RingBufferSPSC<uint32_t> fifo;

		auto Consume = [](std::stop_token _st) {
			uint64_t cache = intl::InvalidUI64;

			while (true)
			{
				uint32_t i = uint32_t(-1);

				fifo.Pop(i, _st, cache);

				if (_st.stop_requested())
					return;

				EDO_LOG(i);
			}
		};

		std::jthread worker = std::jthread(Consume);

		for (int i = 0; i < 1000; ++i)
		{
			fifo.Push(i);
		}

		fifo.PWaitEmpty();
		fifo.PReset();

		for (int i = 1000; i < 2000; ++i)
		{
			fifo.Push(i);
		}

		fifo.PReset();

		worker.request_stop();

		if (worker.joinable())
			worker.join();
	}

	EDO_LOG("\n==========================================================================================================================================================\
		\n==========================================================================================================================================================\
		\n==========================================================================================================================================================\
		\n==========================================================================================================================================================");

	if(true)
	{
		static std::atomic<uint32_t> ci = 0;
		
		ThreadPoolSPSC pool;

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

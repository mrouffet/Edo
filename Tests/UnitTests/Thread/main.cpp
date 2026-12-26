// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.

#define EDO_DEBUG_IMPLEMENTATION
#include <edo_debug.hpp>

#define EDO_THEAD_IMPLEMENTATION
#include <edo_thread.hpp>
using namespace edo::thread;

RingBufferSPSC<uint32_t> fifo;
std::atomic<bool> bPushCompleted = false;

void Consume()
{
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
}

int main()
{
	std::thread worker = std::thread(Consume);

	for (int i = 0; i < 10000; ++i)
	{
		fifo.Push(i);
	}

	bPushCompleted = true;
	if(worker.joinable())
		worker.join();

	return 0;
}

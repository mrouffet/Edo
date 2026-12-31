// Copyright (c) 2026 Maxime "mrouffet" ROUFFET. All Rights Reserved.
// Source: https://github.com/mrouffet/Edo/blob/main/Include/SingleHeaders/edo_thread.hpp
// v0.0.1

/**
* Single-header file design:
* Self contained header & source implementation.
*
* Include this file in any .h/.hpp/.cpp you want to use.
* Define implementation in _exactly one_ C or C++ file using:
*
* #define EDO_THREAD_IMPLEMENTATION
* #include <edo_thread.hpp>
*/

#pragma once

#ifndef EDO_SH_THREAD_GUARD
#define EDO_SH_THREAD_GUARD

#include <cstdint>

#include <new>
#include <utility>
#include <optional>
#include <vector>

#include <thread>
#include <atomic>

// Edo Debug Module
#if __has_include(<edo_debug.hpp>)
	#include <edo_debug.hpp>
#else
	#if !defined(NDEBUG) || defined(_DEBUG)
		/// Edo Debug preprocessor.
		#define EDO_CONFIG_DEBUG 1
	#else
		#define EDO_CONFIG_DEBUG 0
	#endif

	#define EDO_LOG(...) {}
	#define EDO_WARN(...) {}
	#define EDO_ERROR(...) {}
	#define EDO_ASSERT(...) {}
	#define EDO_THROW(...) {}
#endif

#if _MSC_VER
#pragma warning( push )
#pragma warning( disable : 4324 ) // alignas padding
#endif // _MSC_VER

namespace edo::thread
{
// ##############################################################
// #						JOB									#
// ##############################################################

	using Job = void(*)();

	enum class PopResult : int32_t
	{
		/**
		* Popped a "Timeout object" from the ring buffer to due to Producer requesting Consumer-thread to stop any pending wait.
		* Worker should be stopped.
		*/
		Timeout = -1,

		/// Pop could not retreive a valid object but worker should keep going
		Failure = 0,

		/// Popped a valid object to be processed
		Success = 1,
	};


// ##############################################################
// #				Single-Producer:Single-Consumer				#
// ##############################################################

// ##################################
// #			RingBuffer			#
// ##################################

	/**
	* Single-Producer:Single-Consumer RingBuffer class
	* Source: 
	*	Single Producer Single Consumer Lock-free FIFO From the Ground Up - Charles Frasch - CppCon 2023
	*	https://youtu.be/K3P_Lmq6pw0
	*/
	template<typename T>
	class RingBufferSPSC
	{
		std::optional<T>* mObjects = nullptr;

		alignas(std::hardware_destructive_interference_size) std::atomic<uint64_t> mPushCursor = 0u;
		alignas(std::hardware_destructive_interference_size) std::atomic<uint64_t> mPopCursor = 0u;

		static_assert(std::atomic<uint64_t>::is_always_lock_free);

		/// Exclusive to producer-thread
		alignas(std::hardware_destructive_interference_size) uint64_t mCachedPopIndex = 0u;

#if EDO_CONFIG_DEBUG
		const std::thread::id mProducerID;
#endif

	public:
		const uint64_t capacity = 0u;

		RingBufferSPSC(uint64_t _capacity = 32u);
		~RingBufferSPSC();


		/**
		* Producer-only: Waits until ring is empty.
		*/
		void PWaitEmpty();

		/**
		* Producer-only: Reset the ring and destroy leftovers.
		* Consumer-thread must be stopped entirely.
		*/
		void PReset();


//{ Produce

	private:
		void PushImpl(std::optional<T>&& _opt);
		bool TryPushImpl(std::optional<T>&& _opt);

	public:
		/**
		* Emplace an object into the ring buffer
		* Causes producer thread to wait if the ring is full.
		*/
		template <typename... Args>
		void Emplace(Args&&... _args) { PushImpl(std::optional<T>(std::in_place, std::forward<Args>(_args)...)); }

		/**
		* Try Emplace an object into the ring buffer
		* returns `false` if the ring is full.
		*/
		template <typename... Args>
		bool TryEmplace(Args&&... _args) { return TryPushImpl(std::optional<T>(std::in_place, std::forward<Args>(_args)...)); }


		/// Push an object into the ring.
		void Push(T&& _obj) { PushImpl(std::optional<T>(std::move(_obj))); }
		void Push(const T& _obj) { PushImpl(std::optional<T>(_obj)); }

		/// Try Push an object into the ring.
		bool TryPush(T&& _obj) { return TryPushImpl(std::optional<T>(std::move(_obj))); }
		bool TryPush(const T& _obj) { return TryPushImpl(std::optional<T>(_obj)); }

//}


//{ Consume

		/**
		* Pop an object from the ring.
		* Causes Consumer-thread to wait if ring is empty.
		*/
		PopResult Pop(T& _obj, uint64_t& _cachedPushIndex);
		PopResult Pop(T& _obj) { uint64_t emptyCache = 0u; return Pop(_obj, emptyCache); }

		/**
		* Try Pop an object from the ring instantly.
		*/
		PopResult TryPop(T& _obj, uint64_t& _cachedPushIndex);
		PopResult TryPop(T& _obj) { uint64_t emptyCache = 0u; return TryPop(_obj, emptyCache); }

//}
	};


// ##################################
// #			ThreadPool			#
// ##################################

	/**
	* Single-Producer:Single-Consumer Thread pool class
	*/
	class ThreadPoolSPSC
	{
		std::thread mWorker;

		RingBufferSPSC<Job> mJobs;

		void StartWorker();

		void WorkerUpdate();

	public:
		ThreadPoolSPSC(uint64_t _ringSize = 64u);
		~ThreadPoolSPSC();

		void Push(Job _job);

		void Join(bool _bRestart = true);
	};


// ##############################################################
// #				Single-Producer:Multiple-Consumer			#
// ##############################################################

// ##################################
// #			RingBuffer			#
// ##################################

	/**
	* Single-Producer:Multiple-Consumer RingBuffer class
	*/
	template<typename T>
	class RingBufferSPMC
	{
		std::optional<T>* mObjects = nullptr;
		std::atomic<bool>* mSlotStates = nullptr;

		alignas(std::hardware_destructive_interference_size) std::atomic<uint64_t> mPushCursor = 0;
		alignas(std::hardware_destructive_interference_size) std::atomic<uint64_t> mPopCursor = 0;

		static_assert(std::atomic<uint64_t>::is_always_lock_free);

		/// Exclusive to producer-thread
		alignas(std::hardware_destructive_interference_size) uint64_t mCachedPopIndex = 0;

#if EDO_CONFIG_DEBUG
		const std::thread::id mProducerID;
#endif

	public:
		const uint64_t capacity = 0;

		RingBufferSPMC(uint64_t _capacity = 32u);
		~RingBufferSPMC();


		/**
		* Producer-only: Waits until ring is empty.
		*/
		void PWaitEmpty(uint8_t _threadNum);

		/**
		* Producer-only: Reset the ring and destroy leftovers.
		* Consumer-threads must all be stopped entirely.
		*/
		void PReset();


//{ Produce

	private:
		void PushImpl(std::optional<T>&& _opt);
		bool TryPushImpl(std::optional<T>&& _opt);

	public:
		/**
		* Emplace an object into the ring buffer
		* Causes producer thread to wait if the ring is full.
		*/
		template <typename... Args>
		void Emplace(Args&&... _args) { PushImpl(std::optional<T>(std::in_place, std::forward<Args>(_args)...)); }

		/**
		* Try Emplace an object into the ring buffer
		* returns `false` if the ring is full.
		*/
		template <typename... Args>
		bool TryEmplace(Args&&... _args) { return TryPushImpl(std::optional<T>(std::in_place, std::forward<Args>(_args)...)); }


		/// Push an object into the ring.
		void Push(T&& _obj) { PushImpl(std::optional<T>(std::move(_obj))); }
		void Push(const T& _obj) { PushImpl(std::optional<T>(_obj)); }

		/// Try Push an object into the ring.
		bool TryPush(T&& _obj) { return TryPushImpl(std::optional<T>(std::move(_obj))); }
		bool TryPush(const T& _obj) { return TryPushImpl(std::optional<T>(_obj)); }

//}


//{ Consume

		/**
		* Pop an object from the ring.
		* Causes Consumer-threads to wait if ring is empty.
		*/
		PopResult Pop(T& _obj, uint64_t& _cachedPushIndex);
		PopResult Pop(T& _obj) { uint64_t emptyCache = 0u; return Pop(_obj, emptyCache); }

		/**
		* Try Pop an object from the ring instantly.
		*/
		PopResult TryPop(T& _obj, uint64_t& _cachedPushIndex);
		PopResult TryPop(T& _obj) { uint64_t emptyCache = 0u; return TryPop(_obj, emptyCache); }

//}
	};


// ##################################
// #			ThreadPool			#
// ##################################

	/**
	* Single-Producer:Multiple-Consumer Thread pool class
	*/
	class ThreadPoolSPMC
	{
		std::vector<std::thread> mWorkers;

		RingBufferSPMC<Job> mJobs;

		void StartWorkers();

		void WorkerUpdate(uint8_t _wID);

	public:
		ThreadPoolSPMC(uint8_t _threadNum, uint64_t _ringSize = 64u);
		~ThreadPoolSPMC();

		void Push(Job _job);

		void Join(bool _bRestart = true);
	};


// ##############################################################################################################################
//															IMPLEMENTATION														#
// ##############################################################################################################################

	namespace intl
	{
		inline bool IsFull(uint64_t _push, uint64_t _pop, uint64_t _capacity) noexcept
		{
			return _push - _pop >= _capacity;
		}

		inline bool IsEmpty(uint64_t _push, uint64_t _pop) noexcept
		{
			return _push == _pop;
		}

		inline bool IsEmptyOrPopAhead(uint64_t _push, uint64_t _pop) noexcept
		{
			constexpr uint64_t halfRange = uint64_t{ 1 } << 63;

			const uint64_t count = _push - _pop;
			return count == 0 || count >= halfRange;
		}
	}


// ##############################################################
// #				Single-Producer:Single-Consumer				#
// ##############################################################

// ##################################
// #			RingBuffer			#
// ##################################

	template <typename T>
	RingBufferSPSC<T>::RingBufferSPSC(uint64_t _capacity) :
#if EDO_CONFIG_DEBUG
		mProducerID{ std::this_thread::get_id() },
#endif
		capacity{ _capacity }
	{
		EDO_ASSERT(capacity != 0, Edo.Thread.SPSC, L"Capacity must be greater than 0!");

		mObjects = new std::optional<T>[capacity]();
	}

	template <typename T>
	RingBufferSPSC<T>::~RingBufferSPSC()
	{
		PReset();

		delete[] mObjects;
	}


	template <typename T>
	void RingBufferSPSC<T>::PWaitEmpty()
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPSC, L"PWaitEmpty() must be called from the Producer thread!");

		PushImpl(std::optional<T>());

		const uint64_t pushIndex = mPushCursor.load(std::memory_order_relaxed);
		uint64_t popIndex = mPopCursor.load(std::memory_order_acquire);

		while (!intl::IsEmpty(pushIndex, popIndex))
		{
			mPopCursor.wait(popIndex, std::memory_order_acquire);
			popIndex = mPopCursor.load(std::memory_order_acquire);
		}
	}

	template <typename T>
	void RingBufferSPSC<T>::PReset()
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPSC, L"PReset() must be called from the Producer thread!");

		const uint64_t pushIndex = mPushCursor.exchange(0u, std::memory_order_acquire);
		const uint64_t popIndex = mPopCursor.exchange(0u, std::memory_order_acquire);
		mCachedPopIndex = 0u;

		// Destroy leftovers
		const uint64_t count = pushIndex - popIndex;
		for (uint64_t i = 0; i < count; ++i)
		{
			const uint64_t index = (popIndex + i) % capacity;

			if (mObjects[index].has_value())
			{
				mObjects[index].reset();
			}
		}
	}



//{ Produce

	template <typename T>
	void RingBufferSPSC<T>::PushImpl(std::optional<T>&& _opt)
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPSC, L"Emplace()/Push() must be called from the Producer thread!");

		const uint64_t pushIndex = mPushCursor.load(std::memory_order_relaxed);

		if (intl::IsFull(pushIndex, mCachedPopIndex, capacity))
		{
			mCachedPopIndex = mPopCursor.load(std::memory_order_acquire);

			while (intl::IsFull(pushIndex, mCachedPopIndex, capacity))
			{
				mPopCursor.wait(mCachedPopIndex, std::memory_order_acquire);
				mCachedPopIndex = mPopCursor.load(std::memory_order_acquire);
			}
		}

		const uint64_t index = pushIndex % capacity;
		mObjects[index] = std::move(_opt);

		mPushCursor.store(pushIndex + 1, std::memory_order_release);
		mPushCursor.notify_one();
	}

	template <typename T>
	bool RingBufferSPSC<T>::TryPushImpl(std::optional<T>&& _opt)
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPSC, L"TryEmplace()/TryPush() must be called from the Producer thread!");
		
		const uint64_t pushIndex = mPushCursor.load(std::memory_order_relaxed);

		if (intl::IsFull(pushIndex, mCachedPopIndex, capacity))
		{
			mCachedPopIndex = mPopCursor.load(std::memory_order_acquire);

			if (intl::IsFull(pushIndex, mCachedPopIndex, capacity))
			{
				return false;
			}
		}

		const uint64_t index = pushIndex % capacity;
		mObjects[index] = std::move(_opt);

		mPushCursor.store(pushIndex + 1, std::memory_order_release);
		mPushCursor.notify_one();

		return true;
	}

//}


//{ Consume

	template <typename T>
	PopResult RingBufferSPSC<T>::Pop(T& _obj, uint64_t& _cachedPushIndex)
	{
		const uint64_t popIndex = mPopCursor.load(std::memory_order_relaxed);

		if (_cachedPushIndex == 0u || intl::IsEmptyOrPopAhead(_cachedPushIndex, popIndex))
		{
			_cachedPushIndex = mPushCursor.load(std::memory_order_acquire);

			while (intl::IsEmpty(_cachedPushIndex, popIndex))
			{
				mPushCursor.wait(_cachedPushIndex, std::memory_order_acquire);
				_cachedPushIndex = mPushCursor.load(std::memory_order_acquire);
			}
		}

		const uint64_t index = popIndex % capacity;

		if (!mObjects[index].has_value())
		{
			// Consumer-thread timeout/requested to stop.

			// Avance cursor to skip null slot.
			mPopCursor.store(popIndex + 1, std::memory_order_release);
			mPopCursor.notify_one();

			_cachedPushIndex = 0u;

			return PopResult::Timeout;
		}

		_obj = std::move(mObjects[index]).value();
		mObjects[index].reset();

		mPopCursor.store(popIndex + 1, std::memory_order_release);
		mPopCursor.notify_one();

		return PopResult::Success;
	}

	template <typename T>
	PopResult RingBufferSPSC<T>::TryPop(T& _obj, uint64_t& _cachedPushIndex)
	{
		const uint64_t popIndex = mPopCursor.load(std::memory_order_relaxed);

		if (_cachedPushIndex == 0u || intl::IsEmptyOrPopAhead(_cachedPushIndex, popIndex))
		{
			_cachedPushIndex = mPushCursor.load(std::memory_order_acquire);

			if (intl::IsEmpty(_cachedPushIndex, popIndex))
			{
				return PopResult::Failure;
			}
		}

		const uint64_t index = popIndex % capacity;

		if (!mObjects[index].has_value())
		{
			// Consumer-thread timeout/requested to stop.

			// Avance cursor to skip null slot.
			mPopCursor.store(popIndex + 1, std::memory_order_release);
			mPopCursor.notify_one();

			_cachedPushIndex = 0u;

			return PopResult::Timeout;
		}

		_obj = std::move(mObjects[index]).value();
		mObjects[index].reset();

		mPopCursor.store(popIndex + 1, std::memory_order_release);
		mPopCursor.notify_one();

		return PopResult::Success;
	}

//}


#ifdef EDO_THREAD_IMPLEMENTATION

// ##################################
// #			ThreadPool			#
// ##################################

	ThreadPoolSPSC::ThreadPoolSPSC(uint64_t _ringSize) :
		mJobs{ _ringSize }
	{
		StartWorker();
	}

	ThreadPoolSPSC::~ThreadPoolSPSC()
	{
		Join(false);
	}


	void ThreadPoolSPSC::Push(Job _job)
	{
		EDO_ASSERT(_job, Edo.Thread.SPSC, L"Can't add Nullptr job to the queue!");

		mJobs.Push(_job);
	}


	void ThreadPoolSPSC::Join(bool _bRestart)
	{
		if (mWorker.joinable())
		{
			mJobs.PWaitEmpty();

			if (mWorker.joinable())
				mWorker.join();
		}

		if (_bRestart)
		{
			StartWorker();
		}
	}


	void ThreadPoolSPSC::StartWorker()
	{
		EDO_ASSERT(!mWorker.joinable(), Edo.Thread.SPSC, L"Worker must not already be started!");

		mWorker = std::thread(&ThreadPoolSPSC::WorkerUpdate, this);
	}

	void ThreadPoolSPSC::WorkerUpdate()
	{
		Job job = nullptr;

		/// Exclusive to consumer-thread
		alignas(std::hardware_destructive_interference_size) uint64_t cachedPushIndex = 0u;

		PopResult result = PopResult::Success;

		while(result != PopResult::Timeout)
		{
			result = mJobs.Pop(job, cachedPushIndex);

			if (result == PopResult::Success)
			{
				job();
			}
		}
	}

#endif // EDO_THREAD_IMPLEMENTATION


// ##############################################################
// #				Single-Producer:Multiple-Consumer			#
// ##############################################################

// ##################################
// #			RingBuffer			#
// ##################################

	template <typename T>
	RingBufferSPMC<T>::RingBufferSPMC(uint64_t _capacity) :
#if EDO_CONFIG_DEBUG
		mProducerID{ std::this_thread::get_id() },
#endif
		capacity{ _capacity }
	{
		EDO_ASSERT(capacity != 0, Edo.Thread.SPMC, L"Capacity must be greater than 0!");

		mObjects = new std::optional<T>[capacity]();

		mSlotStates = new std::atomic<bool>[capacity]();
		for (uint64_t i = 0; i < capacity; ++i)
		{
			mSlotStates[i] = false;
		}
	}

	template <typename T>
	RingBufferSPMC<T>::~RingBufferSPMC()
	{
		PReset();

		delete[] mSlotStates;
		delete[] mObjects;
	}


	template <typename T>
	void RingBufferSPMC<T>::PWaitEmpty(uint8_t _threadNum)
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPSC, L"PWaitEmpty() must be called from the Producer thread!");

		for (uint8_t i = 0; i < _threadNum; ++i)
		{
			PushImpl(std::optional<T>());
		}

		const uint64_t pushIndex = mPushCursor.load(std::memory_order_relaxed);
		uint64_t popIndex = mPopCursor.load(std::memory_order_acquire);

		while (!intl::IsEmpty(pushIndex, popIndex))
		{
			mPopCursor.wait(popIndex, std::memory_order_acquire);
			popIndex = mPopCursor.load(std::memory_order_acquire);
		}
	}

	template <typename T>
	void RingBufferSPMC<T>::PReset()
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPMC, L"PReset() must be called from the Producer thread!");

		const uint64_t pushIndex = mPushCursor.exchange(0u, std::memory_order_acquire);
		const uint64_t popIndex = mPopCursor.exchange(0u, std::memory_order_acquire);
		mCachedPopIndex = 0u;

		// Destroy leftovers
		const uint64_t count = pushIndex - popIndex;
		for (uint64_t i = 0; i < count; ++i)
		{
			const uint64_t index = (popIndex + i) % capacity;

			if (mObjects[index].has_value())
			{
				mObjects[index].reset();
			}

			mSlotStates[index].store(false, std::memory_order_release);
		}
	}


//{ Produce

	template <typename T>
	void RingBufferSPMC<T>::PushImpl(std::optional<T>&& _opt)
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPMC, L"Emplace()/Push() must be called from the Producer thread!");

		const uint64_t pushIndex = mPushCursor.load(std::memory_order_relaxed);

		if (intl::IsFull(pushIndex, mCachedPopIndex, capacity))
		{
			mCachedPopIndex = mPopCursor.load(std::memory_order_acquire);

			while (intl::IsFull(pushIndex, mCachedPopIndex, capacity))
			{
				mPopCursor.wait(mCachedPopIndex, std::memory_order_acquire);
				mCachedPopIndex = mPopCursor.load(std::memory_order_acquire);
			}
		}

		const uint64_t index = pushIndex % capacity;

		// Try reserve the slot if previously empty
		while (mSlotStates[index].exchange(true) != false)
		{
			mSlotStates[index].wait(true, std::memory_order_acquire);
		}

		mObjects[index] = std::move(_opt);

		mPushCursor.store(pushIndex + 1, std::memory_order_release);
		mPushCursor.notify_one();
	}

	template <typename T>
	bool RingBufferSPMC<T>::TryPushImpl(std::optional<T>&& _opt)
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPMC, L"TryEmplace()/TryPush() must be called from the Producer thread!");
		
		const uint64_t pushIndex = mPushCursor.load(std::memory_order_relaxed);

		if (intl::IsFull(pushIndex, mCachedPopIndex, capacity))
		{
			mCachedPopIndex = mPopCursor.load(std::memory_order_acquire);

			if (intl::IsFull(pushIndex, mCachedPopIndex, capacity))
			{
				return false;
			}
		}

		const uint64_t index = pushIndex % capacity;

		// Try reserve the slot if previously empty
		if (mSlotStates[index].exchange(true) != false)
		{
			return false;
		}

		mObjects[index] = std::move(_opt);

		mPushCursor.store(pushIndex + 1, std::memory_order_release);
		mPushCursor.notify_one();

		return true;
	}

//}


//{ Consume

	template <typename T>
	PopResult RingBufferSPMC<T>::Pop(T& _obj, uint64_t& _cachedPushIndex)
	{
		uint64_t popIndex = mPopCursor.load(std::memory_order_acquire);

		if (_cachedPushIndex == 0u || intl::IsEmptyOrPopAhead(_cachedPushIndex, popIndex))
		{
			_cachedPushIndex = mPushCursor.load(std::memory_order_acquire);
		}

		do
		{
			if (intl::IsEmptyOrPopAhead(_cachedPushIndex, popIndex))
			{
				mPushCursor.wait(_cachedPushIndex, std::memory_order_acquire);
				_cachedPushIndex = mPushCursor.load(std::memory_order_acquire);
			}
		} while (!mPopCursor.compare_exchange_weak(popIndex, popIndex + 1, std::memory_order_acq_rel, std::memory_order_acquire));

		const uint64_t index = popIndex % capacity;

		if (!mObjects[index].has_value())
		{
			// Consumer-thread timeout/requested to stop.

			mSlotStates[index].store(false, std::memory_order_release);

			mPopCursor.notify_one();
			mSlotStates[index].notify_one();

			_cachedPushIndex = 0u;

			return PopResult::Timeout;
		}

#if EDO_CONFIG_DEBUG
		// SlotState and PopCursor out-of-sync: should never happen.

		const bool bState = mSlotStates[index].load(std::memory_order_acquire);

		if (!bState)
		{
			mPopCursor.notify_one();

			return PopResult::Failure;
		}
#endif // EDO_CONFIG_DEBUG

		_obj = std::move(mObjects[index]).value();
		mObjects[index].reset();

		mSlotStates[index].store(false, std::memory_order_release);

		mPopCursor.notify_one();
		mSlotStates[index].notify_one();

		return PopResult::Success;
	}

	template <typename T>
	PopResult RingBufferSPMC<T>::TryPop(T& _obj, uint64_t& _cachedPushIndex)
	{
		uint64_t popIndex = mPopCursor.load(std::memory_order_acquire);

		if (_cachedPushIndex == 0u || intl::IsEmptyOrPopAhead(_cachedPushIndex, popIndex))
		{
			_cachedPushIndex = mPushCursor.load(std::memory_order_acquire);

			if (intl::IsEmpty(_cachedPushIndex, popIndex))
			{
				return PopResult::Failure;
			}
		}

		// Try get pop index
		if (!mPopCursor.compare_exchange_strong(popIndex, popIndex + 1, std::memory_order_acq_rel, std::memory_order_acquire))
		{
			return PopResult::Failure;
		}

		const uint64_t index = popIndex % capacity;

		if (!mObjects[index].has_value())
		{
			// Consumer-thread timeout/requested to stop.

			mSlotStates[index].store(false);

			mPopCursor.notify_one();
			mSlotStates[index].notify_one();

			_cachedPushIndex = 0u;

			return PopResult::Timeout;
		}

#if EDO_CONFIG_DEBUG
		// SlotState and PopCursor out-of-sync: should never happen.

		const bool bState = mSlotStates[index].load(std::memory_order_acquire);

		if (!bState)
		{
			mPopCursor.notify_one();

			return PopResult::Failure;
		}
#endif // EDO_CONFIG_DEBUG

		_obj = std::move(mObjects[index]).value();
		mObjects[index].reset();

		mSlotStates[index].store(false, std::memory_order_release);

		mPopCursor.notify_one();
		mSlotStates[index].notify_one();

		return PopResult::Success;
	}

//}

#ifdef EDO_THREAD_IMPLEMENTATION

// ##################################
// #			ThreadPool			#
// ##################################

	ThreadPoolSPMC::ThreadPoolSPMC(uint8_t _threadNum, uint64_t _ringSize) :
		mJobs{ _ringSize }
	{
		EDO_ASSERT(_threadNum != 0, Edo.Thread.SPMCThreadPool, L"`_threadNum` must be greater than 0");
		EDO_WARN(_threadNum > 1u, Edo.Thread.SPMCThreadPool, L"SPMC-ThreadPool with only 1 thread created: User SPSC instead!");

		mWorkers.resize(_threadNum);
		StartWorkers();
	}

	ThreadPoolSPMC::~ThreadPoolSPMC()
	{
		Join(false);
	}


	void ThreadPoolSPMC::Push(Job _job)
	{
		EDO_ASSERT(_job, Edo.Thread.SPMC, L"Can't add Nullptr job to the queue!");

		mJobs.Push(_job);
	}


	void ThreadPoolSPMC::Join(bool _bRestart)
	{
		uint8_t activeThreadNum = 0u;
		const uint8_t threadNum = uint8_t(mWorkers.size());

		for (uint8_t i = 0; i < threadNum; ++i)
		{
			if (mWorkers[i].joinable())
			{
				++activeThreadNum;
			}
		}

		EDO_WARN(activeThreadNum == threadNum, Edo.Thread.SPMC, L"Workers should be all active for proper Join()");

		if (activeThreadNum != 0u)
		{
			mJobs.PWaitEmpty(activeThreadNum);

			for (uint8_t i = 0; i < threadNum; ++i)
			{
				if (mWorkers[i].joinable())
				{
					if (mWorkers[i].joinable())
						mWorkers[i].join();
				}
			}
		}

		if (_bRestart)
		{
			StartWorkers();
		}
	}


	void ThreadPoolSPMC::StartWorkers()
	{
		for (uint8_t i = 0; i < uint8_t(mWorkers.size()); ++i)
		{
			EDO_ASSERT(!mWorkers[i].joinable(), Edo.Thread.SPSC, L"Worker must not already be started!");

			mWorkers[i] = std::thread(&ThreadPoolSPMC::WorkerUpdate, this, i);
		}
	}

	void ThreadPoolSPMC::WorkerUpdate(uint8_t _wID)
	{
		(void)_wID;

		Job job = nullptr;

		/// Exclusive to consumer-thread
		alignas(std::hardware_destructive_interference_size) uint64_t cachedPushIndex = 0u;

		PopResult result = PopResult::Success;

		while (result != PopResult::Timeout)
		{
			result = mJobs.Pop(job, cachedPushIndex);

			if (result == PopResult::Success)
			{
				job();
			}
		}
	}

#endif // EDO_THREAD_IMPLEMENTATION
}

#if _MSC_VER
#pragma warning( pop )
#endif // _MSC_VER

#endif // EDO_SH_THREAD_GUARD

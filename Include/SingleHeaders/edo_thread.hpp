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
#include <cassert>

#include <new>
#include <utility>
#include <optional>
#include <vector>

#include <thread>
#include <atomic>
#include <shared_mutex>

#if !defined(EDO_CONFIG_DEBUG)
	#if !defined(NDEBUG) || defined(_DEBUG)
		/// Edo Debug preprocessor.
		#define EDO_CONFIG_DEBUG 1
	#else
		#define EDO_CONFIG_DEBUG 0
	#endif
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
		* Waits until ring is empty.
		* Producer-only
		*/
		void WaitEmpty();

		/**
		* Reset the ring and destroy leftovers.
		* Consumer-thread must be stopped entirely.
		* Producer-only
		*/
		void Reset();


//{ Produce

	private:
		uint64_t PushImpl(std::optional<T>&& _opt);
		bool TryPushImpl(std::optional<T>&& _opt);

	public:
		/**
		* Emplace an object into the ring buffer
		* Causes producer thread to wait if the ring is full.
		*/
		template <typename... Args>
		void Emplace(Args&&... _args) { PushImpl(std::optional<T>(std::in_place, std::forward<Args>(_args)...)); }

		/**
		* Try Emplace an object into the ring buffer instantly.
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
		* Waits until ring is empty.
		* Producer-only
		*/
		void WaitEmpty(uint8_t _threadNum);

		/**
		* Reset the ring and destroy leftovers.
		* Consumer-threads must all be stopped entirely.
		* Producer-only
		*/
		void Reset();


//{ Produce

	private:
		uint64_t PushImpl(std::optional<T>&& _opt);
		bool TryPushImpl(std::optional<T>&& _opt);

	public:
		/**
		* Emplace an object into the ring buffer
		* Causes producer thread to wait if the ring is full.
		*/
		template <typename... Args>
		void Emplace(Args&&... _args) { PushImpl(std::optional<T>(std::in_place, std::forward<Args>(_args)...)); }

		/**
		* Try Emplace an object into the ring buffer instantly.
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


// ##############################################################
// #				Multiple-Producer:Single-Consumer			#
// ##############################################################

// ##################################
// #			RingBuffer			#
// ##################################

	/**
	* Multiple-Producer:Single-Consumer RingBuffer class
	*/
	template<typename T>
	class RingBufferMPSC
	{
		std::optional<T>* mObjects = nullptr;
		std::atomic<bool>* mSlotStates = nullptr;

		alignas(std::hardware_destructive_interference_size) std::atomic<uint64_t> mPushCursor = 0;
		alignas(std::hardware_destructive_interference_size) std::atomic<uint64_t> mPopCursor = 0;

		static_assert(std::atomic<uint64_t>::is_always_lock_free);

		std::shared_mutex mProducerGate;

	public:
		const uint64_t capacity = 0;

		RingBufferMPSC(uint64_t _capacity = 32u);
		~RingBufferMPSC();


		/**
		* Waits until ring is empty.
		* Lock the ring and prevent any producers to submit work
		* Producer-only
		*/
		void WaitEmpty();

		/**
		* Reset the ring and destroy leftovers.
		* Lock the ring and prevent any producers to submit work
		* Consumer-thread must be stopped entirely.
		* Producer-only
		*/
		void Reset();


//{ Produce

	private:
		uint64_t PushImpl(std::optional<T>&& _opt);
		uint64_t PushImplUnlocked(std::optional<T>&& _opt);
		bool TryPushImpl(std::optional<T>&& _opt);
		bool TryPushImplUnlocked(std::optional<T>&& _opt);

	public:
		/**
		* Emplace an object into the ring buffer
		* Causes producer thread to wait if the ring is full.
		*/
		template <typename... Args>
		void Emplace(Args&&... _args) { PushImpl(std::optional<T>(std::in_place, std::forward<Args>(_args)...)); }

		/**
		* Try Emplace an object into the ring buffer instantly.
		* returns `false` if the ring is full or if slot reservation failed (producer-race).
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
	* Multiple-Producer:Single-Consumer Thread pool class
	*/
	class ThreadPoolMPSC
	{
		std::thread mWorker;

		RingBufferMPSC<Job> mJobs;

		void StartWorker();

		void WorkerUpdate();

	public:
		ThreadPoolMPSC(uint64_t _ringSize = 64u);
		~ThreadPoolMPSC();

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
		assert(capacity != 0 && "Capacity must be greater than 0!");

		mObjects = new std::optional<T>[capacity]();
	}

	template <typename T>
	RingBufferSPSC<T>::~RingBufferSPSC()
	{
		Reset();

		delete[] mObjects;
	}


	template <typename T>
	void RingBufferSPSC<T>::WaitEmpty()
	{
		assert(std::this_thread::get_id() == mProducerID && "SPSC-WaitEmpty() must be called from the Producer thread!");

		const uint64_t pushIndex = PushImpl(std::optional<T>()) + 1;
		uint64_t popIndex = mPopCursor.load(std::memory_order_acquire);

		while (!intl::IsEmpty(pushIndex, popIndex))
		{
			mPopCursor.wait(popIndex, std::memory_order_acquire);
			popIndex = mPopCursor.load(std::memory_order_acquire);
		}
	}

	template <typename T>
	void RingBufferSPSC<T>::Reset()
	{
		assert(std::this_thread::get_id() == mProducerID && "SPSC-Reset() must be called from the Producer thread!");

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
	uint64_t RingBufferSPSC<T>::PushImpl(std::optional<T>&& _opt)
	{
		assert(std::this_thread::get_id() == mProducerID && L"SPSC-Emplace()/Push() must be called from the Producer thread!");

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

		return pushIndex;
	}

	template <typename T>
	bool RingBufferSPSC<T>::TryPushImpl(std::optional<T>&& _opt)
	{
		assert(std::this_thread::get_id() == mProducerID && L"SPSC-TryEmplace()/TryPush() must be called from the Producer thread!");
		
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
		mJobs.Push(_job);
	}


	void ThreadPoolSPSC::Join(bool _bRestart)
	{
		if (mWorker.joinable())
		{
			mJobs.WaitEmpty();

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
		assert(!mWorker.joinable() && "Worker must not already be started!");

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

			if (result == PopResult::Success && job)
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
		assert(capacity != 0 && L"Capacity must be greater than 0!");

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
		Reset();

		delete[] mSlotStates;
		delete[] mObjects;
	}


	template <typename T>
	void RingBufferSPMC<T>::WaitEmpty(uint8_t _threadNum)
	{
		assert(std::this_thread::get_id() == mProducerID && "SPMC-WaitEmpty() must be called from the Producer thread!");
		assert(_threadNum != 0 && "Invalid SPMC-WaitEmpty() on 0 threads.");

		uint64_t popIndex = mPopCursor.load(std::memory_order_acquire);
		uint64_t pushIndex = popIndex;

		for (uint8_t i = 0; i < _threadNum; ++i)
		{
			pushIndex = PushImpl(std::optional<T>()) + 1;
		}

		while (!intl::IsEmpty(pushIndex, popIndex))
		{
			mPopCursor.wait(popIndex, std::memory_order_acquire);
			popIndex = mPopCursor.load(std::memory_order_acquire);
		}
	}

	template <typename T>
	void RingBufferSPMC<T>::Reset()
	{
		assert(std::this_thread::get_id() == mProducerID && "SPMC-Reset() must be called from the Producer thread!");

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
	uint64_t RingBufferSPMC<T>::PushImpl(std::optional<T>&& _opt)
	{
		assert(std::this_thread::get_id() == mProducerID && "SPMC-Emplace()/Push() must be called from the Producer thread!");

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

		return pushIndex;
	}

	template <typename T>
	bool RingBufferSPMC<T>::TryPushImpl(std::optional<T>&& _opt)
	{
		assert(std::this_thread::get_id() == mProducerID && "SPMC-TryEmplace()/TryPush() must be called from the Producer thread!");
		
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
		const bool bState = mSlotStates[index].load(std::memory_order_acquire);
		assert(bState && "SPMC- SlotState and PopCursor out-of-sync: should never happen.");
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
		const bool bState = mSlotStates[index].load(std::memory_order_acquire);
		assert(bState && "SPMC- SlotState and PopCursor out-of-sync: should never happen.");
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
		assert(_threadNum != 0 && "Input `_threadNum` must be greater than 0");
		//EDO_WARN(_threadNum > 1u, Edo.Thread.SPMCThreadPool, L"SPMC-ThreadPool with only 1 thread created: User SPSC instead!");

		mWorkers.resize(_threadNum);
		StartWorkers();
	}

	ThreadPoolSPMC::~ThreadPoolSPMC()
	{
		Join(false);
	}


	void ThreadPoolSPMC::Push(Job _job)
	{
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

		//EDO_WARN(activeThreadNum == threadNum, Edo.Thread.SPMC, L"Workers should be all active for proper Join()");

		if (activeThreadNum != 0u)
		{
			mJobs.WaitEmpty(activeThreadNum);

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
			assert(!mWorkers[i].joinable() && "Worker must not already be started!");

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

			if (result == PopResult::Success && job)
			{
				job();
			}
		}
	}

#endif // EDO_THREAD_IMPLEMENTATION


// ##############################################################
// #				Multiple-Producer:Single-Consumer			#
// ##############################################################

// ##################################
// #			RingBuffer			#
// ##################################

	template<typename T>
	RingBufferMPSC<T>::RingBufferMPSC(uint64_t _capacity) :
		capacity{ _capacity }
	{
		assert(capacity != 0 && "Capacity must be greater than 0!");

		mObjects = new std::optional<T>[capacity]();

		mSlotStates = new std::atomic<bool>[capacity]();
		for (uint64_t i = 0; i < capacity; ++i)
		{
			mSlotStates[i] = false;
		}
	}

	template<typename T>
	RingBufferMPSC<T>::~RingBufferMPSC()
	{
		Reset();

		delete[] mSlotStates;
		delete[] mObjects;
	}


	template <typename T>
	void RingBufferMPSC<T>::WaitEmpty()
	{
		std::unique_lock lock(mProducerGate);

		const uint64_t pushIndex = PushImplUnlocked(std::optional<T>()) + 1;
		uint64_t popIndex = mPopCursor.load(std::memory_order_acquire);

		while (!intl::IsEmpty(pushIndex, popIndex))
		{
			mPopCursor.wait(popIndex, std::memory_order_acquire);
			popIndex = mPopCursor.load(std::memory_order_acquire);
		}
	}

	template <typename T>
	void RingBufferMPSC<T>::Reset()
	{
		std::unique_lock lock(mProducerGate);

		const uint64_t pushIndex = mPushCursor.exchange(0u, std::memory_order_acquire);
		const uint64_t popIndex = mPopCursor.exchange(0u, std::memory_order_acquire);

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
	uint64_t RingBufferMPSC<T>::PushImpl(std::optional<T>&& _opt)
	{
		std::shared_lock slock(mProducerGate);

		return PushImplUnlocked(std::move(_opt));
	}

	template <typename T>
	uint64_t RingBufferMPSC<T>::PushImplUnlocked(std::optional<T>&& _opt)
	{
		uint64_t pushIndex = mPushCursor.load(std::memory_order_acquire);
		uint64_t popIndex = mPopCursor.load(std::memory_order_acquire);

		do
		{
			if (intl::IsFull(pushIndex, popIndex, capacity))
			{
				mPopCursor.wait(popIndex, std::memory_order_acquire);
				popIndex = mPopCursor.load(std::memory_order_acquire);
			}
		}
		while(!mPushCursor.compare_exchange_weak(pushIndex, pushIndex + 1, std::memory_order_acq_rel, std::memory_order_acquire));

		const uint64_t index = pushIndex % capacity;

		mObjects[index] = std::move(_opt);

#if EDO_CONFIG_DEBUG
		const bool bState = mSlotStates[index].load(std::memory_order_acquire);
		assert(!bState && "MPSC- SlotState and PushCursor out-of-sync should never happen");
#endif // EDO_CONFIG_DEBUG


		mSlotStates[index].store(true);

		mPushCursor.notify_one();
		mSlotStates[index].notify_one();
		
		return pushIndex;
	}

	template <typename T>
	bool RingBufferMPSC<T>::TryPushImpl(std::optional<T>&& _opt)
	{
		std::shared_lock slock(mProducerGate);

		return TryPushImplUnlocked(std::move(_opt));
	}

	template <typename T>
	bool RingBufferMPSC<T>::TryPushImplUnlocked(std::optional<T>&& _opt)
	{
		uint64_t pushIndex = mPushCursor.load(std::memory_order_acquire);
		const uint64_t popIndex = mPopCursor.load(std::memory_order_acquire);

		if (intl::IsFull(pushIndex, popIndex, capacity))
		{
			return false;
		}

		if (mPushCursor.compare_exchange_strong(pushIndex, pushIndex + 1, std::memory_order_acq_rel, std::memory_order_acquire))
		{
			const uint64_t index = pushIndex % capacity;

			mObjects[index] = std::move(_opt);

#if EDO_CONFIG_DEBUG
			const bool bState = mSlotStates[index].load(std::memory_order_acquire);
			assert(!bState && "MPSC- SlotState and PushCursor out-of-sync should never happen");
#endif // EDO_CONFIG_DEBUG

			mSlotStates[index].store(true);

			mPushCursor.notify_one();
			mSlotStates[index].notify_one();

			return true;
		}
		else
		{
			return false;
		}
	}

//}


//{ Consume

	template <typename T>
	PopResult RingBufferMPSC<T>::Pop(T& _obj, uint64_t& _cachedPushIndex)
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

		// Try reserve the slot if previously empty
		while (mSlotStates[index].exchange(false) != true)
		{
			mSlotStates[index].wait(false, std::memory_order_acquire);
		}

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
	PopResult RingBufferMPSC<T>::TryPop(T& _obj, uint64_t& _cachedPushIndex)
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

		// Try reserve the slot if previously empty
		if (mSlotStates[index].exchange(false) != true)
		{
			return PopResult::Failure;
		}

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

	ThreadPoolMPSC::ThreadPoolMPSC(uint64_t _ringSize) :
		mJobs{ _ringSize }
	{
		StartWorker();
	}

	ThreadPoolMPSC::~ThreadPoolMPSC()
	{
		Join(false);
	}


	void ThreadPoolMPSC::Push(Job _job)
	{
		mJobs.Push(_job);
	}


	void ThreadPoolMPSC::Join(bool _bRestart)
	{
		if (mWorker.joinable())
		{
			mJobs.WaitEmpty();

			if (mWorker.joinable())
				mWorker.join();
		}

		if (_bRestart)
		{
			StartWorker();
		}
	}


	void ThreadPoolMPSC::StartWorker()
	{
		assert(!mWorker.joinable() && "Worker must not already be started!");

		mWorker = std::thread(&ThreadPoolMPSC::WorkerUpdate, this);
	}

	void ThreadPoolMPSC::WorkerUpdate()
	{
		Job job = nullptr;

		/// Exclusive to consumer-thread
		alignas(std::hardware_destructive_interference_size) uint64_t cachedPushIndex = 0u;

		PopResult result = PopResult::Success;

		while (result != PopResult::Timeout)
		{
			result = mJobs.Pop(job, cachedPushIndex);

			if (result == PopResult::Success && job)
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

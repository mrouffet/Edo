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

	namespace intl
	{
		static constexpr uint64_t InvalidUI64 = uint64_t(-1);
	}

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
		T* mObjects = nullptr;

		alignas(std::hardware_destructive_interference_size) std::atomic<uint64_t> mPushCursor = intl::InvalidUI64;
		alignas(std::hardware_destructive_interference_size) std::atomic<uint64_t> mPopCursor = intl::InvalidUI64;

		static_assert(std::atomic<uint64_t>::is_always_lock_free);

		/// Exclusive to producer-thread
		alignas(std::hardware_destructive_interference_size) uint64_t mCachedPopIndex = intl::InvalidUI64;

#if EDO_CONFIG_DEBUG
		const std::thread::id mProducerID;
#endif

		bool IsFull(uint64_t _push, uint64_t _pop) const noexcept;
		bool IsEmpty(uint64_t _push, uint64_t _pop) const noexcept;

	public:
		const uint64_t capacity = 0;

		RingBufferSPSC(uint64_t _capacity = 32u);
		~RingBufferSPSC();


		/**
		* Producer-only: Waits until ring is empty.
		*/
		void PWaitEmpty();

		/**
		* Producer-only: Reset the ring and destroy leftovers.
		*/
		void PReset();


		/**
		* Emplace an object into the ring buffer
		* Causes producer thread to wait if the ring is full.
		*/
		template <typename... Args>
		void Emplace(Args&&... _args);

		/**
		* Try Emplace an object into the ring buffer
		* returns `false` if the ring is full.
		*/
		template <typename... Args>
		bool TryEmplace(Args&&... _args);


		/// Push an object into the ring.
		void Push(T&& _obj) { Emplace(std::move(_obj)); }
		void Push(const T& _obj) { Emplace(_obj); }

		/// Try Push an object into the ring.
		bool TryPush(T&& _obj) { TryEmplace(std::move(_obj)); }
		bool TryPush(const T& _obj) { TryEmplace(_obj); }


		/**
		* Pop an object from the ring.
		* Causes consumer thread to wait if ring is empty.
		*/
		void Pop(T& _obj, std::stop_token _st, uint64_t& _cachedPushIndex);
		void Pop(T& _obj, std::stop_token _st) { uint64_t emptyCache = intl::InvalidUI64; Pop(_obj, _st, emptyCache); }

		/**
		* Try Pop an object from the ring.
		* returns `false` if the ring is empty.
		*/
		bool TryPop(T& _obj, uint64_t& _cachedPushIndex);
		bool TryPop(T& _obj) { uint64_t emptyCache = intl::InvalidUI64; return TryPop(_obj, emptyCache); }
	};


// ##################################
// #			ThreadPool			#
// ##################################

	/**
	* Single-Producer:Single-Consumer Thread pool class
	*/
	class ThreadPoolSPSC
	{
		std::jthread mWorker;

		RingBufferSPSC<Job> mJobs;

		void WorkerUpdate();

	public:
		ThreadPoolSPSC(uint64_t _ringSize = 64u);
		~ThreadPoolSPSC();

		void Push(Job _job);

		void Join();
	};


// ##############################################################################################################################
//															IMPLEMENTATION														#
// ##############################################################################################################################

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
		mObjects = static_cast<T*>(::operator new(capacity * sizeof(T)));
	}

	template <typename T>
	RingBufferSPSC<T>::~RingBufferSPSC()
	{
		PReset();

		::operator delete(mObjects);
	}


	template <typename T>
	bool RingBufferSPSC<T>::IsFull(uint64_t _push, uint64_t _pop) const noexcept
	{
		return _push - _pop >= capacity;
	}

	template <typename T>
	bool RingBufferSPSC<T>::IsEmpty(uint64_t _push, uint64_t _pop) const noexcept
	{
		return _push == _pop;
	}


	template <typename T>
	void RingBufferSPSC<T>::PWaitEmpty()
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPSC, L"PWaitEmpty() must be called from the Producer thread!");

		const uint64_t pushIndex = mPushCursor.load(std::memory_order_relaxed);
		uint64_t popIndex = mPopCursor.load(std::memory_order_acquire);

		while (!IsEmpty(pushIndex, popIndex))
		{
			mPopCursor.wait(popIndex, std::memory_order_acquire);
			popIndex = mPopCursor.load(std::memory_order_acquire);
		}
	}

	template <typename T>
	void RingBufferSPSC<T>::PReset()
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPSC, L"PReset() must be called from the Producer thread!");

		const uint64_t pushIndex = mPushCursor.exchange(intl::InvalidUI64);
		const uint64_t popIndex = mPopCursor.exchange(intl::InvalidUI64);
		mCachedPopIndex = intl::InvalidUI64;

		mPushCursor.notify_one();

		// Destroy leftovers
		for (uint64_t i = pushIndex; i < popIndex; ++i)
		{
			mObjects[i % capacity].~T();
		}
	}



	template <typename T>
	template <typename... Args>
	void RingBufferSPSC<T>::Emplace(Args&&... _args)
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPSC, L"Emplace()/Push() must be called from the Producer thread!");

		const uint64_t pushIndex = mPushCursor.load(std::memory_order_relaxed);

		if (IsFull(pushIndex, mCachedPopIndex))
		{
			mCachedPopIndex = mPopCursor.load(std::memory_order_acquire);

			while (IsFull(pushIndex, mCachedPopIndex))
			{
				mPopCursor.wait(mCachedPopIndex, std::memory_order_acquire);
				mCachedPopIndex = mPopCursor.load(std::memory_order_acquire);
			}
		}

		const uint64_t index = pushIndex % capacity;
		new(&mObjects[index]) T(std::forward<Args>(_args)...);

		mPushCursor.store(pushIndex + 1, std::memory_order_release);
		mPushCursor.notify_one();
	}

	template <typename T>
	template <typename... Args>
	bool RingBufferSPSC<T>::TryEmplace(Args&&... _args)
	{
		EDO_ASSERT(std::this_thread::get_id() == mProducerID, Edo.Thread.SPSC, L"TryEmplace()/TryPush() must be called from the Producer thread!");
		
		const uint64_t pushIndex = mPushCursor.load(std::memory_order_relaxed);

		if (IsFull(pushIndex, mCachedPopIndex))
		{
			mCachedPopIndex = mPopCursor.load(std::memory_order_acquire);

			if (IsFull(pushIndex, mCachedPopIndex))
			{
				return false;
			}
		}

		const uint64_t index = pushIndex % capacity;
		new(&mObjects[index]) T(std::forward<Args>(_args)...);

		mPushCursor.store(pushIndex + 1, std::memory_order_release);
		mPushCursor.notify_one();

		return true;
	}


	template <typename T>
	void RingBufferSPSC<T>::Pop(T& _obj, std::stop_token _st, uint64_t& _cachedPushIndex)
	{
		const uint64_t popIndex = mPopCursor.load(std::memory_order_relaxed);

		if (popIndex == intl::InvalidUI64) // first Pop or called after PReset(): invalidate the cache.
		{
			_cachedPushIndex = intl::InvalidUI64;

			if (_st.stop_requested())
				return;
		}


		if (IsEmpty(_cachedPushIndex, popIndex))
		{
			_cachedPushIndex = mPushCursor.load(std::memory_order_acquire);

			while (IsEmpty(_cachedPushIndex, popIndex))
			{
				mPushCursor.wait(_cachedPushIndex, std::memory_order_acquire);
				_cachedPushIndex = mPushCursor.load(std::memory_order_acquire);

				if (_cachedPushIndex == intl::InvalidUI64)
				{
					/**
					* Acquire PopCursor to check if a timeout was requested (PReset()) or
					*  if we reached UI64 value normally (only using push/pop)
					*/
					const uint64_t acqPopIndex = mPopCursor.load(std::memory_order_acquire);

					if (acqPopIndex == intl::InvalidUI64 || _st.stop_requested())
					{
						// Consumer-Thread timeout/requested to stop.
						return;
					}
				}
			}
		}

		const uint64_t index = popIndex % capacity;

		_obj = std::move(mObjects[index]);

		mObjects[index].~T();

		mPopCursor.store(popIndex + 1, std::memory_order_release);
		mPopCursor.notify_one();
	}

	template <typename T>
	bool RingBufferSPSC<T>::TryPop(T& _obj, uint64_t& _cachedPushIndex)
	{
		const uint64_t popIndex = mPopCursor.load(std::memory_order_relaxed);

		if (popIndex == intl::InvalidUI64) // first Pop or called after PReset(): invalidate the cache.
		{
			_cachedPushIndex = intl::InvalidUI64;
		}


		if (IsEmpty(_cachedPushIndex, popIndex))
		{
			_cachedPushIndex = mPushCursor.load(std::memory_order_acquire);

			if (IsEmpty(_cachedPushIndex, popIndex))
			{
				return false;
			}
		}

		const uint64_t index = popIndex % capacity;

		_obj = std::move(mObjects[index]);

		mObjects[index].~T();

		mPopCursor.store(popIndex + 1, std::memory_order_release);
		mPopCursor.notify_one();

		return true;
	}


#ifdef EDO_THEAD_IMPLEMENTATION

// ##################################
// #			ThreadPool			#
// ##################################

	ThreadPoolSPSC::ThreadPoolSPSC(uint64_t _ringSize) :
		mJobs{ _ringSize }
	{
		mWorker = std::jthread(&ThreadPoolSPSC::WorkerUpdate, this);
	}

	ThreadPoolSPSC::~ThreadPoolSPSC()
	{
		Join();

		mWorker.request_stop();

		mJobs.PReset();

		if(mWorker.joinable())
			mWorker.join();
	}


	void ThreadPoolSPSC::Push(Job _job)
	{
		mJobs.Push(_job);
	}


	void ThreadPoolSPSC::Join()
	{
		mJobs.PWaitEmpty();
	}


	void ThreadPoolSPSC::WorkerUpdate()
	{
		Job job = nullptr;

		/// Exclusive to consumer-thread
		alignas(std::hardware_destructive_interference_size) uint64_t cachedPushIndex = intl::InvalidUI64;

		while (true)
		{
			mJobs.Pop(job, mWorker.get_stop_token(), cachedPushIndex);

			if (cachedPushIndex == intl::InvalidUI64)
			{
				return;
			}

			EDO_ASSERT(job, Edo.Thread.SPSC, L"Nullptr job in queue!");

			job();
			job = nullptr;
		}
	}

#endif // EDO_THEAD_IMPLEMENTATION
}

#if _MSC_VER
#pragma warning( pop )
#endif // _MSC_VER

#endif // EDO_SH_THREAD_GUARD

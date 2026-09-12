#include "ThreadUtilities.hpp"
#include <atomic>
#include <chrono>

using std::mutex;

namespace FlexKit
{   /************************************************************************************************/


	thread_local CircularStealingQueue<iWork*>* localWorkQueue  = nullptr;
	thread_local _WorkerThread*                 _localThread    = nullptr;
	thread_local iAllocator*                    _localAllocator = nullptr;
	constexpr uint64_t initialWait = 10;

	void PushToLocalQueue(iWork& work)
	{
		localWorkQueue->push_back(&work);
	}


	CircularStealingQueue<iWork*>& _GetThreadLocalQueue()
	{
		return *localWorkQueue;
	}


	void _SetThreadLocalQueue(CircularStealingQueue<iWork*>& localQueue)
	{
		localWorkQueue = &localQueue;
	}


	_WorkerThread& GetLocalThread()
	{
		return *_localThread;
	}


	/************************************************************************************************/


	void RunTask(iWork& work)
	{
		std::unique_ptr<StackAllocator> allocator;

		if (localAllocators.empty())
		{
			allocator = std::make_unique<StackAllocator>();
			allocator->Init((std::byte*)malloc(16 * MEGABYTE), 16 * MEGABYTE);
		}
		else
		{
			allocator = std::move(localAllocators.back());
			localAllocators.pop_back();
		}

		work.DoWork(*allocator);

		allocator->clear();

		localAllocators.emplace_back(std::move(allocator));
	}


	/************************************************************************************************/


	_WorkerThread::_WorkerThread(iAllocator* ThreadMemory) :
		Running		{ false },
		Quit		{ false },
		hasJob		{ false },
		workQueue	{ ThreadMemory },
		Allocator	{ ThreadMemory } {}

	_WorkerThread::~_WorkerThread()
	{
		workQueue.Release();

		if (Thread.joinable())
			Thread.join();
	}


	/************************************************************************************************/


	bool _WorkerThread::AddItem(iWork* Work) noexcept
	{
		std::unique_lock lock{ exclusive };

		workCount++;

		if (Quit)
			return false;

		workQueue.push_back(Work);

		if (!Running)
			CV.notify_all();

		return true;
	}


	/************************************************************************************************/


	void _WorkerThread::Shutdown() noexcept
	{
		Quit = true;
		CV.notify_all();
	}


	/************************************************************************************************/


	void _WorkerThread::_Run()
	{
		using namespace std::chrono_literals;

		Running.store(true);

		EXITSCOPE({
			Running.store(false);
		});

		while (true)
		{
#ifdef X64
			uint64_t waitTime = initialWait;
#else
			auto waitTime = std::chrono::nanoseconds{ 10 };
#endif
			
			
			for(size_t I = 0; I < 10; I++)
			{
				EXITSCOPE({
					Manager->DecrementActiveWorkerCount();
					});

				Manager->IncrementActiveWorkerCount();

				if (auto workItem = Manager->FindWork(!Quit); workItem)
				{
					I = 0;
					hasJob.store(true, std::memory_order_release);

					RunTask(*workItem);

					hasJob.store(false, std::memory_order_release);
				}
				else if(I > 1) // Reduce thread contention a little
				{
#ifdef X64
					if (waitTime < 1000)
					    _tpause(0x01, waitTime + __rdtsc());
					else
						_tpause(0x00, waitTime + __rdtsc());
#else
                    std::this_thread::sleep_for(waitTime);
#endif
					waitTime = 2 * waitTime;
				}
			}

			Manager->WaitForWork();

			if (Quit && localWorkQueue->size() == 0)
				return;
		}

	}


	/************************************************************************************************/


	bool _WorkerThread::IsRunning() noexcept
	{
		return Running.load(std::memory_order_relaxed);
	}


	bool _WorkerThread::HasJob() noexcept
	{
		return hasJob;
	}


	void _WorkerThread::Wake() noexcept
	{
		CV.notify_all();
	}


	/************************************************************************************************/


	void _WorkerThread::Start() noexcept
	{
		Thread = std::move(
			std::thread([&]
				{
					profiler.GetThreadProfiler();

					localWorkQueue  = &workQueue;
					_localThread    = this;

					_Run();
				}));
	}


	/************************************************************************************************/


	bool _WorkerThread::hasWork() noexcept
	{
		return !localWorkQueue->empty();
	}

	
	/************************************************************************************************/


	iWork* _WorkerThread::Steal() noexcept
	{

		iWork* work = nullptr;
		localWorkQueue->Steal(work);

		return work;
	}


	/************************************************************************************************/


	_BackgrounWorkQueue::_BackgrounWorkQueue(iAllocator* allocator) :
		queue{ allocator },
		workList{ allocator }
	{
		backgroundThread = std::thread{
			[&]
			{
				profiler.GetThreadProfiler();

				localWorkQueue = &queue;
				running = true;

				Run();
			} };
	}



	void _BackgrounWorkQueue::Shutdown()
	{
		running = false;
		cv.notify_all();

		if(backgroundThread.joinable())
			backgroundThread.join();
	}


	void _BackgrounWorkQueue::PushWork(iWork& work)
	{
		std::scoped_lock localLock{ lock };
		workList.push_back(work);

		cv.notify_one();
	}


	void _BackgrounWorkQueue::Run()
	{
		while (running)
		{
			if (workList.size())
			{
				std::scoped_lock localLock{ lock };
				while (workList.size())
					queue.push_back(workList.pop_back());
			}
			else
			{
				std::mutex m;
				std::unique_lock ul{ m };

				cv.wait(ul);
			}
		}
	}


	CircularStealingQueue<iWork*>& _BackgrounWorkQueue::GetQueue()
	{
		return queue;
	}


	bool _BackgrounWorkQueue::Running()
	{
		return running;
	}


	/************************************************************************************************/


	WorkBarrier::WorkBarrier(
		ThreadManager&	IN_threads,
		iAllocator*		IN_allocator) :
		PostEvents	{ IN_allocator },
		threads		{ IN_threads } { }


	/************************************************************************************************/


	WorkBarrier::~WorkBarrier()
	{
		JoinLocal();
	}


	/************************************************************************************************/


	void WorkBarrier::AddWork(iWork& work)
	{
		++tasksInProgress;
		++tasksScheduled;

		work.Subscribe(
			[&]
			{
				tasksInProgress.fetch_sub(1, std::memory_order::seq_cst);
			});
	}


	/************************************************************************************************/


	void WorkBarrier::AddWork(WorkBarrier& barrier)
	{
		++tasksInProgress;
		++tasksScheduled;

		barrier.AddOnCompletionEvent(
			[&]
			{
				tasksInProgress.fetch_sub(1, std::memory_order::seq_cst);
			});
	}


	/************************************************************************************************/


	void WorkBarrier::AddOnCompletionEvent(OnCompletionEvent Callback)
	{
		PostEvents.emplace_back(std::move(Callback));
	}


	/************************************************************************************************/


	void WorkBarrier::Wait()
	{
		joined = true;

#ifdef X64
		uint64_t waitTime = initialWait;
#endif
		do
		{
			if (!tasksInProgress.load(std::memory_order::acquire))
				return OnEnd();

#ifdef X64
			if (waitTime > 1000)
				_tpause(0x00, waitTime + __rdtsc());
			else
			    _tpause(0x01, waitTime + __rdtsc());
			waitTime = Min(20'000, waitTime * 2);
#endif
		} while (true);

		if(tasksScheduled.load(std::memory_order::acquire) == 0)
			OnEnd();
	}


	/************************************************************************************************/


	void WorkBarrier::Join()
	{
		if (joined.load(std::memory_order::acquire))
			return;

		joined.store(true, std::memory_order::release);

		if (!tasksInProgress.load(std::memory_order::acquire))
			return;

#ifdef X64
		constexpr uint64_t initialWait = 10;
		uint64_t waitTime = initialWait;
#endif
		do
		{	
			if (!tasksInProgress.load(std::memory_order::acquire))
				break;

			for (auto work = threads.FindWork(); work; work = threads.FindWork())
			{
				RunTask(*work);
				waitTime = initialWait;
			}

#ifdef X64
			if (waitTime > 1000)
				_tpause(0x00, waitTime + __rdtsc());
			else
				_tpause(0x01, waitTime + __rdtsc());

			waitTime = Min(20'000, waitTime * 2);
#endif
		} while (true);

		OnEnd();
	}


	/************************************************************************************************/


	void WorkBarrier::JoinLocal()
	{
		if (joined.load(std::memory_order::acquire))
			return;

		joined.store(true, std::memory_order::release);

		while(tasksInProgress.load(std::memory_order::acquire))
		{
			ProfileFunctionLabeled(Joined);

			auto work = localWorkQueue->pop_back().value_or(nullptr);
			if (work)
				RunTask(*work);
			else break;
		}

		Wait();
	}


	/************************************************************************************************/


	void WorkBarrier::Reset()
	{
		tasksInProgress.store(0, std::memory_order_relaxed);
		tasksScheduled.store(0, std::memory_order_relaxed);
		joined.store(false, std::memory_order_relaxed);
		ranCompletions.store(false, std::memory_order_relaxed);
	}


	/************************************************************************************************/


	void WorkBarrier::OnEnd()
	{
		if (joined.load(std::memory_order_relaxed) && !ranCompletions.load(std::memory_order_relaxed))
		{
			bool expected = false;
			if (ranCompletions.compare_exchange_strong(expected, true))
			{
				Vector events{ std::move(PostEvents) };

				for (auto& evt : events)
					evt();
			}
		}
	}


	/************************************************************************************************/


	ThreadManager::ThreadManager(const size_t threadCount, iAllocator* IN_allocator) :
		threads				{ },
		allocator			{ IN_allocator		},
		workingThreadCount	{ 0					},
		workerCount			{ threadCount		},
		workQueues			{ IN_allocator		},
		mainThreadQueue		{ IN_allocator		},
		backgroundQueue		{ IN_allocator		}
	{
		FK_ASSERT(WorkerThread::Manager == nullptr);

		WorkerThread::Manager = this;
		_SetThreadLocalQueue(mainThreadQueue);
		workQueues.push_back(&mainThreadQueue);

		buffer = std::make_unique<std::array<std::byte, MEGABYTE * 16>>();
		localAllocator.Init(buffer->data(), MEGABYTE * 16);
		_localAllocator = localAllocator;

		for (size_t I = 0; I < workerCount; ++I)
		{
			auto& thread = allocator->allocate<WorkerThread>(allocator);
			threads.push_back(thread);
			workQueues.push_back(&thread.GetQueue());
		}

		for (auto& thread : threads)
			thread.Start();
	}


	/************************************************************************************************/


	void ThreadManager::Release()
	{
		WaitForWorkersToComplete(localAllocator);

		SendShutdown();

		WaitForShutdown();

		while (!threads.empty())
		{
			WorkerThread* worker = nullptr;
			if (threads.try_pop_back(worker))
				allocator->release(worker);
		}

		backgroundQueue.Shutdown();
	}


	/************************************************************************************************/


	void ThreadManager::SendShutdown()
	{
		for (auto& I : threads)
			I.Shutdown();
	}


	/************************************************************************************************/


	void ThreadManager::AddWork(iWork* newWork) noexcept
	{
		PushToLocalQueue(*newWork);

		workerWait.notify_one();
	}


	/************************************************************************************************/


	void ThreadManager::AddBackgroundWork(iWork& newWork) noexcept
	{
		backgroundQueue.PushWork(newWork);
	}


	/************************************************************************************************/


	void ThreadManager::WaitForWorkersToComplete(iAllocator& tempAllocator)
	{
		auto& localWorkQueue = _GetThreadLocalQueue();
		while (!localWorkQueue.empty())
		{
			if (auto workItem = FindWork(true); workItem)
				RunTask(*workItem);
		}
		while (workingThreadCount > 0);
	}


	/************************************************************************************************/


	void ThreadManager::WaitForShutdown() noexcept // TODO: this does not work!
	{
		bool threadRunnings = false;

		do
		{
			threadRunnings = false;
			for (auto& I : threads) {
				threadRunnings |= I.IsRunning();
				I.Shutdown();
			}

			workerWait.notify_all();
		} while (threadRunnings);
	}


	/************************************************************************************************/


	void ThreadManager::IncrementActiveWorkerCount() noexcept
	{
		workingThreadCount++;
		CV.notify_all();
	}


	/************************************************************************************************/


	void ThreadManager::DecrementActiveWorkerCount() noexcept
	{
		workingThreadCount--;
		CV.notify_all();
	}


	/************************************************************************************************/


	void ThreadManager::WaitForWork() noexcept
	{
		std::mutex m;
		std::unique_lock l{ m };

		workerWait.wait_for(l, 5ms);
	}


	/************************************************************************************************/


	iWork* ThreadManager::FindWork(bool stealBackground)
	{
		auto& localWorkQueue = _GetThreadLocalQueue();

		if (auto res = localWorkQueue.pop_back(); res)
			return res.value();

		thread_local static const size_t startingPoint = randomDevice();

		for (size_t I = 0; I < workQueues.size(); ++I)
		{
			const size_t idx = (I + startingPoint) % workQueues.size();

			iWork* work = nullptr;

			if (auto res = workQueues[idx]->Steal(work); res)
				return work;
		}

		if (stealBackground)
		{
			iWork* work = nullptr;
			backgroundQueue.GetQueue().Steal(work);
			return work;
		}
		else
			return nullptr;
	}


	/************************************************************************************************/


	size_t ThreadManager::GetThreadCount() const noexcept
	{
		return workerCount;
	}


	/************************************************************************************************/


	void DependencyBarrier::AddInput(iWork* work)
	{
		dependencyCounter.fetch_add(1);
		work->Subscribe([&] { (*this)(); });
	}


	/************************************************************************************************/


	void DependencyBarrier::operator() ()
	{
		auto index = dependencyCounter.fetch_sub(1);

		if (index == 1 && work != nullptr)
		{
			PushToLocalQueue(*work);
			work = nullptr;
		}
	}


	/************************************************************************************************/


	void DependencyBarrier::Start(iWork& IN_work)
	{
		work = &IN_work;

		if (dependencyCounter == 0)
			PushToLocalQueue(*work);
	}


}	/************************************************************************************************/


/**********************************************************************

Copyright (c) 2015 - 2021 Robert May

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included
in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**********************************************************************/


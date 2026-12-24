/*
 * src/Testing/test_ThreadPool.cpp
 * This file is part of Emeraude-Base
 *
 * Copyright (C) 2010-2026 - Sébastien Léon Claude Christian Bémelmans "LondNoir" <londnoir@gmail.com>
 *
 * Emeraude-Base is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * Emeraude-Base is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with Emeraude-Base; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * Complete project and additional information can be found at :
 * https://github.com/EmeraudeEngine/emeraude-base
 *
 * --- THIS IS AUTOMATICALLY GENERATED, DO NOT CHANGE ---
 */

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <numeric>
#include <random>
#include <sstream>
#include <stop_token>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "DiagnosticsCapture.hpp"
#include "Logging/Severity.hpp"
#include "Math/Space2D/AARectangle.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/Processor.hpp"
#include "Thread.hpp"
#include "ThreadPool.hpp"
#include "Time/Elapsed/PrintScopeRealTime.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Math;
using namespace EmEn::Base::PixelFactory;
using namespace EmEn::Base::Time::Elapsed;

/* ============================================================================
 * Task class tests
 * ============================================================================ */

TEST(ThreadPoolTask, DefaultConstructor)
{
	ThreadPool::Task task;

	EXPECT_TRUE(task.empty());
	EXPECT_FALSE(static_cast< bool >(task));
}

TEST(ThreadPoolTask, ConstructFromSmallLambda)
{
	bool executed = false;
	ThreadPool::Task task{[&executed] { executed = true; }};

	EXPECT_FALSE(task.empty());
	EXPECT_TRUE(static_cast< bool >(task));
	EXPECT_TRUE(task.isSmall());

	task();

	EXPECT_TRUE(executed);
}

TEST(ThreadPoolTask, ConstructFromLargeLambda)
{
	/* Create a lambda with a capture larger than SmallBufferSize (48 bytes). */
	std::array< int, 20 > largeCapture{};  /* 80 bytes on most platforms. */
	largeCapture.fill(42);
	bool executed = false;

	ThreadPool::Task task{[largeCapture, &executed] {
		executed = true;
		/* Use largeCapture to prevent optimization. */
		volatile int sum = 0;
		for ( const auto & val : largeCapture )
		{
			sum += val;
		}
	}};

	EXPECT_FALSE(task.empty());
	EXPECT_TRUE(static_cast< bool >(task));
	EXPECT_FALSE(task.isSmall());

	task();

	EXPECT_TRUE(executed);
}

TEST(ThreadPoolTask, MoveConstructor)
{
	int value = 0;
	ThreadPool::Task task1{[&value] { value = 42; }};

	EXPECT_FALSE(task1.empty());

	ThreadPool::Task task2{std::move(task1)};

	/* cppcheck-suppress accessMoved ; the test asserts the moved-from state, part of the documented contract. */
	EXPECT_TRUE(task1.empty());
	EXPECT_FALSE(task2.empty());

	task2();

	EXPECT_EQ(value, 42);
}

TEST(ThreadPoolTask, MoveAssignment)
{
	int value = 0;
	ThreadPool::Task task1{[&value] { value = 42; }};
	ThreadPool::Task task2;

	EXPECT_FALSE(task1.empty());
	EXPECT_TRUE(task2.empty());

	task2 = std::move(task1);

	/* cppcheck-suppress accessMoved ; the test asserts the moved-from state, part of the documented contract. */
	EXPECT_TRUE(task1.empty());
	EXPECT_FALSE(task2.empty());

	task2();

	EXPECT_EQ(value, 42);
}

TEST(ThreadPoolTask, MoveAssignmentSelfAssignment)
{
	int value = 0;
	ThreadPool::Task task{[&value] { value = 42; }};

	/* Self-assignment should be safe. */
	auto & taskRef = task;
	task = std::move(taskRef);

	EXPECT_FALSE(task.empty());

	task();

	EXPECT_EQ(value, 42);
}

TEST(ThreadPoolTask, IsSmallResetOnMoveAndClear)
{
	int value = 0;
	ThreadPool::Task task1{[&value] { value = 1; }};

	EXPECT_TRUE(task1.isSmall());

	/* Regression: moved-from tasks are empty; isSmall() must not report a stale true. */
	ThreadPool::Task task2{std::move(task1)};

	/* cppcheck-suppress accessMoved ; the test asserts the moved-from state, part of the documented contract. */
	EXPECT_TRUE(task1.empty());
	/* cppcheck-suppress accessMoved ; the test asserts the moved-from state, part of the documented contract. */
	EXPECT_FALSE(task1.isSmall());
	EXPECT_TRUE(task2.isSmall());

	/* Move assignment resets the source the same way. */
	ThreadPool::Task task3;
	task3 = std::move(task2);

	/* cppcheck-suppress accessMoved ; the test asserts the moved-from state, part of the documented contract. */
	EXPECT_TRUE(task2.empty());
	/* cppcheck-suppress accessMoved ; the test asserts the moved-from state, part of the documented contract. */
	EXPECT_FALSE(task2.isSmall());
	EXPECT_TRUE(task3.isSmall());
}

TEST(ThreadPoolTask, MoveOnlyCapture)
{
	auto ptr = std::make_unique< int >(42);
	int result = 0;

	ThreadPool::Task task{[p = std::move(ptr), &result] {
		result = *p;
	}};

	EXPECT_FALSE(task.empty());

	task();

	EXPECT_EQ(result, 42);
}

TEST(ThreadPoolTask, FunctionPointer)
{
	static int staticValue = 0;

	ThreadPool::Task task{[] { staticValue = 123; }};

	task();

	EXPECT_EQ(staticValue, 123);
}

TEST(ThreadPoolTask, StdFunction)
{
	int value = 0;
	std::function< void () > func = [&value] { value = 99; };

	ThreadPool::Task task{std::move(func)};

	task();

	EXPECT_EQ(value, 99);
}

/* NOTE: The callables below are only ever named inside unevaluated operands (static_assert / noexcept):
 * none of their members is odr-used. A named namespace gives them external linkage, so the compiler does
 * not report those members as unused, as it does for a local or anonymous-namespace class. */
namespace TaskNoexceptProbes
{
	/* Callable with a throwing copy constructor but a noexcept move constructor:
	 * constructing from an LVALUE copies, so the specification must be false.
	 * (Regression: the spec used to test is_nothrow_move_constructible only,
	 * promising noexcept for a construction that could actually throw.) */
	struct ThrowingCopy
	{
		ThrowingCopy () noexcept = default;
		ThrowingCopy (const ThrowingCopy &) noexcept(false) { }
		ThrowingCopy (ThrowingCopy &&) noexcept = default;
		ThrowingCopy & operator= (const ThrowingCopy &) = delete;
		ThrowingCopy & operator= (ThrowingCopy &&) = delete;
		~ThrowingCopy () = default;

		void operator() () const noexcept { }
	};

	/* Callable larger than the small buffer: heap path, never noexcept. */
	struct BigCallable
	{
		std::array< std::byte, ThreadPool::SmallBufferSize + 1 > data{};

		void operator() () const noexcept { }
	};
}

TEST(ThreadPoolTask, ConstructorNoexceptSpecification)
{
	using TaskNoexceptProbes::ThrowingCopy;
	using TaskNoexceptProbes::BigCallable;

	/* Small, nothrow-constructible rvalue lambda: small-buffer path, noexcept. */
	static_assert(noexcept(ThreadPool::Task{[] { }}));

	/* ThrowingCopy from an LVALUE copies: the specification must be false. */
	static_assert(!noexcept(ThreadPool::Task{std::declval< ThrowingCopy & >()}));

	/* The same callable moved in takes the nothrow move: noexcept again. */
	static_assert(noexcept(ThreadPool::Task{std::declval< ThrowingCopy >()}));

	/* BigCallable exceeds the small buffer: heap path, never noexcept. */
	static_assert(!noexcept(ThreadPool::Task{std::declval< BigCallable >()}));

	SUCCEED();
}

TEST(ThreadPoolTask, OverAlignedCallableFallsBackToHeap)
{
	/* A callable that FITS the small buffer by size but is over-aligned must take
	 * the heap path (the inline buffer only guarantees max_align_t alignment) and
	 * must therefore not advertise a noexcept construction. */
	struct alignas(2 * alignof(std::max_align_t)) OverAligned
	{
		float values[4]{};

		void operator() () const noexcept { }
	};

	static_assert(sizeof(OverAligned) <= ThreadPool::SmallBufferSize);
	static_assert(alignof(OverAligned) > alignof(std::max_align_t));
	static_assert(!noexcept(ThreadPool::Task{std::declval< OverAligned >()}));

	ThreadPool::Task task{OverAligned{}};

	EXPECT_FALSE(task.isSmall());

	task();
}

/* ============================================================================
 * ThreadPool construction tests
 * ============================================================================ */

TEST(ThreadPool, DefaultConstructor)
{
	ThreadPool pool;

	EXPECT_GE(pool.threadCount(), 1U);
	EXPECT_LE(pool.threadCount(), std::thread::hardware_concurrency());
}

TEST(ThreadPool, ConstructorWithThreadCount)
{
	ThreadPool pool(4);

	EXPECT_EQ(pool.threadCount(), 4U);
}

TEST(ThreadPool, ConstructorWithZeroThreads)
{
	/* Zero threads should be adjusted to at least 1. */
	ThreadPool pool(0);

	EXPECT_GE(pool.threadCount(), 1U);
}

TEST(ThreadPool, ConstructorWithOneThread)
{
	ThreadPool pool(1);

	EXPECT_EQ(pool.threadCount(), 1U);
}

TEST(ThreadPool, IsCurrentThreadWorkerTellsAWorkerFromTheCaller)
{
	/* The calling thread is no worker, before a pool exists and beside one. */
	EXPECT_FALSE(ThreadPool::isCurrentThreadWorker());

	ThreadPool pool(2);
	std::atomic< int > answers{0};
	std::atomic< int > workers{0};

	for ( int index = 0; index < 8; ++index )
	{
		pool.enqueue([&answers, &workers] {
			if ( ThreadPool::isCurrentThreadWorker() )
			{
				workers.fetch_add(1);
			}

			answers.fetch_add(1);
		});
	}

	pool.wait();

	EXPECT_EQ(answers.load(), 8);
	EXPECT_EQ(workers.load(), 8);
	EXPECT_FALSE(ThreadPool::isCurrentThreadWorker());
}

/* ============================================================================
 * enqueue tests
 * ============================================================================ */

TEST(ThreadPool, EnqueueSimpleTask)
{
	ThreadPool pool(2);
	std::atomic< bool > executed{false};

	pool.enqueue([&executed] {
		executed = true;
	});

	pool.wait();

	EXPECT_TRUE(executed.load());
}

TEST(ThreadPool, EnqueueMultipleTasks)
{
	ThreadPool pool(4);
	constexpr size_t taskCount = 100;
	std::atomic< size_t > counter{0};

	for ( size_t i = 0; i < taskCount; ++i )
	{
		pool.enqueue([&counter] {
			counter.fetch_add(1, std::memory_order_relaxed);
		});
	}

	pool.wait();

	EXPECT_EQ(counter.load(), taskCount);
}

TEST(ThreadPool, EnqueueWithCapture)
{
	ThreadPool pool(2);
	std::vector< int > results(10, 0);
	std::atomic< size_t > completed{0};

	for ( size_t i = 0; i < results.size(); ++i )
	{
		pool.enqueue([&results, &completed, i] {
			results[i] = static_cast< int >(i * 2);
			completed.fetch_add(1, std::memory_order_relaxed);
		});
	}

	pool.wait();

	EXPECT_EQ(completed.load(), results.size());

	for ( size_t i = 0; i < results.size(); ++i )
	{
		EXPECT_EQ(results[i], static_cast< int >(i * 2));
	}
}

TEST(ThreadPool, EnqueueStdFunction)
{
	ThreadPool pool(2);
	std::atomic< int > value{0};

	std::function< void () > task = [&value] {
		value.store(42, std::memory_order_relaxed);
	};

	pool.enqueue(std::move(task));
	pool.wait();

	EXPECT_EQ(value.load(), 42);
}

/* ============================================================================
 * enqueueWithResult tests (only available with exceptions enabled)
 * ============================================================================ */

#ifdef __cpp_exceptions
TEST(ThreadPool, EnqueueWithResultInt)
{
	ThreadPool pool(2);

	auto future = pool.enqueueWithResult([] {
		return 42;
	});

	EXPECT_EQ(future.get(), 42);
}

TEST(ThreadPool, EnqueueWithResultVoid)
{
	ThreadPool pool(2);
	std::atomic< bool > executed{false};

	auto future = pool.enqueueWithResult([&executed] {
		executed = true;
	});

	future.get();

	EXPECT_TRUE(executed.load());
}

TEST(ThreadPool, EnqueueWithResultString)
{
	ThreadPool pool(2);

	auto future = pool.enqueueWithResult([] {
		return std::string("Hello, ThreadPool!");
	});

	EXPECT_EQ(future.get(), "Hello, ThreadPool!");
}

TEST(ThreadPool, EnqueueWithResultException)
{
	ThreadPool pool(2);

	auto future = pool.enqueueWithResult([]() -> int {
		throw std::runtime_error("Test exception");
	});

	EXPECT_THROW(future.get(), std::runtime_error);
}

TEST(ThreadPool, EnqueueWithResultMultiple)
{
	ThreadPool pool(4);
	constexpr size_t taskCount = 50;
	std::vector< std::future< size_t > > futures;
	futures.reserve(taskCount);

	for ( size_t i = 0; i < taskCount; ++i )
	{
		futures.push_back(pool.enqueueWithResult([i] {
			return i * i;
		}));
	}

	for ( size_t i = 0; i < taskCount; ++i )
	{
		EXPECT_EQ(futures[i].get(), i * i);
	}
}
#endif

/* ============================================================================
 * enqueueBatch tests
 * ============================================================================ */

TEST(ThreadPool, EnqueueBatchEmpty)
{
	ThreadPool pool(2);
	std::vector< std::function< void () > > tasks;

	size_t enqueued = pool.enqueueBatch(tasks.begin(), tasks.end());

	EXPECT_EQ(enqueued, 0U);
}

TEST(ThreadPool, EnqueueBatchMultipleTasks)
{
	ThreadPool pool(4);
	constexpr size_t taskCount = 100;
	std::atomic< size_t > counter{0};
	std::vector< std::function< void () > > tasks;
	tasks.reserve(taskCount);

	for ( size_t i = 0; i < taskCount; ++i )
	{
		tasks.emplace_back([&counter] {
			counter.fetch_add(1, std::memory_order_relaxed);
		});
	}

	const size_t enqueued = pool.enqueueBatch(tasks.begin(), tasks.end());

	EXPECT_EQ(enqueued, taskCount);

	pool.wait();

	EXPECT_EQ(counter.load(), taskCount);
}

TEST(ThreadPool, EnqueueBatchDistribution)
{
	ThreadPool pool(4);
	constexpr size_t taskCount = 16;
	std::atomic< size_t > counter{0};
	std::vector< std::function< void () > > tasks;

	for ( size_t i = 0; i < taskCount; ++i )
	{
		tasks.emplace_back([&counter] {
			counter.fetch_add(1, std::memory_order_relaxed);
		});
	}

	pool.enqueueBatch(tasks.begin(), tasks.end());
	pool.wait();

	EXPECT_EQ(counter.load(), taskCount);
}

/* ============================================================================
 * parallelFor tests
 * ============================================================================ */

TEST(ThreadPool, ParallelForEmptyRange)
{
	ThreadPool pool(4);
	std::atomic< size_t > counter{0};

	/* Empty range should not execute the body. */
	pool.parallelFor(size_t{0}, size_t{0}, [&counter](size_t) {
		counter.fetch_add(1, std::memory_order_relaxed);
	});

	EXPECT_EQ(counter.load(), 0U);
}

TEST(ThreadPool, ParallelForReversedRange)
{
	ThreadPool pool(4);
	std::atomic< size_t > counter{0};

	/* Reversed range (start >= end) should not execute. */
	pool.parallelFor(size_t{10}, size_t{5}, [&counter](size_t) {
		counter.fetch_add(1, std::memory_order_relaxed);
	});

	EXPECT_EQ(counter.load(), 0U);
}

TEST(ThreadPool, ParallelForSimple)
{
	ThreadPool pool(4);
	constexpr size_t size = 1000;
	std::vector< int > data(size, 0);

	pool.parallelFor(size_t{0}, size, [&data](size_t i) {
		data[i] = static_cast< int >(i * 2);
	});

	for ( size_t i = 0; i < size; ++i )
	{
		EXPECT_EQ(data[i], static_cast< int >(i * 2));
	}
}

TEST(ThreadPool, ParallelForAllIndicesExecuted)
{
	ThreadPool pool(4);
	constexpr size_t size = 500;
	std::vector< std::atomic< int > > flags(size);

	for ( auto & flag : flags )
	{
		flag.store(0, std::memory_order_relaxed);
	}

	pool.parallelFor(size_t{0}, size, [&flags](size_t i) {
		flags[i].fetch_add(1, std::memory_order_relaxed);
	});

	/* Verify each index was executed exactly once. */
	for ( size_t i = 0; i < size; ++i )
	{
		EXPECT_EQ(flags[i].load(), 1) << "Index " << i << " was not executed exactly once";
	}
}

TEST(ThreadPool, ParallelForWithOffset)
{
	ThreadPool pool(4);
	constexpr size_t start = 10;
	constexpr size_t end = 110;
	std::vector< int > data(end, -1);

	pool.parallelFor(start, end, [&data](size_t i) {
		data[i] = static_cast< int >(i);
	});

	/* Values before start should be unchanged. */
	for ( size_t i = 0; i < start; ++i )
	{
		EXPECT_EQ(data[i], -1);
	}

	/* Values in range should be set. */
	for ( size_t i = start; i < end; ++i )
	{
		EXPECT_EQ(data[i], static_cast< int >(i));
	}
}

TEST(ThreadPool, ParallelForWithGrainSize)
{
	ThreadPool pool(4);
	constexpr size_t size = 1000;
	std::atomic< size_t > counter{0};

	pool.parallelFor(size_t{0}, size, [&counter](size_t) {
		counter.fetch_add(1, std::memory_order_relaxed);
	}, 100);

	EXPECT_EQ(counter.load(), size);
}

TEST(ThreadPool, ParallelForZeroGrainSize)
{
	ThreadPool pool(4);

	/* Regression: a grain size of 0 with a range smaller than numWorkers * 4 used to
	 * produce a zero effective grain and a division by zero. It must behave as 1. */
	constexpr size_t size = 10;
	std::vector< std::atomic< int > > hits(size);

	for ( auto & hit : hits )
	{
		hit.store(0, std::memory_order_relaxed);
	}

	pool.parallelFor(size_t{0}, size, [&hits](size_t i) {
		hits[i].fetch_add(1, std::memory_order_relaxed);
	}, 0);

	for ( size_t i = 0; i < size; ++i )
	{
		EXPECT_EQ(hits[i].load(), 1) << "Index " << i << " was not executed exactly once";
	}
}

TEST(ThreadPool, ParallelForFewerChunksThanWorkers)
{
	/* 30 iterations with grain 10 make 3 chunks for 8 workers: the pool must only
	 * enqueue useful helpers and still cover the range exactly once. */
	ThreadPool pool(8);
	constexpr size_t size = 30;
	std::vector< std::atomic< int > > hits(size);

	for ( auto & hit : hits )
	{
		hit.store(0, std::memory_order_relaxed);
	}

	pool.parallelFor(size_t{0}, size, [&hits](size_t i) {
		hits[i].fetch_add(1, std::memory_order_relaxed);
	}, 10);

	for ( size_t i = 0; i < size; ++i )
	{
		EXPECT_EQ(hits[i].load(), 1) << "Index " << i << " was not executed exactly once";
	}
}

TEST(ThreadPool, NestedParallelForOnSaturatedPool)
{
	/* Regression: parallelFor used to wait for its helper TASKS to complete, which can
	 * never happen when every worker is already busy inside the outer tasks -> livelock.
	 * Completion is now counted per CHUNK: the nested call finishes on its calling
	 * thread and the late helpers run afterwards as no-ops. */
	ThreadPool pool(2);
	std::atomic< size_t > total{0};
	std::atomic< size_t > outerDone{0};

	for ( size_t outer = 0; outer < 2; ++outer )
	{
		ASSERT_TRUE(pool.enqueue([&pool, &total, &outerDone] {
			pool.parallelFor(size_t{0}, size_t{1000}, [&total](size_t) {
				total.fetch_add(1, std::memory_order_relaxed);
			});

			outerDone.fetch_add(1, std::memory_order_relaxed);
		}));
	}

	pool.wait();

	EXPECT_EQ(outerDone.load(), 2U);
	EXPECT_EQ(total.load(), 2000U);
}

TEST(ThreadPool, ParallelForSmallWorkload)
{
	/* With a single thread pool, small workloads should run sequentially. */
	ThreadPool pool(1);
	constexpr size_t size = 10;
	std::vector< int > data(size, 0);

	pool.parallelFor(size_t{0}, size, [&data](size_t i) {
		data[i] = static_cast< int >(i);
	});

	for ( size_t i = 0; i < size; ++i )
	{
		EXPECT_EQ(data[i], static_cast< int >(i));
	}
}

/* NOTE: parallelFor requires unsigned integer types due to the std::unsigned_integral constraint.
 * This test verifies functionality with size_t. */
TEST(ThreadPool, ParallelForIntegerType)
{
	ThreadPool pool(4);
	constexpr size_t size = 100;
	std::vector< int > data(size, 0);

	pool.parallelFor(size_t{0}, size, [&data](size_t i) {
		data[i] = static_cast< int >(i * 3);
	});

	for ( size_t i = 0; i < size; ++i )
	{
		EXPECT_EQ(data[i], static_cast< int >(i * 3));
	}
}

TEST(ThreadPool, ParallelForAccumulation)
{
	ThreadPool pool(4);
	constexpr size_t size = 10000;
	std::vector< size_t > values(size);

	pool.parallelFor(size_t{0}, size, [&values](size_t i) {
		values[i] = i;
	});

	/* Sum should be 0 + 1 + 2 + ... + (size-1) = size * (size - 1) / 2. */
	size_t sum = std::accumulate(values.begin(), values.end(), size_t{0});
	size_t expected = size * (size - 1) / 2;

	EXPECT_EQ(sum, expected);
}

/* ============================================================================
 * parallelFor (range overload: body(chunkStart, chunkEnd)) tests
 * ============================================================================ */

TEST(ThreadPool, ParallelForRangeEmptyRange)
{
	ThreadPool pool(4);
	std::atomic< size_t > chunkCount{0};

	/* Empty range must not invoke the body at all. */
	pool.parallelFor(size_t{0}, size_t{0}, [&chunkCount](size_t, size_t) {
		chunkCount.fetch_add(1, std::memory_order_relaxed);
	});

	EXPECT_EQ(chunkCount.load(), 0U);
}

TEST(ThreadPool, ParallelForRangeReversedRange)
{
	ThreadPool pool(4);
	std::atomic< size_t > chunkCount{0};

	/* Reversed range (start >= end) must not invoke the body. */
	pool.parallelFor(size_t{10}, size_t{5}, [&chunkCount](size_t, size_t) {
		chunkCount.fetch_add(1, std::memory_order_relaxed);
	});

	EXPECT_EQ(chunkCount.load(), 0U);
}

TEST(ThreadPool, ParallelForRangeCoversEachIndexOnce)
{
	ThreadPool pool(4);
	constexpr size_t size = 5000;
	std::vector< std::atomic< int > > hits(size);

	for ( auto & hit : hits )
	{
		hit.store(0, std::memory_order_relaxed);
	}

	std::atomic< bool > boundsValid{true};

	pool.parallelFor(size_t{0}, size, [&](size_t chunkStart, size_t chunkEnd) {
		/* Every chunk must be a non-empty sub-range within [0, size). */
		if ( chunkStart >= chunkEnd || chunkEnd > size )
		{
			boundsValid.store(false, std::memory_order_relaxed);

			return;
		}

		for ( size_t i = chunkStart; i < chunkEnd; ++i )
		{
			hits[i].fetch_add(1, std::memory_order_relaxed);
		}
	});

	EXPECT_TRUE(boundsValid.load()) << "A chunk reported invalid or out-of-range bounds";

	/* The union of all chunks must cover [0, size) exactly once (disjoint + complete). */
	for ( size_t i = 0; i < size; ++i )
	{
		EXPECT_EQ(hits[i].load(), 1) << "Index " << i << " was not covered exactly once";
	}
}

TEST(ThreadPool, ParallelForRangeChunksTileTheRange)
{
	ThreadPool pool(4);
	constexpr size_t start = 0;
	constexpr size_t end = 5000;

	std::mutex mutex;
	std::vector< std::pair< size_t, size_t > > chunks;

	pool.parallelFor(start, end, [&](size_t chunkStart, size_t chunkEnd) {
		const std::lock_guard< std::mutex > lock(mutex);

		chunks.emplace_back(chunkStart, chunkEnd);
	});

	ASSERT_FALSE(chunks.empty());

	std::sort(chunks.begin(), chunks.end());

	/* Chunks must tile [start, end): the first starts at start, the last ends at end, and
	 * each chunk begins exactly where the previous one ended (no gaps, no overlaps). */
	EXPECT_EQ(chunks.front().first, start);
	EXPECT_EQ(chunks.back().second, end);

	for ( size_t i = 0; i < chunks.size(); ++i )
	{
		EXPECT_LT(chunks[i].first, chunks[i].second) << "Empty chunk at position " << i;

		if ( i > 0 )
		{
			EXPECT_EQ(chunks[i].first, chunks[i - 1].second) << "Gap or overlap before chunk " << i;
		}
	}
}

TEST(ThreadPool, ParallelForRangeReduction)
{
	ThreadPool pool(4);
	constexpr size_t size = 100000;
	std::vector< size_t > data(size);

	for ( size_t i = 0; i < size; ++i )
	{
		data[i] = i;
	}

	/* Documented use case: a per-chunk local accumulator folded into a single atomic add. */
	std::atomic< size_t > total{0};

	pool.parallelFor(size_t{0}, size, [&](size_t chunkStart, size_t chunkEnd) {
		size_t local = 0;

		for ( size_t i = chunkStart; i < chunkEnd; ++i )
		{
			local += data[i];
		}

		total.fetch_add(local, std::memory_order_relaxed);
	});

	const size_t expected = size * (size - 1) / 2;

	EXPECT_EQ(total.load(), expected);
}

TEST(ThreadPool, ParallelForRangeWithOffset)
{
	ThreadPool pool(4);
	constexpr size_t start = 10;
	constexpr size_t end = 110;
	std::vector< int > data(end, -1);

	pool.parallelFor(start, end, [&data](size_t chunkStart, size_t chunkEnd) {
		for ( size_t i = chunkStart; i < chunkEnd; ++i )
		{
			data[i] = static_cast< int >(i);
		}
	});

	/* Values before start must be untouched. */
	for ( size_t i = 0; i < start; ++i )
	{
		EXPECT_EQ(data[i], -1);
	}

	/* Values in range must be set. */
	for ( size_t i = start; i < end; ++i )
	{
		EXPECT_EQ(data[i], static_cast< int >(i));
	}
}

TEST(ThreadPool, ParallelForRangeWithGrainSize)
{
	ThreadPool pool(4);
	constexpr size_t size = 1000;
	std::vector< std::atomic< int > > hits(size);

	for ( auto & hit : hits )
	{
		hit.store(0, std::memory_order_relaxed);
	}

	pool.parallelFor(size_t{0}, size, [&hits](size_t chunkStart, size_t chunkEnd) {
		for ( size_t i = chunkStart; i < chunkEnd; ++i )
		{
			hits[i].fetch_add(1, std::memory_order_relaxed);
		}
	}, 100);

	for ( size_t i = 0; i < size; ++i )
	{
		EXPECT_EQ(hits[i].load(), 1) << "Index " << i << " was not covered exactly once";
	}
}

TEST(ThreadPool, ParallelForRangeZeroGrainSize)
{
	ThreadPool pool(4);

	/* Same regression as ParallelForZeroGrainSize, on the range overload. */
	constexpr size_t size = 10;
	std::vector< std::atomic< int > > hits(size);

	for ( auto & hit : hits )
	{
		hit.store(0, std::memory_order_relaxed);
	}

	pool.parallelFor(size_t{0}, size, [&hits](size_t chunkStart, size_t chunkEnd) {
		for ( size_t i = chunkStart; i < chunkEnd; ++i )
		{
			hits[i].fetch_add(1, std::memory_order_relaxed);
		}
	}, 0);

	for ( size_t i = 0; i < size; ++i )
	{
		EXPECT_EQ(hits[i].load(), 1) << "Index " << i << " was not covered exactly once";
	}
}

TEST(ThreadPool, ParallelForRangeSingleThreadFallback)
{
	/* A single-thread pool must run the whole range as one body(start, end) call. */
	ThreadPool pool(1);
	constexpr size_t size = 100;
	std::vector< int > data(size, -1);
	std::atomic< size_t > chunkCount{0};
	std::atomic< size_t > seenStart{~size_t{0}};
	std::atomic< size_t > seenEnd{0};

	pool.parallelFor(size_t{0}, size, [&](size_t chunkStart, size_t chunkEnd) {
		chunkCount.fetch_add(1, std::memory_order_relaxed);
		seenStart.store(chunkStart, std::memory_order_relaxed);
		seenEnd.store(chunkEnd, std::memory_order_relaxed);

		for ( size_t i = chunkStart; i < chunkEnd; ++i )
		{
			data[i] = static_cast< int >(i);
		}
	});

	EXPECT_EQ(chunkCount.load(), 1U);
	EXPECT_EQ(seenStart.load(), 0U);
	EXPECT_EQ(seenEnd.load(), size);

	for ( size_t i = 0; i < size; ++i )
	{
		EXPECT_EQ(data[i], static_cast< int >(i));
	}
}

TEST(ThreadPool, ParallelForRangeSmallWorkloadFallback)
{
	/* When the range is no larger than the grain size, everything runs in a single chunk. */
	ThreadPool pool(4);
	std::atomic< size_t > chunkCount{0};
	std::atomic< size_t > seenStart{~size_t{0}};
	std::atomic< size_t > seenEnd{0};

	pool.parallelFor(size_t{0}, size_t{8}, [&](size_t chunkStart, size_t chunkEnd) {
		chunkCount.fetch_add(1, std::memory_order_relaxed);
		seenStart.store(chunkStart, std::memory_order_relaxed);
		seenEnd.store(chunkEnd, std::memory_order_relaxed);
	}, 100);

	EXPECT_EQ(chunkCount.load(), 1U);
	EXPECT_EQ(seenStart.load(), 0U);
	EXPECT_EQ(seenEnd.load(), 8U);
}

/* ----------------------------------------------------------------------------
 * Overload arity guard (compile-time contract).
 *
 * A body invocable with a single index_t selects the per-index overload; a body invocable
 * with two index_t selects the range overload. A body invocable with BOTH arities (e.g.
 * [](auto...){}) is ambiguous and is rejected by a guard overload via static_assert -- it
 * does NOT silently pick a model. This is a compile failure, not a runtime condition, so it
 * cannot be a TEST(); the snippet below is kept commented and was verified by hand to fail
 * with the guard's diagnostic:
 *
 *     ThreadPool pool(2);
 *     pool.parallelFor(size_t{0}, size_t{4}, [](auto...) {});  // static_assert fires
 *
 * Positive selection (single- and two-argument bodies) is exercised by the tests above.
 * ---------------------------------------------------------------------------- */

/* ============================================================================
 * wait and isIdle tests
 * ============================================================================ */

TEST(ThreadPool, WaitOnEmptyPool)
{
	ThreadPool pool(2);

	/* Wait on pool with no tasks should return immediately. */
	pool.wait();

	EXPECT_TRUE(pool.isIdle());
}

TEST(ThreadPool, WaitForTasks)
{
	ThreadPool pool(2);
	std::atomic< size_t > counter{0};

	for ( size_t i = 0; i < 50; ++i )
	{
		pool.enqueue([&counter] {
			std::this_thread::sleep_for(std::chrono::microseconds(100));
			counter.fetch_add(1, std::memory_order_relaxed);
		});
	}

	pool.wait();

	EXPECT_EQ(counter.load(), 50U);
	EXPECT_TRUE(pool.isIdle());
}

TEST(ThreadPool, IsIdleAfterWait)
{
	ThreadPool pool(4);

	pool.enqueue([] {
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	});

	EXPECT_FALSE(pool.isIdle());

	pool.wait();

	EXPECT_TRUE(pool.isIdle());
}

TEST(ThreadPool, IsIdleNeverTrueWhileTaskInFlight)
{
	/* Regression stress: the worker used to decrement the pending count BEFORE
	 * incrementing the busy count. isIdle() reads both atomics without the mutex,
	 * so it could observe "pending == 0 && busy == 0" while a task was about to
	 * execute. With the corrected order, isIdle() == true implies the task ran. */
	ThreadPool pool(2);
	constexpr size_t iterations = 2000;

	for ( size_t iteration = 0; iteration < iterations; ++iteration )
	{
		std::atomic< bool > done{false};

		ASSERT_TRUE(pool.enqueue([&done] {
			done.store(true, std::memory_order_release);
		}));

		while ( true )
		{
			/* Order matters: read isIdle() first, then the flag. The flag only goes
			 * false -> true, so "idle && !done" cannot be a stale false positive. */
			const bool idle = pool.isIdle();
			const bool finished = done.load(std::memory_order_acquire);

			if ( idle )
			{
				EXPECT_TRUE(finished) << "isIdle() returned true while the enqueued task had not run (iteration " << iteration << ")";

				break;
			}

			if ( finished )
			{
				break;
			}

			std::this_thread::yield();
		}

		pool.wait();
	}
}

TEST(ThreadPool, PendingTasksCount)
{
	ThreadPool pool(1);
	std::atomic< bool > blockTask{true};
	std::atomic< bool > taskStarted{false};

	/* Enqueue a blocking task. */
	pool.enqueue([&blockTask, &taskStarted] {
		taskStarted = true;
		while ( blockTask.load(std::memory_order_acquire) )
		{
			std::this_thread::yield();
		}
	});

	/* Wait for the blocking task to start. */
	while ( !taskStarted.load(std::memory_order_acquire) )
	{
		std::this_thread::yield();
	}

	/* Enqueue more tasks. */
	for ( int i = 0; i < 5; ++i )
	{
		pool.enqueue([] {});
	}

	/* There should be pending tasks. */
	EXPECT_GT(pool.pendingTasks(), 0U);

	/* Release the blocking task. */
	blockTask.store(false, std::memory_order_release);

	pool.wait();

	EXPECT_EQ(pool.pendingTasks(), 0U);
}

TEST(ThreadPool, BusyWorkersCount)
{
	ThreadPool pool(4);

	/* Simple test: verify busyWorkers starts at 0. */
	EXPECT_EQ(pool.busyWorkers(), 0U);

	/* Enqueue tasks and verify workers become busy then idle. */
	std::atomic< size_t > counter{0};
	for ( size_t i = 0; i < 100; ++i )
	{
		pool.enqueue([&counter] {
			counter.fetch_add(1, std::memory_order_relaxed);
		});
	}

	pool.wait();

	/* After wait, all workers should be idle. */
	EXPECT_EQ(pool.busyWorkers(), 0U);
	EXPECT_EQ(counter.load(), 100U);
}

/* ============================================================================
 * Thread safety tests
 * ============================================================================ */

TEST(ThreadPool, TaskCapturesReleasedBeforeWaitReturns)
{
	/* Regression stress: worker() used to destroy the executed Task only after
	 * signaling completion, so wait() could return while a task's captures were
	 * still alive on the worker thread. The task is now destroyed BEFORE the busy
	 * count drops, so an idle report guarantees the captures are released. */
	ThreadPool pool(2);
	constexpr size_t iterations = 500;

	for ( size_t iteration = 0; iteration < iterations; ++iteration )
	{
		auto resource = std::make_shared< std::atomic< int > >(0);

		ASSERT_TRUE(pool.enqueue([resource] {
			resource->fetch_add(1, std::memory_order_relaxed);
		}));

		pool.wait();

		EXPECT_EQ(resource.use_count(), 1) << "A worker still held the capture after wait() (iteration " << iteration << ")";
		EXPECT_EQ(resource->load(), 1);
	}
}

TEST(ThreadPool, ConcurrentEnqueue)
{
	ThreadPool pool(4);
	constexpr size_t tasksPerThread = 100;
	constexpr size_t numEnqueueThreads = 4;
	std::atomic< size_t > totalExecuted{0};

	std::vector< std::thread > enqueuers;

	for ( size_t t = 0; t < numEnqueueThreads; ++t )
	{
		enqueuers.emplace_back([&pool, &totalExecuted] {
			for ( size_t i = 0; i < tasksPerThread; ++i )
			{
				pool.enqueue([&totalExecuted] {
					totalExecuted.fetch_add(1, std::memory_order_relaxed);
				});
			}
		});
	}

	for ( auto & thread : enqueuers )
	{
		thread.join();
	}

	pool.wait();

	EXPECT_EQ(totalExecuted.load(), tasksPerThread * numEnqueueThreads);
}

#ifdef __cpp_exceptions
TEST(ThreadPool, ConcurrentEnqueueWithResult)
{
	ThreadPool pool(4);
	constexpr size_t tasksPerThread = 50;
	constexpr size_t numEnqueueThreads = 4;

	std::vector< std::thread > enqueuers;
	std::vector< std::vector< std::future< size_t > > > allFutures(numEnqueueThreads);

	for ( size_t t = 0; t < numEnqueueThreads; ++t )
	{
		enqueuers.emplace_back([&pool, &allFutures, t] {
			for ( size_t i = 0; i < tasksPerThread; ++i )
			{
				allFutures[t].push_back(pool.enqueueWithResult([t, i] {
					return t * 1000 + i;
				}));
			}
		});
	}

	for ( auto & thread : enqueuers )
	{
		thread.join();
	}

	/* Verify all results. */
	for ( size_t threadIndex = 0; threadIndex < numEnqueueThreads; ++threadIndex )
	{
		for ( size_t taskIndex = 0; taskIndex < tasksPerThread; ++taskIndex )
		{
			EXPECT_EQ(allFutures[threadIndex][taskIndex].get(), threadIndex * 1000 + taskIndex);
		}
	}
}
#endif

TEST(ThreadPool, StressTest)
{
	constexpr size_t totalTasks = 10000;

	ThreadPool pool(8);

	std::atomic< size_t > counter{0};

	for ( size_t taskIndex = 0; taskIndex < totalTasks; ++taskIndex )
	{
		pool.enqueue([&counter] {
			counter.fetch_add(1, std::memory_order_relaxed);
		});
	}

	pool.wait();

	EXPECT_EQ(counter.load(), totalTasks);
}

TEST(ThreadPool, VaryingWorkloads)
{
	/* Test that unbalanced workloads complete correctly. */
	ThreadPool pool(4);
	constexpr size_t taskCount = 100;
	std::atomic< size_t > counter{0};

	/* Enqueue tasks with varying execution times. */
	for ( size_t i = 0; i < taskCount; ++i )
	{
		pool.enqueue([&counter, i] {
			/* Simulate varying workloads. */
			if ( i % 10 == 0 )
			{
				std::this_thread::sleep_for(std::chrono::microseconds(100));
			}
			counter.fetch_add(1, std::memory_order_relaxed);
		});
	}

	pool.wait();

	EXPECT_EQ(counter.load(), taskCount);
}

/* ============================================================================
 * Edge case tests
 * ============================================================================ */

TEST(ThreadPool, DestructorWaitsForTasks)
{
	std::atomic< size_t > counter{0};

	{
		ThreadPool pool(2);

		for ( size_t i = 0; i < 50; ++i )
		{
			pool.enqueue([&counter] {
				std::this_thread::sleep_for(std::chrono::microseconds(100));
				counter.fetch_add(1, std::memory_order_relaxed);
			});
		}

		/* Pool destructor should wait for all tasks. */
	}

	EXPECT_EQ(counter.load(), 50U);
}

TEST(ThreadPool, RapidEnqueueDequeue)
{
	ThreadPool pool(4);
	std::atomic< size_t > counter{0};

	/* Enqueue all tasks first, then wait once at the end. */
	for ( int round = 0; round < 10; ++round )
	{
		for ( size_t i = 0; i < 100; ++i )
		{
			pool.enqueue([&counter] {
				counter.fetch_add(1, std::memory_order_relaxed);
			});
		}
	}

	pool.wait();

	EXPECT_EQ(counter.load(), 1000U);
}

TEST(ThreadPool, LargeCaptureTask)
{
	ThreadPool pool(2);
	std::array< int, 1000 > largeData{};
	std::iota(largeData.begin(), largeData.end(), 0);
	std::atomic< int > result{0};

	pool.enqueue([largeData, &result] {
		int sum = 0;
		for ( int val : largeData )
		{
			sum += val;
		}
		result.store(sum, std::memory_order_relaxed);
	});

	pool.wait();

	/* Sum of 0 to 999 = 999 * 1000 / 2 = 499500. */
	EXPECT_EQ(result.load(), 499500);
}

TEST(ThreadPool, MoveOnlyCaptureInEnqueue)
{
	ThreadPool pool(2);
	auto ptr = std::make_unique< int >(42);
	std::atomic< int > result{0};

	pool.enqueue([p = std::move(ptr), &result] {
		result.store(*p, std::memory_order_relaxed);
	});

	pool.wait();

	EXPECT_EQ(result.load(), 42);
}

TEST(ThreadPool, ParallelPixmapDrawing)
{
	ThreadPool pool;

	/* Reduced from a pure 4K / 50k-op / 100-iter wall-clock benchmark (~37s) to a lighter
	 * workload with TWO guarantees:
	 *  - CORRECTNESS (hard, deterministic): every iteration draws the same operations onto a
	 *    fresh image, so each parallel result must equal the sequential reference exactly.
	 *    This proves parallelFor runs every unit of work correctly and race-free.
	 *  - SPEEDUP (soft, the original intent): asserted only with enough hardware threads, with
	 *    a conservative margin below the real ratio so measurement noise cannot make it flaky.
	 * Correctness runs everywhere (useful even on a single core); only the speedup is gated. */
	constexpr uint32_t imageWidth = 1920;
	constexpr uint32_t imageHeight = 1080;
	constexpr size_t operationCount = 15000;
	constexpr size_t iterationCount = 64;
	/* The floor (owner decision 2026-12-19, was 1.5): a serialized pool stays at about 1.0, while a 4-core machine with a
	 * narrow memory bandwidth reaches only 1.16 to 1.29 (Raspberry Pi 5, the test alone, two states of one binary) and
	 * failed the 1.5 at random. 1.10 keeps a margin over the slower state. */
	constexpr double minSpeedup = 1.10;

	/* Seed for reproducible random generation. */
	std::mt19937 rng{42}; // NOLINT(cert-msc32-c, cert-msc51-cpp)
	std::uniform_int_distribution< int32_t > distX{0, static_cast< int32_t >(imageWidth - 1)};
	std::uniform_int_distribution< int32_t > distY{0, static_cast< int32_t >(imageHeight - 1)};
	std::uniform_int_distribution< int32_t > distRadius{5, 100};
	std::uniform_real_distribution< float > distColor{0.0F, 1.0F};
	std::uniform_int_distribution< int > distOperation{0, 2}; /* 0: segment, 1: circle, 2: square */

	struct DrawOperation
	{
		int type{0};
		int32_t x1{0};
		int32_t y1{0};
		int32_t x2{0};
		int32_t y2{0};
		int32_t radius{0};
		Color< float > color;
	};

	std::vector< DrawOperation > operations;
	operations.reserve(operationCount);

	for ( size_t operationIndex = 0; operationIndex < operationCount; ++operationIndex )
	{
		DrawOperation op{};
		op.type = distOperation(rng);
		op.x1 = distX(rng);
		op.y1 = distY(rng);
		op.x2 = distX(rng);
		op.y2 = distY(rng);
		op.radius = distRadius(rng);
		op.color = Color< float >{distColor(rng), distColor(rng), distColor(rng), 1.0F};

		operations.push_back(op);
	}

	auto executeOperations = [&operations] (Processor< uint8_t > & processor)
	{
		for ( const auto & op : operations )
		{
			switch ( op.type )
			{
				case 0 : /* Segment */
					processor.drawSegment(Vector< 2, int32_t >{op.x1, op.y1}, Vector< 2, int32_t >{op.x2, op.y2}, op.color);
					break;

				case 1 : /* Circle */
					processor.drawCircle(Vector< 2, int32_t >{op.x1, op.y1}, op.radius, op.color);
					break;

				case 2 : /* Square */
					processor.drawSquare(Space2D::AARectangle< int32_t >{op.x1, op.y1, std::abs(op.x2 - op.x1) + 1, std::abs(op.y2 - op.y1) + 1}, op.color);
					break;

				default :
					break;
			}
		}
	};

	/* Deterministic reference image (one sequential draw). Read-only afterwards. */
	Pixmap< uint8_t > reference{imageWidth, imageHeight};
	{
		Processor< uint8_t > processor{reference};
		executeOperations(processor);
	}
	const std::vector< uint8_t > & referenceData = reference.data();

	/* Sequential timing baseline. */
	std::chrono::microseconds sequentialDuration{};
	{
		const auto start = std::chrono::steady_clock::now();

		for ( size_t iteration = 0; iteration < iterationCount; ++iteration )
		{
			Pixmap< uint8_t > image{imageWidth, imageHeight};
			Processor< uint8_t > processor{image};

			executeOperations(processor);
		}

		sequentialDuration = std::chrono::duration_cast< std::chrono::microseconds >(std::chrono::steady_clock::now() - start);
	}

	/* Parallel execution. Each iteration writes its own slot in `differs` (no data race);
	 * `referenceData` is only read concurrently. */
	std::vector< char > differs(iterationCount, 0);
	std::chrono::microseconds parallelDuration{};
	{
		const auto start = std::chrono::steady_clock::now();

		pool.parallelFor(size_t{0}, iterationCount, [&] (size_t index) {
			Pixmap< uint8_t > image{imageWidth, imageHeight};
			Processor< uint8_t > processor{image};

			executeOperations(processor);

			differs[index] = image.data() == referenceData ? char{0} : char{1};
		});

		parallelDuration = std::chrono::duration_cast< std::chrono::microseconds >(std::chrono::steady_clock::now() - start);
	}

	/* CORRECTNESS (hard): every parallel iteration matches the sequential reference. */
	const auto mismatchCount = std::count(differs.begin(), differs.end(), char{1});
	EXPECT_EQ(mismatchCount, 0) << mismatchCount << " parallel iteration(s) produced a pixmap differing from the sequential reference.";

	/* SPEEDUP (soft, informational + asserted with a margin only on enough threads). */
	const auto sequentialMs = static_cast< double >(sequentialDuration.count()) / 1000.0;
	const auto parallelMs = static_cast< double >(parallelDuration.count()) / 1000.0;
	const auto speedup = parallelMs > 0.0 ? sequentialMs / parallelMs : 0.0;

	/* NOTE: A measurement goes to the test report (--gtest_output=xml), never to the terminal (2026-11-09). */
	RecordProperty("sequentialMs", (std::stringstream{} << sequentialMs).str());
	RecordProperty("parallelMs", (std::stringstream{} << parallelMs << " (" << pool.threadCount() << " threads)").str());
	RecordProperty("speedup", (std::stringstream{} << speedup).str());
	RecordProperty("threadCount", (std::stringstream{} << pool.threadCount()).str());

	/* Asserted only above the serialized case (see minSpeedup): the measured ratio itself goes to the report above. */
	if ( pool.threadCount() >= 4 )
	{
		EXPECT_GT(speedup, minSpeedup) << "Parallel run did not reach the expected speedup (" << minSpeedup << "x) with " << pool.threadCount() << " threads.";
	}
	else
	{
		RecordProperty("speedupNotAsserted", (std::stringstream{} << "only " << pool.threadCount() << " worker thread(s)").str());
	}
}

/* A worker the system refuses to start (Base::Thread, owner policy 2026-10-07) is left out; with none, the pool runs
 * every task on the calling thread instead of queueing it for nobody. */
TEST(ThreadPool, runsOnTheCallingThreadWhenNoWorkerCouldStart)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	EmEn::Base::Thread::failNextStartsForTesting(64);

	EmEn::Base::ThreadPool pool{4};

	EmEn::Base::Thread::failNextStartsForTesting(0);

	EXPECT_EQ(pool.threadCount(), 0U);

	const auto caller = std::this_thread::get_id();
	std::atomic_bool ranHere{false};

	ASSERT_TRUE(pool.enqueue([&ranHere, caller] { ranHere = (std::this_thread::get_id() == caller); }));

	/* Already done when enqueue() returns. */
	EXPECT_TRUE(ranHere.load());

	std::vector< std::function< void () > > batch;
	std::atomic_int batchRuns{0};

	batch.reserve(3);

	for ( int index = 0; index < 3; ++index )
	{
		batch.emplace_back([&batchRuns] { ++batchRuns; });
	}

	EXPECT_EQ(pool.enqueueBatch(batch.begin(), batch.end()), 3U);
	EXPECT_EQ(batchRuns.load(), 3);

	pool.wait();

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Thread"), 4U);
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "ThreadPool"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 5U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(ThreadPool, keepsTheWorkersThatStarted)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	EmEn::Base::Thread::failNextStartsForTesting(1);

	EmEn::Base::ThreadPool pool{3};

	EmEn::Base::Thread::failNextStartsForTesting(0);

	EXPECT_EQ(pool.threadCount(), 2U);

	std::atomic_int runs{0};

	for ( int index = 0; index < 16; ++index )
	{
		ASSERT_TRUE(pool.enqueue([&runs] { ++runs; }));
	}

	pool.wait();

	EXPECT_EQ(runs.load(), 16);

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Thread"), 1U);
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "ThreadPool"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 2U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* ===== TaskHandle / ThreadPool::submit() — Ave Robustus II, decision D1 (2026-10-08) ===== */

namespace
{
	/** @brief Spins (bounded) until a flag is raised; returns whether it was. */
	bool
	waitForFlag (const std::atomic_bool & flag, std::chrono::milliseconds limit = std::chrono::milliseconds{5000})
	{
		const auto deadline = std::chrono::steady_clock::now() + limit;

		while ( !flag.load() )
		{
			if ( std::chrono::steady_clock::now() > deadline )
			{
				return false;
			}

			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}

		return true;
	}

	/** @brief The contract fault of a limited waitForAll() on a pool worker: aborts the process. */
	void
	waitForALimitedTimeFromAWorker ()
	{
		EmEn::Base::Testing::useDefaultSinkInDeathTest();
		ThreadPool pool{2};
		TaskGroup group;

		const auto outer = pool.submit([&group] (const std::stop_token &) {
			static_cast< void >(group.waitForAll(std::chrono::milliseconds{1}));
		});

		/* The task aborts the process; this sleep is never reached to its end. */
		std::this_thread::sleep_for(std::chrono::seconds{10});
	}

	/** @brief Submits the same task several times to a group; false as soon as one is refused. */
	template< typename task_t >
	[[nodiscard]]
	bool
	submitSeveral (ThreadPool & pool, TaskGroup & group, int count, const task_t & task)
	{
		for ( int index = 0; index < count; ++index )
		{
			if ( !pool.submit(group, task) )
			{
				return false;
			}
		}

		return true;
	}
}

TEST(ThreadPoolTaskHandle, SubmitRunsAndWaitReturnsAfterTheTask)
{
	ThreadPool pool{2};
	std::atomic_int value{0};

	auto handle = pool.submit([&value] (const std::stop_token &) {
		std::this_thread::sleep_for(std::chrono::milliseconds{20});
		value = 42;
	});

	ASSERT_TRUE(handle.valid());

	handle.wait();

	EXPECT_TRUE(handle.finished());
	EXPECT_EQ(value.load(), 42);
}

TEST(ThreadPoolTaskHandle, DestructorStopsAndWaits)
{
	ThreadPool pool{2};
	std::atomic_bool started{false};
	std::atomic_bool sawStop{false};
	std::atomic_bool returned{false};

	{
		auto handle = pool.submit([&] (const std::stop_token & stopToken) {
			started = true;

			/* Bounded: 10 s at most, far longer than the test waits. */
			for ( int step = 0; step < 10000 && !stopToken.stop_requested(); ++step )
			{
				std::this_thread::sleep_for(std::chrono::milliseconds{1});
			}

			sawStop = stopToken.stop_requested();
			returned = true;
		});

		ASSERT_TRUE(waitForFlag(started));

		/* The handle goes out of scope here: stop requested, then waited for. */
	}

	EXPECT_TRUE(returned.load());
	EXPECT_TRUE(sawStop.load());
}

TEST(ThreadPoolTaskHandle, WaitsOnlyForItsOwnTask)
{
	ThreadPool pool{2};
	std::atomic_bool releaseBlocker{false};
	std::atomic_bool blockerStarted{false};

	auto blocker = pool.submit([&] (const std::stop_token &) {
		blockerStarted = true;

		/* Ignores the stop on purpose: only the flag releases it (bounded). */
		for ( int step = 0; step < 10000 && !releaseBlocker.load(); ++step )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}
	});

	ASSERT_TRUE(waitForFlag(blockerStarted));

	std::atomic_bool quickDone{false};

	auto quick = pool.submit([&quickDone] (const std::stop_token &) {
		quickDone = true;
	});

	quick.wait();

	EXPECT_TRUE(quickDone.load());
	EXPECT_FALSE(blocker.finished());

	releaseBlocker = true;
	blocker.wait();

	EXPECT_TRUE(blocker.finished());
}

/* Owner decision 2026-10-15: a task stopped before it starts never runs, and wait() does not wait for the queue. */
TEST(ThreadPoolTaskHandle, TaskStoppedBeforeStartNeverRuns)
{
	ThreadPool pool{1};
	std::atomic_bool releaseBlocker{false};
	std::atomic_bool blockerStarted{false};

	auto blocker = pool.submit([&] (const std::stop_token &) {
		blockerStarted = true;

		for ( int step = 0; step < 10000 && !releaseBlocker.load(); ++step )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}
	});

	ASSERT_TRUE(waitForFlag(blockerStarted));

	std::atomic_bool ran{false};

	auto queued = pool.submit([&ran] (const std::stop_token &) {
		ran = true;
	});

	/* The only worker is busy: the second task has not started yet. wait() returns at once, the worker still blocked. */
	queued.requestStop();
	queued.wait();

	EXPECT_TRUE(queued.finished());
	EXPECT_FALSE(blocker.finished());

	releaseBlocker = true;
	blocker.wait();
	pool.wait();

	EXPECT_FALSE(ran.load());
}

/* The deadlock this contract removes: a task destroys (stops and waits for) a handle whose task is queued behind it on
 * a pool whose only worker it occupies. Before 2026-10-15 the wait never returned. */
TEST(ThreadPoolTaskHandle, DestroyingAQueuedHandleFromTheOnlyWorkerDoesNotDeadlock)
{
	ThreadPool pool{1};
	std::atomic_bool queuedRan{false};
	std::atomic_bool outerReturned{false};

	auto outer = pool.submit([&] (const std::stop_token &) {
		{
			auto queued = pool.submit([&queuedRan] (const std::stop_token &) {
				queuedRan = true;
			});

			/* Destroyed here, from the only worker, with its task still queued behind this one. */
		}

		outerReturned = true;
	});

	ASSERT_TRUE(waitForFlag(outerReturned));

	outer.wait();
	pool.wait();

	EXPECT_FALSE(queuedRan.load());
}

TEST(ThreadPoolTaskHandle, MoveTransfersAndAssignmentStopsThePrevious)
{
	ThreadPool pool{2};
	std::atomic_bool firstReturned{false};
	std::atomic_bool firstStarted{false};

	auto handle = pool.submit([&] (const std::stop_token & stopToken) {
		firstStarted = true;

		for ( int step = 0; step < 10000 && !stopToken.stop_requested(); ++step )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}

		firstReturned = true;
	});

	ASSERT_TRUE(waitForFlag(firstStarted));

	TaskHandle moved{std::move(handle)};

	EXPECT_TRUE(moved.valid());

	/* Assigning a new task stops and waits for the one held before. */
	moved = pool.submit([] (const std::stop_token &) {});

	EXPECT_TRUE(firstReturned.load());

	moved.wait();
}

TEST(ThreadPoolTaskHandle, CallableIsDestroyedBeforeWaitReturns)
{
	ThreadPool pool{2};
	auto capture = std::make_shared< int >(7);
	const std::weak_ptr< int > observer = capture;

	auto handle = pool.submit([owned = std::move(capture)] (const std::stop_token &) {
		static_cast< void >(owned);
	});

	handle.wait();

	/* The task's captures are gone when wait() returns: the owner may destroy what they pointed to. */
	EXPECT_TRUE(observer.expired());
}

/* Owner decision D2 (2026-10-08): a task waiting for (or destroying) its own handle would never return — a contract
 * fault, aborted in every build. */
TEST(ThreadPoolTaskHandleDeathTest, TaskWaitingForItsOwnHandleAborts)
{
	EXPECT_DEATH({
		EmEn::Base::Testing::useDefaultSinkInDeathTest();
		ThreadPool pool{2};
		auto holder = std::make_shared< TaskHandle >();
		std::atomic_bool handleStored{false};

		*holder = pool.submit([holder, &handleStored] (const std::stop_token &) {
			if ( waitForFlag(handleStored) )
			{
				holder->wait();
			}
		});

		handleStored = true;

		/* The task aborts the process; this sleep is never reached to its end. */
		std::this_thread::sleep_for(std::chrono::seconds{10});
	}, "its own handle");
}

TEST(ThreadPoolTaskHandle, EmptyHandleIsHarmless)
{
	TaskHandle empty;

	EXPECT_FALSE(empty.valid());
	EXPECT_TRUE(empty.finished());

	empty.requestStop();
	empty.wait();
	empty.reset();
}

TEST(ThreadPoolTaskGroup, SubmitRunsEveryTaskAndWaitReturnsAfterAll)
{
	ThreadPool pool{4};
	TaskGroup group;
	std::atomic_int count{0};

	for ( int index = 0; index < 64; ++index )
	{
		ASSERT_TRUE(pool.submit(group, [&count] (const std::stop_token &) {
			std::this_thread::sleep_for(std::chrono::microseconds{200});
			++count;
		}));
	}

	group.wait();

	EXPECT_EQ(count.load(), 64);
	EXPECT_EQ(group.pendingCount(), 0U);
	EXPECT_FALSE(group.stopRequested());
}

TEST(ThreadPoolTaskGroup, DestructorStopsAndWaitsForEveryTask)
{
	ThreadPool pool{4};
	std::atomic_int started{0};
	std::atomic_int sawStop{0};
	std::atomic_int returned{0};

	{
		TaskGroup group;

		for ( int index = 0; index < 3; ++index )
		{
			ASSERT_TRUE(pool.submit(group, [&] (const std::stop_token & stopToken) {
				++started;

				/* Bounded: 10 s at most, far longer than the test waits. */
				for ( int step = 0; step < 10000 && !stopToken.stop_requested(); ++step )
				{
					std::this_thread::sleep_for(std::chrono::milliseconds{1});
				}

				if ( stopToken.stop_requested() )
				{
					++sawStop;
				}

				++returned;
			}));
		}

		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{5};

		while ( started.load() < 3 && std::chrono::steady_clock::now() < deadline )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}

		ASSERT_EQ(started.load(), 3);

		/* The group goes out of scope here: stop requested, then every task waited for. */
	}

	EXPECT_EQ(returned.load(), 3);
	EXPECT_EQ(sawStop.load(), 3);
}

TEST(ThreadPoolTaskGroup, QueuedTasksNeverRunAfterAStop)
{
	ThreadPool pool{1};
	std::atomic_bool releaseBlocker{false};
	std::atomic_bool blockerStarted{false};

	auto blocker = pool.submit([&] (const std::stop_token &) {
		blockerStarted = true;

		for ( int step = 0; step < 10000 && !releaseBlocker.load(); ++step )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}
	});

	ASSERT_TRUE(waitForFlag(blockerStarted));

	TaskGroup group;
	std::atomic_int ran{0};

	for ( int index = 0; index < 8; ++index )
	{
		ASSERT_TRUE(pool.submit(group, [&ran] (const std::stop_token &) {
			++ran;
		}));
	}

	/* The only worker is busy: no task of the group has started yet. After the stop, wait() returns at once. */
	EXPECT_EQ(group.pendingCount(), 8U);

	group.requestStop();
	group.wait();

	EXPECT_FALSE(blocker.finished());

	releaseBlocker = true;
	blocker.wait();
	pool.wait();

	/* The workers dequeued and discarded them. */
	EXPECT_EQ(ran.load(), 0);
	EXPECT_EQ(group.pendingCount(), 0U);
}

TEST(ThreadPoolTaskGroup, DestroyingAGroupWithQueuedTasksFromTheOnlyWorkerDoesNotDeadlock)
{
	ThreadPool pool{1};
	std::atomic_int queuedRan{0};
	std::atomic_bool outerReturned{false};

	auto outer = pool.submit([&] (const std::stop_token &) {
		{
			TaskGroup group;

			for ( int index = 0; index < 4; ++index )
			{
				static_cast< void >(pool.submit(group, [&queuedRan] (const std::stop_token &) {
					++queuedRan;
				}));
			}

			/* Destroyed here, from the only worker, its tasks queued behind this one. */
		}

		outerReturned = true;
	});

	ASSERT_TRUE(waitForFlag(outerReturned));

	outer.wait();
	pool.wait();

	EXPECT_EQ(queuedRan.load(), 0);
}

TEST(ThreadPoolTaskGroup, AStopDuringAPlainWaitReleasesItFromTheQueue)
{
	ThreadPool pool{1};
	std::atomic_bool releaseBlocker{false};
	std::atomic_bool blockerStarted{false};
	TaskGroup group;

	ASSERT_TRUE(pool.submit(group, [&] (const std::stop_token & stopToken) {
		blockerStarted = true;

		for ( int step = 0; step < 10000 && !releaseBlocker.load() && !stopToken.stop_requested(); ++step )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}
	}));

	ASSERT_TRUE(waitForFlag(blockerStarted));

	std::atomic_int ran{0};

	ASSERT_TRUE(pool.submit(group, [&ran] (const std::stop_token &) {
		++ran;
	}));

	std::atomic_bool waitReturned{false};
	Thread waiter;

	ASSERT_TRUE(waiter.start([&group, &waitReturned] {
		/* A plain wait: the running task and the queued one. */
		group.wait();
		waitReturned = true;
	}));

	std::this_thread::sleep_for(std::chrono::milliseconds{20});

	EXPECT_FALSE(waitReturned.load());

	/* The stop ends the running task; the waiter then stops waiting for the queued one. */
	group.requestStop();

	EXPECT_TRUE(waitForFlag(waitReturned));

	waiter.join();
	pool.wait();

	EXPECT_EQ(ran.load(), 0);
}

TEST(ThreadPoolTaskGroup, StoppedGroupRefusesNewTasks)
{
	ThreadPool pool{2};
	TaskGroup group;
	auto capture = std::make_shared< int >(7);
	const std::weak_ptr< int > observer = capture;
	std::atomic_bool ran{false};

	group.requestStop();

	EXPECT_TRUE(group.stopRequested());
	EXPECT_FALSE(pool.submit(group, [&ran, owned = std::move(capture)] (const std::stop_token &) {
		static_cast< void >(owned);
		ran = true;
	}));

	group.wait();
	pool.wait();

	/* A refused task never runs, and its captures are already gone. */
	EXPECT_FALSE(ran.load());
	EXPECT_TRUE(observer.expired());
	EXPECT_EQ(group.pendingCount(), 0U);
}

TEST(ThreadPoolTaskGroup, CallablesAreDestroyedBeforeWaitReturns)
{
	ThreadPool pool{2};
	TaskGroup group;
	std::vector< std::weak_ptr< int > > observers;

	for ( int index = 0; index < 8; ++index )
	{
		auto capture = std::make_shared< int >(index);

		observers.emplace_back(capture);

		ASSERT_TRUE(pool.submit(group, [owned = std::move(capture)] (const std::stop_token &) {
			static_cast< void >(owned);
		}));
	}

	group.wait();

	/* Every task's captures are gone when wait() returns: the owner may destroy what they pointed to. */
	for ( const auto & observer : observers )
	{
		EXPECT_TRUE(observer.expired());
	}
}

TEST(ThreadPoolTaskGroup, WaitsOnlyForItsOwnTasks)
{
	ThreadPool pool{2};
	std::atomic_bool releaseBlocker{false};
	std::atomic_bool blockerStarted{false};
	TaskGroup other;

	ASSERT_TRUE(pool.submit(other, [&] (const std::stop_token &) {
		blockerStarted = true;

		/* Ignores the stop on purpose: only the flag releases it (bounded). */
		for ( int step = 0; step < 10000 && !releaseBlocker.load(); ++step )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}
	}));

	ASSERT_TRUE(waitForFlag(blockerStarted));

	{
		TaskGroup mine;
		std::atomic_bool quickDone{false};

		ASSERT_TRUE(pool.submit(mine, [&quickDone] (const std::stop_token &) {
			quickDone = true;
		}));

		mine.wait();

		EXPECT_TRUE(quickDone.load());
	}

	EXPECT_EQ(other.pendingCount(), 1U);

	releaseBlocker = true;
	other.wait();

	EXPECT_EQ(other.pendingCount(), 0U);
}

TEST(ThreadPoolTaskGroup, ConcurrentSubmittersAndAStop)
{
	ThreadPool pool{4};
	std::atomic_int ran{0};
	std::atomic_int accepted{0};

	{
		TaskGroup group;
		std::vector< std::thread > submitters;

		submitters.reserve(4);

		for ( int thread = 0; thread < 4; ++thread )
		{
			submitters.emplace_back([&] {
				for ( int index = 0; index < 500; ++index )
				{
					if ( pool.submit(group, [&ran] (const std::stop_token & stopToken) {
						if ( !stopToken.stop_requested() )
						{
							++ran;
						}
					}) )
					{
						++accepted;
					}
				}
			});
		}

		std::this_thread::sleep_for(std::chrono::milliseconds{2});

		/* A stop in the middle of the submissions: the later ones are refused, the admitted ones all finish. */
		group.requestStop();

		for ( auto & submitter : submitters )
		{
			submitter.join();
		}

		/* After a stop, wait() does not wait for the discarded queue: waitForAll() does. */
		group.waitForAll();

		EXPECT_EQ(group.pendingCount(), 0U);
	}

	EXPECT_LE(ran.load(), accepted.load());
	EXPECT_LE(accepted.load(), 2000);
}

/* Owner decision D2 (2026-10-08): a task waiting for (or destroying) its own group would never return — a contract
 * fault, aborted in every build. */
TEST(ThreadPoolTaskGroupDeathTest, TaskWaitingForItsOwnGroupAborts)
{
	EXPECT_DEATH({
		EmEn::Base::Testing::useDefaultSinkInDeathTest();
		ThreadPool pool{2};
		TaskGroup group;

		static_cast< void >(pool.submit(group, [&group] (const std::stop_token &) {
			group.wait();
		}));

		/* The task aborts the process; this sleep is never reached to its end. */
		std::this_thread::sleep_for(std::chrono::seconds{10});
	}, "its own group");
}

TEST(ThreadPoolTaskGroup, WaitForAllReturnsOnceTheDiscardedTasksAreDestroyed)
{
	ThreadPool pool{1};
	std::atomic_bool releaseBlocker{false};
	std::atomic_bool blockerStarted{false};

	auto blocker = pool.submit([&] (const std::stop_token &) {
		blockerStarted = true;

		for ( int step = 0; step < 10000 && !releaseBlocker.load(); ++step )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}
	});

	ASSERT_TRUE(waitForFlag(blockerStarted));

	/* A "never ran" guard: its destructor reports when the discarded task is gone. */
	struct DiscardProbe final
	{
		explicit DiscardProbe (std::atomic_int & counter) noexcept : m_counter{&counter} {}
		DiscardProbe (const DiscardProbe & copy) noexcept = default;
		DiscardProbe & operator= (const DiscardProbe & copy) noexcept = default;
		DiscardProbe (DiscardProbe && other) noexcept : m_counter{std::exchange(other.m_counter, nullptr)} {}
		DiscardProbe & operator= (DiscardProbe && other) noexcept = delete;
		~DiscardProbe () { if ( m_counter != nullptr ) { ++(*m_counter); } }
		std::atomic_int * m_counter;
	};

	TaskGroup group;
	std::atomic_int destroyed{0};
	std::atomic_int ran{0};

	for ( int index = 0; index < 4; ++index )
	{
		ASSERT_TRUE(pool.submit(group, [&ran, probe = DiscardProbe{destroyed}] (const std::stop_token &) {
			static_cast< void >(probe);
			++ran;
		}));
	}

	group.requestStop();

	/* The stop removed the queued tasks from the queue and destroyed them HERE, the worker still busy (2026-10-15). */
	EXPECT_EQ(destroyed.load(), 4);
	EXPECT_EQ(group.pendingCount(), 0U);

	Thread releaser;

	ASSERT_TRUE(releaser.start([&releaseBlocker] {
		std::this_thread::sleep_for(std::chrono::milliseconds{20});
		releaseBlocker = true;
	}));

	group.waitForAll();

	EXPECT_EQ(destroyed.load(), 4);
	EXPECT_EQ(ran.load(), 0);
	EXPECT_EQ(group.pendingCount(), 0U);

	releaser.join();
	blocker.wait();
}

/* 2026-12-24: the grace of an owner shutting down — its tasks, queued ones included, get a limited time to finish. */
TEST(ThreadPoolTaskGroup, ALimitedWaitForAllGivesUpAndStopsNothing)
{
	ThreadPool pool{1};
	std::atomic_bool releaseBlocker{false};
	std::atomic_int ran{0};

	TaskGroup group;

	/* The first holds the only worker, the second is queued behind it. */
	ASSERT_TRUE(submitSeveral(pool, group, 2, [&] (const std::stop_token &) {
		static_cast< void >(waitForFlag(releaseBlocker));

		++ran;
	}));

	const auto begin = std::chrono::steady_clock::now();

	EXPECT_FALSE(group.waitForAll(std::chrono::milliseconds{50}));
	EXPECT_GE(std::chrono::steady_clock::now() - begin, std::chrono::milliseconds{50});
	EXPECT_EQ(group.pendingCount(), 2U);
	EXPECT_FALSE(group.stopRequested());

	releaseBlocker = true;
	group.waitForAll();

	EXPECT_EQ(ran.load(), 2);
}

TEST(ThreadPoolTaskGroup, ALimitedWaitForAllReturnsOnceEveryTaskFinished)
{
	ThreadPool pool{1};
	std::atomic_int ran{0};

	TaskGroup group;

	EXPECT_TRUE(group.waitForAll(std::chrono::milliseconds{0}));

	ASSERT_TRUE(submitSeveral(pool, group, 4, [&ran] (const std::stop_token &) {
		++ran;
	}));

	EXPECT_TRUE(group.waitForAll(std::chrono::seconds{10}));
	EXPECT_EQ(ran.load(), 4);
	EXPECT_EQ(group.pendingCount(), 0U);
}

TEST(ThreadPoolTaskGroupDeathTest, ALimitedWaitForAllFromAPoolWorkerAborts)
{
	EXPECT_DEATH(waitForALimitedTimeFromAWorker(), "thread-pool worker");
}

TEST(ThreadPoolTaskGroupDeathTest, WaitForAllFromAPoolWorkerAborts)
{
	EXPECT_DEATH({
		EmEn::Base::Testing::useDefaultSinkInDeathTest();
		ThreadPool pool{2};
		TaskGroup group;

		auto outer = pool.submit([&group] (const std::stop_token &) {
			group.waitForAll();
		});

		/* The task aborts the process; this sleep is never reached to its end. */
		std::this_thread::sleep_for(std::chrono::seconds{10});
	}, "thread-pool worker");
}

/* The defect found on the macOS M6 (2026-10-15): a group's stop waited for the queued tasks it discarded to be DEQUEUED,
 * behind other owners' long work (the shutdown waited for the whole automatic-LOD generation). The stop now removes
 * them from the queue: the wait depends on nothing queued. */
TEST(ThreadPoolTaskGroup, AStopNeverWaitsForOtherOwnersQueuedWork)
{
	ThreadPool pool{1};
	std::atomic_bool releaseBlocker{false};
	std::atomic_bool blockerStarted{false};

	auto blocker = pool.submit([&] (const std::stop_token &) {
		blockerStarted = true;

		for ( int step = 0; step < 10000 && !releaseBlocker.load(); ++step )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}
	});

	ASSERT_TRUE(waitForFlag(blockerStarted));

	/* Another owner's long work, queued FIRST and never stopped. */
	TaskGroup other;
	std::atomic_int otherRan{0};

	for ( int index = 0; index < 4; ++index )
	{
		ASSERT_TRUE(pool.submit(other, [&otherRan] (const std::stop_token &) {
			std::this_thread::sleep_for(std::chrono::milliseconds{200});
			++otherRan;
		}));
	}

	std::atomic_int mineRan{0};
	std::chrono::steady_clock::duration stopTime{};

	{
		TaskGroup mine;

		for ( int index = 0; index < 4; ++index )
		{
			ASSERT_TRUE(pool.submit(mine, [&mineRan] (const std::stop_token &) {
				++mineRan;
			}));
		}

		const auto start = std::chrono::steady_clock::now();

		/* Destroyed here: stop + wait, behind 800 ms of the other owner's queued work and the busy blocker. */
		mine.requestStop();
		mine.waitForAll();

		stopTime = std::chrono::steady_clock::now() - start;
	}

	EXPECT_LT(stopTime, std::chrono::milliseconds{100});
	EXPECT_EQ(mineRan.load(), 0);
	EXPECT_EQ(otherRan.load(), 0);

	releaseBlocker = true;
	other.wait();
	pool.wait();

	/* The other owner's work was neither removed nor reordered. */
	EXPECT_EQ(otherRan.load(), 4);
}

TEST(ThreadPoolTaskHandle, DestroyingAQueuedHandleDestroysItsCallableAtOnce)
{
	ThreadPool pool{1};
	std::atomic_bool releaseBlocker{false};
	std::atomic_bool blockerStarted{false};

	auto blocker = pool.submit([&] (const std::stop_token &) {
		blockerStarted = true;

		for ( int step = 0; step < 10000 && !releaseBlocker.load(); ++step )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}
	});

	ASSERT_TRUE(waitForFlag(blockerStarted));

	auto capture = std::make_shared< int >(3);
	const std::weak_ptr< int > observer = capture;

	{
		auto queued = pool.submit([owned = std::move(capture)] (const std::stop_token &) {
			static_cast< void >(owned);
		});

		/* Destroyed here, its task queued behind the busy blocker. */
	}

	/* The stop removed it from the queue: its captures are already gone, the worker still busy. */
	EXPECT_TRUE(observer.expired());
	EXPECT_FALSE(blocker.finished());

	releaseBlocker = true;
	blocker.wait();
}

/* Regression (ASan, 2026-10-15): stopping a handle whose task RUNS finds nothing of its own in the queue; the first
 * purge moved every queued task out anyway and returned without putting them back — the queue held empty tasks and the
 * other owners' work was destroyed unrun. */
TEST(ThreadPoolTaskHandle, StoppingARunningTaskLeavesTheOthersQueuedWorkAlone)
{
	ThreadPool pool{1};
	std::atomic_bool runningStarted{false};

	auto running = pool.submit([&runningStarted] (const std::stop_token & stopToken) {
		runningStarted = true;

		for ( int step = 0; step < 10000 && !stopToken.stop_requested(); ++step )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{1});
		}
	});

	ASSERT_TRUE(waitForFlag(runningStarted));

	std::atomic_int othersRan{0};
	TaskGroup group;

	for ( int index = 0; index < 3; ++index )
	{
		ASSERT_TRUE(pool.enqueue([&othersRan] { ++othersRan; }));
		ASSERT_TRUE(pool.submit(group, [&othersRan] (const std::stop_token &) { ++othersRan; }));
	}

	/* Stop + wait: the task runs, nothing of its own is queued. */
	running.reset();

	group.wait();
	pool.wait();

	EXPECT_EQ(othersRan.load(), 6);
}

/*
 * src/Math/SIMD.hpp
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

#pragma once

/* STL inclusions. */
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

/* The instruction set is the one every processor of the architecture has: nothing to detect at runtime. */
#if defined(__x86_64__) || defined(__amd64__) || defined(_M_X64)
	#include <xmmintrin.h>
#elif defined(__aarch64__) || defined(__arm64__)
	#include <arm_neon.h>
#endif

namespace EmEn::Base::Math::SIMD
{
	/** @brief How many floats are handled at a time. */
	inline constexpr std::size_t LaneCount{8};

	/**
	 * @brief The answers of eight comparisons, in plain C++.
	 * @note The reference of the vector versions: same functions, same answers, tested by the same tests.
	 */
	class ScalarMask8 final
	{
		public:

			/**
			 * @brief Constructs the answers from their bits.
			 * @param bits The answer of the lane k in the bit k. The bits above the eighth one must be 0.
			 */
			explicit
			constexpr
			ScalarMask8 (std::uint32_t bits) noexcept
				: m_bits{bits}
			{

			}

			/**
			 * @brief Returns, lane by lane, whether one of the two answers is yes.
			 * @param other Eight other answers.
			 * @return ScalarMask8
			 */
			[[nodiscard]]
			constexpr
			ScalarMask8
			operator| (const ScalarMask8 & other) const noexcept
			{
				return ScalarMask8{m_bits | other.m_bits};
			}

			/**
			 * @brief Returns the eight answers in an integer: the lane k in the bit k, the other bits 0.
			 * @return std::uint32_t
			 */
			[[nodiscard]]
			constexpr
			std::uint32_t
			bits () const noexcept
			{
				return m_bits;
			}

		private:

			std::uint32_t m_bits;
	};

	/**
	 * @brief Eight floats, in plain C++.
	 * @note The version of an architecture without a vector one, and the reference the vector versions are tested against.
	 */
	class ScalarFloat8 final
	{
		public:

			using MaskType = ScalarMask8;

			/**
			 * @brief Reads eight floats.
			 * @param values The eight floats, the first one in the lane 0. No alignment is required.
			 * @return ScalarFloat8
			 */
			[[nodiscard]]
			static
			ScalarFloat8
			load (std::span< const float, LaneCount > values) noexcept
			{
				ScalarFloat8 result;

				for ( std::size_t lane = 0; lane < LaneCount; ++lane )
				{
					std::span< float, LaneCount >{result.m_lanes}[lane] = values[lane];
				}

				return result;
			}

			/**
			 * @brief Puts one float in the eight lanes.
			 * @param value The float.
			 * @return ScalarFloat8
			 */
			[[nodiscard]]
			static
			ScalarFloat8
			broadcast (float value) noexcept
			{
				ScalarFloat8 result;
				result.m_lanes.fill(value);

				return result;
			}

			/**
			 * @brief Returns, lane by lane, whether this value is strictly greater than the other one.
			 * @note As with the operator >, the answer is no when one of the two is not a number.
			 * @param other Eight other floats.
			 * @return ScalarMask8
			 */
			[[nodiscard]]
			ScalarMask8
			isGreaterThan (const ScalarFloat8 & other) const noexcept
			{
				const std::span< const float, LaneCount > left{m_lanes};
				const std::span< const float, LaneCount > right{other.m_lanes};
				std::uint32_t bits = 0;

				for ( std::size_t lane = 0; lane < LaneCount; ++lane )
				{
					bits |= static_cast< std::uint32_t >(left[lane] > right[lane]) << lane;
				}

				return ScalarMask8{bits};
			}

		private:

			ScalarFloat8 () noexcept = default;

			std::array< float, LaneCount > m_lanes{};
	};

#if defined(__x86_64__) || defined(__amd64__) || defined(_M_X64)
	/** @brief The answers of eight comparisons, in two SSE registers. The functions are the ones of ScalarMask8. */
	class SSEMask8 final
	{
		public:

			/** @brief Two registers whose lanes are all ones (yes) or all zeros (no). */
			struct Registers final
			{
				/** The lanes 0 to 3. */
				__m128 low;
				/** The lanes 4 to 7. */
				__m128 high;
			};

			/**
			 * @brief Constructs the answers from the registers of a comparison.
			 * @param registers The two registers.
			 */
			explicit
			SSEMask8 (const Registers & registers) noexcept
				: m_registers{registers}
			{

			}

			/** @copydoc EmEn::Base::Math::SIMD::ScalarMask8::operator| */
			[[nodiscard]]
			SSEMask8
			operator| (const SSEMask8 & other) const noexcept
			{
				return SSEMask8{Registers{
					.low = _mm_or_ps(m_registers.low, other.m_registers.low),
					.high = _mm_or_ps(m_registers.high, other.m_registers.high)
				}};
			}

			/** @copydoc EmEn::Base::Math::SIMD::ScalarMask8::bits() */
			[[nodiscard]]
			std::uint32_t
			bits () const noexcept
			{
				return static_cast< std::uint32_t >(_mm_movemask_ps(m_registers.low)) | (static_cast< std::uint32_t >(_mm_movemask_ps(m_registers.high)) << 4U);
			}

		private:

			Registers m_registers;
	};

	/** @brief Eight floats, in two SSE registers. The functions are the ones of ScalarFloat8. */
	class SSEFloat8 final
	{
		public:

			using MaskType = SSEMask8;

			/** @copydoc EmEn::Base::Math::SIMD::ScalarFloat8::load() */
			[[nodiscard]]
			static
			SSEFloat8
			load (std::span< const float, LaneCount > values) noexcept
			{
				return SSEFloat8{Registers{.low = _mm_loadu_ps(values.data()), .high = _mm_loadu_ps(values.last< 4 >().data())}};
			}

			/** @copydoc EmEn::Base::Math::SIMD::ScalarFloat8::broadcast() */
			[[nodiscard]]
			static
			SSEFloat8
			broadcast (float value) noexcept
			{
				const auto lanes = _mm_set1_ps(value);

				return SSEFloat8{Registers{.low = lanes, .high = lanes}};
			}

			/** @copydoc EmEn::Base::Math::SIMD::ScalarFloat8::isGreaterThan() */
			[[nodiscard]]
			SSEMask8
			isGreaterThan (const SSEFloat8 & other) const noexcept
			{
				return SSEMask8{SSEMask8::Registers{
					.low = _mm_cmpgt_ps(m_registers.low, other.m_registers.low),
					.high = _mm_cmpgt_ps(m_registers.high, other.m_registers.high)
				}};
			}

		private:

			/** @brief The two registers. */
			struct Registers final
			{
				/** The lanes 0 to 3. */
				__m128 low;
				/** The lanes 4 to 7. */
				__m128 high;
			};

			explicit
			SSEFloat8 (const Registers & registers) noexcept
				: m_registers{registers}
			{

			}

			Registers m_registers;
	};

	/** @brief The version of this architecture. */
	using Float8 = SSEFloat8;
#elif defined(__aarch64__) || defined(__arm64__)
	/** @brief The answers of eight comparisons, in two NEON registers. The functions are the ones of ScalarMask8. */
	class NEONMask8 final
	{
		public:

			/** @brief Two registers whose lanes are all ones (yes) or all zeros (no). */
			struct Registers final
			{
				/** The lanes 0 to 3. */
				uint32x4_t low;
				/** The lanes 4 to 7. */
				uint32x4_t high;
			};

			/**
			 * @brief Constructs the answers from the registers of a comparison.
			 * @param registers The two registers.
			 */
			explicit
			NEONMask8 (const Registers & registers) noexcept
				: m_registers{registers}
			{

			}

			/** @copydoc EmEn::Base::Math::SIMD::ScalarMask8::operator| */
			[[nodiscard]]
			NEONMask8
			operator| (const NEONMask8 & other) const noexcept
			{
				return NEONMask8{Registers{
					.low = vorrq_u32(m_registers.low, other.m_registers.low),
					.high = vorrq_u32(m_registers.high, other.m_registers.high)
				}};
			}

			/** @copydoc EmEn::Base::Math::SIMD::ScalarMask8::bits() */
			[[nodiscard]]
			std::uint32_t
			bits () const noexcept
			{
				/* Each lane keeps its own bit, and the sum of the lanes gathers them (NEON has no "movemask"). */
				static constexpr std::array< std::uint16_t, LaneCount > LaneBits{1, 2, 4, 8, 16, 32, 64, 128};

				const auto lanes = vcombine_u16(vmovn_u32(m_registers.low), vmovn_u32(m_registers.high));

				return vaddvq_u16(vandq_u16(lanes, vld1q_u16(LaneBits.data())));
			}

		private:

			Registers m_registers;
	};

	/** @brief Eight floats, in two NEON registers. The functions are the ones of ScalarFloat8. */
	class NEONFloat8 final
	{
		public:

			using MaskType = NEONMask8;

			/** @copydoc EmEn::Base::Math::SIMD::ScalarFloat8::load() */
			[[nodiscard]]
			static
			NEONFloat8
			load (std::span< const float, LaneCount > values) noexcept
			{
				return NEONFloat8{Registers{.low = vld1q_f32(values.data()), .high = vld1q_f32(values.last< 4 >().data())}};
			}

			/** @copydoc EmEn::Base::Math::SIMD::ScalarFloat8::broadcast() */
			[[nodiscard]]
			static
			NEONFloat8
			broadcast (float value) noexcept
			{
				const auto lanes = vdupq_n_f32(value);

				return NEONFloat8{Registers{.low = lanes, .high = lanes}};
			}

			/** @copydoc EmEn::Base::Math::SIMD::ScalarFloat8::isGreaterThan() */
			[[nodiscard]]
			NEONMask8
			isGreaterThan (const NEONFloat8 & other) const noexcept
			{
				return NEONMask8{NEONMask8::Registers{
					.low = vcgtq_f32(m_registers.low, other.m_registers.low),
					.high = vcgtq_f32(m_registers.high, other.m_registers.high)
				}};
			}

		private:

			/** @brief The two registers. */
			struct Registers final
			{
				/** The lanes 0 to 3. */
				float32x4_t low;
				/** The lanes 4 to 7. */
				float32x4_t high;
			};

			explicit
			NEONFloat8 (const Registers & registers) noexcept
				: m_registers{registers}
			{

			}

			Registers m_registers;
	};

	/** @brief The version of this architecture. */
	using Float8 = NEONFloat8;
#else
	/** @brief The version of this architecture. */
	using Float8 = ScalarFloat8;
#endif

	/** @brief The answers of eight comparisons, in the version of this architecture. */
	using Mask8 = Float8::MaskType;
}

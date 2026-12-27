/*
 * src/Algorithms/KeyOrder.hpp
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
 */

#pragma once

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace EmEn::Base::Algorithms
{
	/**
	 * @brief Orders 64-bit keys, ascending, and says where each one was added: what a list rebuilt very often (at every frame) is
	 * ordered with. The objects themselves stay where they are.
	 * @note Equal keys keep the order they were added in: the same answer on every run, compiler and OS.
	 * @note Two methods, one result. Up to ComparisonLimit keys, the sort of the standard library. Past it, a radix sort from the least
	 * significant byte: one pass over the keys per byte that differs from one key to another (H. H. Seward, "Information sorting in the
	 * application of electronic digital computers to business operations", MIT Digital Computer Laboratory report R-232, 1954; D. E. Knuth,
	 * The Art of Computer Programming, volume 3, section 5.2.5).
	 * @note The memory is kept from one list to the next: once it has reached its size, nothing is allocated any more.
	 * @note Not thread-safe: one thread at a time.
	 */
	class KeyOrder final
	{
		public:

			/** @brief A key and the rank it was added at. */
			struct Entry final
			{
				uint64_t key{0};
				uint32_t index{0}; /**< 0 for the first key added since clear(). */
			};

			/** @brief The number of keys up to which comparing them is as fast as a radix sort (measured, source-tree doc 41). */
			static constexpr size_t ComparisonLimit{1024};

			/**
			 * @brief Returns the key that orders a number as its value does: a < b gives keyOf(a) < keyOf(b), infinities included.
			 * @note -0 and +0 are equal, so they have the same key. A NaN comes after +infinity, or before -infinity when its sign bit is
			 * set: the order stays total.
			 * @note The bits of two positive numbers compare as the numbers do (IEEE 754, sign and magnitude); those of the negative ones
			 * the other way round, hence their complement (M. Herf, "Radix tricks", 2001).
			 * @param value The number.
			 * @return uint64_t A key of 32 bits: the upper half is free.
			 */
			[[nodiscard]]
			static
			uint64_t
			keyOf (float value) noexcept
			{
				constexpr uint32_t SignBit{0x80000000U};

				/* NOTE: -0 + 0 is +0, any other number is unchanged. */
				const auto bits = std::bit_cast< uint32_t >(value + 0.0F);

				return (bits & SignBit) != 0U ? ~bits : bits | SignBit;
			}

			/**
			 * @brief Forgets the keys, and keeps the memory.
			 */
			void
			clear () noexcept
			{
				m_entries.clear();
			}

			/**
			 * @brief Adds a key.
			 * @pre Fewer than 2^32 keys since clear() (64 GiB of them).
			 * @param key The key.
			 */
			void
			add (uint64_t key) noexcept
			{
				m_entries.push_back({.key = key, .index = static_cast< uint32_t >(m_entries.size())});
			}

			/**
			 * @brief Returns the number of keys.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			size () const noexcept
			{
				return m_entries.size();
			}

			/**
			 * @brief Returns whether there is no key.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			empty () const noexcept
			{
				return m_entries.empty();
			}

			/**
			 * @brief Orders the keys. More keys can be added afterwards, then ordered again.
			 * @return std::span< const Entry > The entries, by ascending key, then by ascending index. Valid until the next call of a method
			 * that is not const.
			 */
			[[nodiscard]]
			std::span< const Entry >
			sort () noexcept
			{
				if ( m_entries.size() <= ComparisonLimit )
				{
					/* NOTE: No two entries are equal, their index differs: the answer does not depend on the standard library. */
					std::ranges::sort(m_entries, [] (const Entry & left, const Entry & right) noexcept {
						return left.key != right.key ? left.key < right.key : left.index < right.index;
					});
				}
				else
				{
					this->sortByBytes();
				}

				return m_entries;
			}

		private:

			static constexpr uint32_t ByteBits{8};
			static constexpr uint64_t ByteMask{0xFF};
			static constexpr size_t ByteValueCount{256};
			static constexpr uint32_t KeyBits{64};

			/**
			 * @brief The radix sort. Each pass keeps the order of the previous one between equal bytes.
			 */
			void
			sortByBytes () noexcept
			{
				/* A byte that is the same in every key orders nothing: its pass is skipped. */
				uint64_t differences = 0;

				for ( const auto & entry : m_entries )
				{
					differences |= entry.key ^ m_entries.front().key;
				}

				m_sorted.resize(m_entries.size());

				for ( uint32_t shift = 0; shift < KeyBits; shift += ByteBits )
				{
					if ( ((differences >> shift) & ByteMask) == 0 )
					{
						continue;
					}

					const auto byteOf = [shift] (const Entry & entry) noexcept {
						return static_cast< size_t >((entry.key >> shift) & ByteMask);
					};

					/* How many keys hold each value, then where the first of them goes. */
					std::array< uint32_t, ByteValueCount > places{};
					const std::span placesView{places};

					for ( const auto & entry : m_entries )
					{
						++placesView[byteOf(entry)];
					}

					uint32_t place = 0;

					for ( auto & count : places )
					{
						place += std::exchange(count, place);
					}

					for ( const auto & entry : m_entries )
					{
						m_sorted[placesView[byteOf(entry)]++] = entry;
					}

					m_entries.swap(m_sorted);
				}
			}

			std::vector< Entry > m_entries;
			std::vector< Entry > m_sorted; /**< What a pass writes, then the memory of the next one. */
	};
}

/*
 * src/Algorithms/GradientNoise.hpp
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
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace EmEn::Base::Algorithms
{
	/**
	 * @brief Tileable 3D gradient noise: a smooth field that is zero on every node of the integer lattice and swings on both
	 * sides of it in between.
	 * @note ⚠️ PERIODIC BY CONSTRUCTION, with an ARBITRARY period — PerlinNoise repeats every 256 cells and nothing else. The
	 * gradient of a node is hashed from its coordinates taken MODULO the period, so `generate(x + period, y, z)` equals
	 * `generate(x, y, z)`: a 3D texture baked over one period tiles with no seam. An octave evaluated at `2^i · p` keeps that
	 * property, since `2^i · period` is a multiple of the period.
	 * @note Deterministic across platforms and compilers: the gradients come from an integer hash, never from a
	 * standard-library random engine whose sequence is implementation-defined.
	 *
	 * References: K. Perlin, *Improving Noise*, SIGGRAPH 2002 (the fade curve and the twelve edge gradients); C. Wellons,
	 * *Prospecting for Hash Functions*, 2018, https://nullprogram.com/blog/2018/07/31/ (the "lowbias32" integer hash, released
	 * into the public domain).
	 * @tparam number_t The type of number. Default float.
	 */
	template< typename number_t = float >
	requires (std::is_floating_point_v< number_t >)
	class GradientNoise final
	{
		public:

			/** @brief What tells two noises apart. */
			struct Lattice
			{
				/** @brief The seed of the gradients. */
				uint32_t seed{0};
				/** @brief The period, in cells. Clamped to 1 at least. */
				uint32_t period{256};
			};

			/**
			 * @brief Constructs a gradient noise generator.
			 * @param lattice A reference to the lattice.
			 */
			explicit
			GradientNoise (const Lattice & lattice) noexcept
				: m_seed{hash(lattice.seed)},
				m_period{std::max(lattice.period, 1U)}
			{

			}

			/**
			 * @brief Returns the period of the lattice, in cells.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			period () const noexcept
			{
				return m_period;
			}

			/**
			 * @brief Returns the noise at a point.
			 * @pre The coordinates are finite and their integer part fits in 32 bits.
			 * @param x A value for the X axis, in cells.
			 * @param y A value for the Y axis, in cells.
			 * @param z A value for the Z axis, in cells.
			 * @return number_t In [-1, 1], 0 on the nodes of the lattice.
			 */
			[[nodiscard]]
			number_t
			generate (number_t x, number_t y, number_t z) const noexcept
			{
				constexpr auto One{static_cast< number_t >(1.0)};

				const auto floorX = std::floor(x);
				const auto floorY = std::floor(y);
				const auto floorZ = std::floor(z);

				/* ⚠️ Through a SIGNED integer: converting a negative floating-point value straight to an
				 * unsigned one is undefined behaviour, and every coordinate west of the origin is one. */
				const auto cellX = static_cast< int32_t >(floorX);
				const auto cellY = static_cast< int32_t >(floorY);
				const auto cellZ = static_cast< int32_t >(floorZ);

				const auto fractionX = x - floorX;
				const auto fractionY = y - floorY;
				const auto fractionZ = z - floorZ;

				const std::array< number_t, 2 > weightsX{One - fade(fractionX), fade(fractionX)};
				const std::array< number_t, 2 > weightsY{One - fade(fractionY), fade(fractionY)};
				const std::array< number_t, 2 > weightsZ{One - fade(fractionZ), fade(fractionZ)};

				auto sum = static_cast< number_t >(0.0);

				for ( int32_t cornerZ = 0; cornerZ < 2; ++cornerZ )
				{
					for ( int32_t cornerY = 0; cornerY < 2; ++cornerY )
					{
						for ( int32_t cornerX = 0; cornerX < 2; ++cornerX )
						{
							const auto slope = gradient(
								this->cellHash(cellX + cornerX, cellY + cornerY, cellZ + cornerZ),
								fractionX - static_cast< number_t >(cornerX),
								fractionY - static_cast< number_t >(cornerY),
								fractionZ - static_cast< number_t >(cornerZ)
							);

							sum += slope * (cornerX == 0 ? weightsX.front() : weightsX.back()) * (cornerY == 0 ? weightsY.front() : weightsY.back()) * (cornerZ == 0 ? weightsZ.front() : weightsZ.back());
						}
					}
				}

				return std::clamp(sum, -One, One);
			}

			/**
			 * @brief Returns a fractal sum of the noise: each octave doubles the frequency and halves the weight.
			 * @note It keeps the period of the lattice, see the class note.
			 * @pre The coordinates of the LAST octave satisfy generate()'s.
			 * @param x A value for the X axis, in cells of the FIRST octave.
			 * @param y A value for the Y axis, in cells of the first octave.
			 * @param z A value for the Z axis, in cells of the first octave.
			 * @param octaves The number of octaves. Clamped to 1 at least.
			 * @return number_t In [-1, 1].
			 */
			[[nodiscard]]
			number_t
			generateOctaves (number_t x, number_t y, number_t z, uint32_t octaves) const noexcept
			{
				constexpr auto Half{static_cast< number_t >(0.5)};
				constexpr auto Two{static_cast< number_t >(2.0)};

				auto sum = static_cast< number_t >(0.0);
				auto weightSum = static_cast< number_t >(0.0);
				auto weight = static_cast< number_t >(1.0);
				auto frequency = static_cast< number_t >(1.0);

				for ( uint32_t octave = 0; octave < std::max(octaves, 1U); ++octave )
				{
					sum += weight * this->generate(x * frequency, y * frequency, z * frequency);
					weightSum += weight;
					weight *= Half;
					frequency *= Two;
				}

				return sum / weightSum;
			}

		private:

			/**
			 * @brief The "lowbias32" integer hash (C. Wellons, public domain).
			 * @param value The value to hash.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static
			constexpr
			uint32_t
			hash (uint32_t value) noexcept
			{
				value ^= value >> 16U;
				value *= 0x7FEB352DU;
				value ^= value >> 15U;
				value *= 0x846CA68BU;
				value ^= value >> 16U;

				return value;
			}

			/**
			 * @brief The quintic fade curve: its first and second derivatives are null at both ends.
			 * @param t The fractional coordinate inside the cell, in [0, 1].
			 * @return number_t
			 */
			[[nodiscard]]
			static
			constexpr
			number_t
			fade (number_t t) noexcept
			{
				constexpr auto Six{static_cast< number_t >(6.0)};
				constexpr auto Fifteen{static_cast< number_t >(15.0)};
				constexpr auto Ten{static_cast< number_t >(10.0)};

				return t * t * t * ((t * ((t * Six) - Fifteen)) + Ten);
			}

			/**
			 * @brief Returns the dot product of an offset with one of the twelve edge gradients.
			 * @param cellHash The hash of the node.
			 * @param x The offset from the node along X.
			 * @param y The offset from the node along Y.
			 * @param z The offset from the node along Z.
			 * @return number_t
			 */
			[[nodiscard]]
			static
			constexpr
			number_t
			gradient (uint32_t cellHash, number_t x, number_t y, number_t z) noexcept
			{
				/* An edge of the cube: one axis is left out, the two others carry a sign each. The high bits choose it. */
				const auto edge = (cellHash >> 16U) % 12U;
				const auto axis = edge / 4U;
				const auto first = axis == 0U ? y : x;
				const auto second = axis == 2U ? y : z;

				return ((edge & 1U) == 0U ? first : -first) + ((edge & 2U) == 0U ? second : -second);
			}

			/**
			 * @brief Returns the hash of a lattice cell, its coordinates wrapped onto the period.
			 * @param cellX The cell X coordinate, any sign.
			 * @param cellY The cell Y coordinate, any sign.
			 * @param cellZ The cell Z coordinate, any sign.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			cellHash (int32_t cellX, int32_t cellY, int32_t cellZ) const noexcept
			{
				const auto period = static_cast< int32_t >(m_period);

				/* A modulo that stays positive for negative coordinates. */
				const auto wrappedX = static_cast< uint32_t >(((cellX % period) + period) % period);
				const auto wrappedY = static_cast< uint32_t >(((cellY % period) + period) % period);
				const auto wrappedZ = static_cast< uint32_t >(((cellZ % period) + period) % period);

				return hash(wrappedX ^ hash(wrappedY ^ hash(wrappedZ ^ m_seed)));
			}

			uint32_t m_seed;
			uint32_t m_period;
	};
}

/*
 * src/Math/Space3D/AACuboid.hpp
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
#include <cstddef>
#include <limits>
#include <sstream>
#include <string>
#include <type_traits>

/* Local inclusions for usages. */
#include "Math/Vector.hpp"
#include "Point.hpp"

namespace EmEn::Base::Math::Space3D
{
	/**
	 * @brief Class for an axis-aligned cuboid in 3D space.
	 * @tparam precision_t The precision type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class AACuboid
	{
		public:

			/**
			 * @brief Construct a default cuboid.
			 */
			constexpr AACuboid () noexcept = default;

			/**
			 * @brief Constructs a uniform axis aligned cuboid.
			 * @param value The maximal value in every direction.
			 */
			explicit
			constexpr
			AACuboid (precision_t value) noexcept
				: m_maximum(value, value, value),
				m_minimum(-value, -value, -value)
			{

			}

			/**
			 * @brief Constructs an axis aligned cuboid.
			 * @param maximum The highest positive XYZ coordinates of the cuboid.
			 * @param minimum The lowest negative XYZ coordinates of the cuboid.
			 */
			constexpr
			AACuboid (const Point< precision_t > & maximum, const Point< precision_t > & minimum) noexcept
			{
				this->set(maximum, minimum);
			}

			/**
			 * @brief Checks if the cuboid volume is consistent and finite.
			 * @return bool True if max > min on all axes and dimensions are finite (not NaN/Inf).
			 */
			[[nodiscard]]
			bool
			isValid () const noexcept
			{
				/* Check volume consistency (max must be > min on all axes). */
				if ( m_maximum[X] <= m_minimum[X] ||
					 m_maximum[Y] <= m_minimum[Y] ||
					 m_maximum[Z] <= m_minimum[Z] )
				{
					return false;
				}

				/* Check that every bound is finite (rejects NaN/Inf inputs). */
				if ( !std::isfinite(m_maximum[X]) || !std::isfinite(m_minimum[X]) ||
					 !std::isfinite(m_maximum[Y]) || !std::isfinite(m_minimum[Y]) ||
					 !std::isfinite(m_maximum[Z]) || !std::isfinite(m_minimum[Z]) )
				{
					return false;
				}

				/* Check that the extent itself is representable: finite bounds can still
				 * make max - min overflow to +Inf (e.g. lowest()..max()), which would poison
				 * every downstream dimension computation. Compare half-extents so the guard
				 * never performs an overflowing subtraction — the direct max - min form is
				 * constant-folded by MSVC into a C4756 'overflow in constant arithmetic'. */
				constexpr auto halfMax = std::numeric_limits< precision_t >::max() / 2;

				if ( m_maximum[X] / 2 - m_minimum[X] / 2 > halfMax ||
					 m_maximum[Y] / 2 - m_minimum[Y] / 2 > halfMax ||
					 m_maximum[Z] / 2 - m_minimum[Z] / 2 > halfMax )
				{
					return false;
				}

				return true;
			}

			/**
			 * @brief Checks if the cuboid bounds something: finite bounds, in order on every axis.
			 * @note Unlike isValid(), a cuboid flat on one axis or more answers too: the box of a flat mesh has no volume, and
			 * is still where the mesh stands. An empty cuboid (the default one, reset()) has its minimum above its maximum.
			 * @return bool True if max >= min on all axes and every bound is finite.
			 */
			[[nodiscard]]
			bool
			isBounded () const noexcept
			{
				for ( size_t axis = 0; axis < 3; ++axis )
				{
					if ( !std::isfinite(m_maximum[axis]) || !std::isfinite(m_minimum[axis]) || m_maximum[axis] < m_minimum[axis] )
					{
						return false;
					}
				}

				return true;
			}

			/**
			 * @brief Returns the cuboid with a least thickness on every axis, a thinner axis grown around its middle.
			 * @note What gives a flat mesh a box isValid() accepts. An axis already as thick keeps its bounds to the bit. Far
			 * from the origin a thickness under the step of precision_t is lost to the rounding: at 20 km, a float steps by 2 mm.
			 * @param thickness The least thickness of each axis. A value which is not above zero, or not finite, leaves its axis.
			 * @return AACuboid< precision_t > The same cuboid when it bounds nothing (isBounded()).
			 */
			[[nodiscard]]
			AACuboid
			withLeastThickness (const Vector< 3, precision_t > & thickness) const noexcept requires (std::is_floating_point_v< precision_t >)
			{
				if ( !this->isBounded() )
				{
					return *this;
				}

				auto thickened = *this;

				for ( size_t axis = 0; axis < 3; ++axis )
				{
					const auto extent = m_maximum[axis] - m_minimum[axis];

					/* NOTE: The first test is false for a NaN too. */
					if ( !(thickness[axis] > extent) || !std::isfinite(thickness[axis]) )
					{
						continue;
					}

					const auto middle = m_minimum[axis] + (extent * static_cast< precision_t >(0.5));
					const auto half = thickness[axis] * static_cast< precision_t >(0.5);

					/* NOTE: Never smaller than what it was, whatever the rounding. */
					thickened.m_maximum[axis] = std::max(m_maximum[axis], middle + half);
					thickened.m_minimum[axis] = std::min(m_minimum[axis], middle - half);
				}

				return thickened;
			}

			/**
			 * @brief Returns the point array.
			 * @note The layout is [maxYSouthEast, maxYNorthEast, maxYSouthWest, maxYNorthWest, minYSouthEast, minYNorthEast, minYSouthWest, minYNorthWest].
			 * @return std::array< Point< precision_t >, 4 > &
			 */
			[[nodiscard]]
			std::array< Point< precision_t >, 8 >
			points () noexcept
			{
				return {
					this->maxYSouthEast(),
					this->maxYNorthEast(),
					this->maxYSouthWest(),
					this->maxYNorthWest(),
					this->minYSouthEast(),
					this->minYNorthEast(),
					this->minYSouthWest(),
					this->minYNorthWest()
				};
			}

			/**
			 * @brief Returns the point array.
			 * @note The layout is [maxYSouthEast, maxYNorthEast, maxYSouthWest, maxYNorthWest, minYSouthEast, minYNorthEast, minYSouthWest, minYNorthWest].
			 * @return std::array< Point< precision_t >, 4 > &
			 */
			[[nodiscard]]
			std::array< Point< precision_t >, 8 >
			points () const noexcept
			{
				return {
					this->maxYSouthEast(),
					this->maxYNorthEast(),
					this->maxYSouthWest(),
					this->maxYNorthWest(),
					this->minYSouthEast(),
					this->minYNorthEast(),
					this->minYSouthWest(),
					this->minYNorthWest()
				};
			}

			/**
			 * @brief Sets the absolute volume of the cuboid from its center.
			 * @param value The maximal value in every direction.
			 */
			void
			set (precision_t value) noexcept
			{
				m_maximum[X] = value;
				m_maximum[Y] = value;
				m_maximum[Z] = value;

				m_minimum[X] = -value;
				m_minimum[Y] = -value;
				m_minimum[Z] = -value;
			}

			/**
			 * @brief Sets the volume of the cuboid.
			 * @param maximum The highest positive XYZ coordinates of the cuboid.
			 * @param minimum The lowest negative XYZ coordinates of the cuboid.
			 */
			void
			set (const Point< precision_t > & maximum, const Point< precision_t > & minimum) noexcept
			{
				if ( maximum[X] >= minimum[X] )
				{
					m_maximum[X] = maximum[X];
					m_minimum[X] = minimum[X];
				}
				else
				{
					m_maximum[X] = minimum[X];
					m_minimum[X] = maximum[X];
				}

				if ( maximum[Y] >= minimum[Y] )
				{
					m_maximum[Y] = maximum[Y];
					m_minimum[Y] = minimum[Y];
				}
				else
				{
					m_maximum[Y] = minimum[Y];
					m_minimum[Y] = maximum[Y];
				}

				if ( maximum[Z] >= minimum[Z] )
				{
					m_maximum[Z] = maximum[Z];
					m_minimum[Z] = minimum[Z];
				}
				else
				{
					m_maximum[Z] = minimum[Z];
					m_minimum[Z] = maximum[Z];
				}
			}

			/**
			 * @brief Returns the highest positive XYZ coordinates of the cuboid.
			 * @return const Point< precision_t > &
			 */
			[[nodiscard]]
			const Point< precision_t > &
			maximum () const noexcept
			{
				return m_maximum;
			}

			/**
			 * @brief Returns the highest positive coordinates of the cuboid on one axis.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			maximum (size_t index) const noexcept
			{
				return m_maximum[index];
			}

			/**
			 * @brief Returns the lowest negative XYZ coordinates of the cuboid.
			 * @return const Point< precision_t > &
			 */
			[[nodiscard]]
			const Point< precision_t > &
			minimum () const noexcept
			{
				return m_minimum;
			}

			/**
			 * @brief Returns the highest lowest negative coordinates of the cuboid on one axis.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			minimum (size_t index) const noexcept
			{
				return m_minimum[index];
			}

			/**
			 * @brief Returns the width of the cuboid (X axis).
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			width () const noexcept
			{
				return m_maximum[X] - m_minimum[X];
			}

			/**
			 * @brief Returns the height of the cuboid (Y axis).
			 * @return v
			 */
			[[nodiscard]]
			precision_t
			height () const noexcept
			{
				return m_maximum[Y] - m_minimum[Y];
			}

			/**
			 * @brief Returns the depth of the cuboid (Z axis).
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			depth () const noexcept
			{
				return m_maximum[Z] - m_minimum[Z];
			}

			/**
			 * @brief Returns the farthest corner from the center of the cuboid.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			farthestPoint () const noexcept
			{
				precision_t distance = 0;

				if ( m_maximum[X] > distance )
				{
					distance = m_maximum[X];
				}

				if ( m_maximum[Y] > distance )
				{
					distance = m_maximum[Y];
				}

				if ( m_maximum[Z] > distance )
				{
					distance = m_maximum[Z];
				}

				if ( std::abs(m_minimum[X]) > distance )
				{
					distance = std::abs(m_minimum[X]);
				}

				if ( std::abs(m_minimum[Y]) > distance )
				{
					distance = std::abs(m_minimum[Y]);
				}

				if ( std::abs(m_minimum[Z]) > distance )
				{
					distance = std::abs(m_minimum[Z]);
				}

				return distance;
			}

			/**
			 * @brief Returns the highest length of every axis.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			highestLength () const noexcept
			{
				auto length = this->width();

				const auto height = this->height();

				if ( height > length )
				{
					length = height;
				}

				const auto depth = this->depth();

				if ( depth > length )
				{
					length = depth;
				}

				return length;
			}

			/**
			 * @brief Returns the point at X+, Y+ and Z+.
			 * @return Point< precision_t >
			 */
			[[nodiscard]]
			constexpr
			Point< precision_t >
			maxYSouthEast () const noexcept
			{
				return {m_maximum[X], m_maximum[Y], m_maximum[Z]};
			}

			/**
			 * @brief Returns the point at X+, Y+ and Z-.
			 * @return Point< precision_t >
			 */
			[[nodiscard]]
			constexpr
			Point< precision_t >
			maxYNorthEast () const noexcept
			{
				return {m_maximum[X], m_maximum[Y], m_minimum[Z]};
			}

			/**
			 * @brief Returns the point at X-, Y+ and Z+.
			 * @return Point< precision_t >
			 */
			[[nodiscard]]
			constexpr
			Point< precision_t >
			maxYSouthWest () const noexcept
			{
				return {m_minimum[X], m_maximum[Y], m_maximum[Z]};
			}

			/**
			 * @brief Returns the point at X-, Y+ and Z-.
			 * @return Point< precision_t >
			 */
			[[nodiscard]]
			constexpr
			Point< precision_t >
			maxYNorthWest () const noexcept
			{
				return {m_minimum[X], m_maximum[Y], m_minimum[Z]};
			}

			/**
			 * @brief Returns the point at X+, Y- and Z+.
			 * @return Point< precision_t >
			 */
			[[nodiscard]]
			constexpr
			Point< precision_t >
			minYSouthEast () const noexcept
			{
				return {m_maximum[X], m_minimum[Y], m_maximum[Z]};
			}

			/**
			 * @brief Returns the point at X+, Y- and Z-.
			 * @return Point< precision_t >
			 */
			[[nodiscard]]
			constexpr
			Point< precision_t >
			minYNorthEast () const noexcept
			{
				return {m_maximum[X], m_minimum[Y], m_minimum[Z]};
			}

			/**
			 * @brief Returns the point at X-, Y- and Z+.
			 * @return Point< precision_t >
			 */
			[[nodiscard]]
			constexpr
			Point< precision_t >
			minYSouthWest () const noexcept
			{
				return {m_minimum[X], m_minimum[Y], m_maximum[Z]};
			}

			/**
			 * @brief Returns the point at X-, Y- and Z-.
			 * @return Point< precision_t >
			 */
			[[nodiscard]]
			constexpr
			Point< precision_t >
			minYNorthWest () const noexcept
			{
				return {m_minimum[X], m_minimum[Y], m_minimum[Z]};
			}

			/**
			 * @brief Returns the center of the cuboid.
			 * @return Point< precision_t >
			 */
			[[nodiscard]]
			constexpr
			Point< precision_t >
			centroid () const noexcept
			{
				return (m_maximum + m_minimum) * static_cast< precision_t >(0.5);
			}

			/**
			 * @brief Returns the squared distance from a point to the nearest point of the cuboid.
			 * @note Zero when the point lies inside the cuboid or on its surface. This is the quantity a
			 * level-of-detail selection wants: the distance to the SURFACE of a region, never to its
			 * centre — a 512 m region seen from its own edge is 0 m away, not 362 m.
			 * @param point A reference to a point.
			 * @return precision_t
			 */
			[[nodiscard]]
			constexpr
			precision_t
			squaredDistanceTo (const Point< precision_t > & point) const noexcept
			{
				precision_t squaredDistance = 0;

				for ( size_t index = 0; index < 3; ++index )
				{
					if ( point[index] < m_minimum[index] )
					{
						const auto delta = m_minimum[index] - point[index];

						squaredDistance += delta * delta;
					}
					else if ( point[index] > m_maximum[index] )
					{
						const auto delta = point[index] - m_maximum[index];

						squaredDistance += delta * delta;
					}
				}

				return squaredDistance;
			}

			/**
			 * @brief Returns the distance from a point to the nearest point of the cuboid.
			 * @note Zero when the point lies inside the cuboid or on its surface.
			 * @param point A reference to a point.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			distanceTo (const Point< precision_t > & point) const noexcept
			{
				return std::sqrt(this->squaredDistanceTo(point));
			}

			/**
			 * @brief Reset the cuboid to null value.
			 */
			void
			reset () noexcept
			{
				m_maximum[X] = std::numeric_limits< precision_t >::lowest();
				m_maximum[Y] = std::numeric_limits< precision_t >::lowest();
				m_maximum[Z] = std::numeric_limits< precision_t >::lowest();

				m_minimum[X] = std::numeric_limits< precision_t >::max();
				m_minimum[Y] = std::numeric_limits< precision_t >::max();
				m_minimum[Z] = std::numeric_limits< precision_t >::max();
			}

			/**
			 * @brief Extends the volume of this cuboid with another one.
			 * @param other A reference to a cuboid.
			 */
			void
			merge (const AACuboid & other) noexcept
			{
				/* If the other cuboid is the same or is invalid, we skip it. */
				if ( this == &other || !other.isValid() )
				{
					return;
				}

				/* If THIS cuboid is invalid, we simply
				 * copy the other over it. */
				if ( !this->isValid() )
				{
					m_maximum = other.m_maximum;
					m_minimum = other.m_minimum;

					return;
				}

				/* Compare and processLogics every axis boundary. */
				if ( other.m_maximum[X] > m_maximum[X] )
				{
					m_maximum[X] = other.m_maximum[X];
				}

				if ( other.m_minimum[X] < m_minimum[X] )
				{
					m_minimum[X] = other.m_minimum[X];
				}

				if ( other.m_maximum[Y] > m_maximum[Y] )
				{
					m_maximum[Y] = other.m_maximum[Y];
				}

				if ( other.m_minimum[Y] < m_minimum[Y] )
				{
					m_minimum[Y] = other.m_minimum[Y];
				}

				if ( other.m_maximum[Z] > m_maximum[Z] )
				{
					m_maximum[Z] = other.m_maximum[Z];
				}

				if ( other.m_minimum[Z] < m_minimum[Z] )
				{
					m_minimum[Z] = other.m_minimum[Z];
				}
			}

			/**
			 * @brief Extends the volume with a point.
			 * @param point A reference to a vector.
			 */
			void
			merge (const Point< precision_t > & point) noexcept
			{
				this->mergeX(point[X]);

				this->mergeY(point[Y]);

				this->mergeZ(point[Z]);
			}

			/**
			 * @brief Extends the volume with a point.
			 * @param point A reference to a vector.
			 */
			void
			merge (const Vector< 4, precision_t > & point) noexcept
			{
				this->mergeX(point[X]);

				this->mergeY(point[Y]);

				this->mergeZ(point[Z]);
			}

			/**
			 * @brief Merge a value on X.
			 * @param value The distance in X.
			 */
			void
			mergeX (precision_t value) noexcept
			{
				if ( value > m_maximum[X] )
				{
					m_maximum[X] = value;
				}

				if ( value < m_minimum[X] )
				{
					m_minimum[X] = value;
				}
			}

			/**
			 * @brief Merge a value on Y.
			 * @param value The distance in Y.
			 */
			void
			mergeY (precision_t value) noexcept
			{
				if ( value > m_maximum[Y] )
				{
					m_maximum[Y] = value;
				}

				if ( value < m_minimum[Y] )
				{
					m_minimum[Y] = value;
				}
			}

			/**
			 * @brief Merge a value on Z.
			 * @param value The distance in Z.
			 */
			void
			mergeZ (precision_t value) noexcept
			{
				if ( value > m_maximum[Z] )
				{
					m_maximum[Z] = value;
				}

				if ( value < m_minimum[Z] )
				{
					m_minimum[Z] = value;
				}
			}

			/**
			 * @brief Returns the cuboid volume.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			getVolume () const noexcept
			{
				return this->width() * this->height() * this->depth();
			}

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend
			std::ostream &
			operator<< (std::ostream & out, const AACuboid & obj)
			{
				return out <<
					"Axis-Aligned AACuboid volume data :\n"
					"Maximum : " << obj.m_maximum << "\n"
					"Minimum : " << obj.m_minimum << '\n';
			}

			/**
			 * @brief Stringifies the object.
			 * @param obj A reference to the object to print.
			 * @return std::string
			 */
			friend
			std::string
			to_string (const AACuboid & obj)
			{
				std::stringstream output;

				output << obj;

				return output.str();
			}

		private:

			Point< precision_t > m_maximum{std::numeric_limits< precision_t >::lowest(), std::numeric_limits< precision_t >::lowest(), std::numeric_limits< precision_t >::lowest()};
			Point< precision_t > m_minimum{std::numeric_limits< precision_t >::max(), std::numeric_limits< precision_t >::max(), std::numeric_limits< precision_t >::max()};
	};
}

/*
 * src/Animation/PlaceFollower.hpp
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
#include <cmath>
#include <optional>
#include <span>
#include <type_traits>

/* Local inclusions. */
#include "Follower.hpp"
#include "JointPose.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief A place, and how much it counts among others.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct WeightedPlace final
	{
		JointPose< precision_t > place;
		/** @brief Not negative. Only its share of the sum counts. */
		precision_t weight{1};
	};

	/**
	 * @brief Returns the place between several ones, each with its weight.
	 * @note Between two, the rotation goes along the shortest arc at a steady speed. A place whose weight goes to 0 leaves without a jump.
	 * @param places The places. The order counts for the rotation of three or more: keep it from a cycle to the next.
	 * @return std::optional< JointPose< precision_t > > Nothing when no weight is over 0.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	std::optional< JointPose< precision_t > >
	placeBetween (std::span< const WeightedPlace< precision_t > > places) noexcept
	{
		std::optional< JointPose< precision_t > > mixed;
		precision_t sum{0};

		for ( const auto & [place, weight] : places )
		{
			if ( !(weight > precision_t{0}) )
			{
				continue;
			}

			sum += weight;
			mixed = mixed.has_value() ? mixJointPose(*mixed, place, weight / sum) : place;
		}

		return mixed;
	}

	/**
	 * @brief Something that goes to a place at a pace: the camera behind a car, a drone that keeps its place.
	 * @note One per thing: it remembers where it is. With no lag and no limit it is there at once, to the bit.
	 * @note The same service as the camera lag of Unreal Engine 5's Spring Arm.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class PlaceFollower final
	{
		public:

			using Place = JointPose< precision_t >;

			/** @brief How it goes. */
			struct Paces final
			{
				/** @brief In units per second. */
				FollowPace< precision_t > position{.lag = 0, .fastest = 0};
				/** @brief In radians per second. */
				FollowPace< precision_t > rotation{.lag = 0, .fastest = 0};
			};

			/**
			 * @brief Moves it on.
			 * @param goal Where it goes. Its scale is taken at once.
			 * @param paces How it goes. Valid.
			 * @param seconds The time elapsed. Above 0.
			 * @return const Place & Where it is. The goal itself the first time.
			 */
			const Place &
			follow (const Place & goal, const Paces & paces, precision_t seconds) noexcept
			{
				if ( !m_present.has_value() )
				{
					m_present = goal;

					return *m_present;
				}

				auto & present = *m_present;

				const auto way = goal.translation - present.translation;
				const auto positionShare = shareCovered(way.length(), paces.position, seconds);

				present.translation = positionShare < precision_t{1} ? present.translation + (way * positionShare) : goal.translation;

				const auto rotationShare = shareCovered(angleOf(present.rotation.conjugated() * goal.rotation), paces.rotation, seconds);

				present.rotation = mixJointPose({.translation = {}, .rotation = present.rotation}, {.translation = {}, .rotation = goal.rotation}, rotationShare).rotation;
				present.scale = goal.scale;

				return present;
			}

			/**
			 * @brief Puts it on a place: it goes from there.
			 * @param place The place.
			 */
			void
			reset (const Place & place) noexcept
			{
				m_present = place;
			}

			/**
			 * @brief Forgets where it is: the next goal is taken at once, for what jumps from a scene to another.
			 */
			void
			forget () noexcept
			{
				m_present.reset();
			}

			/**
			 * @brief Returns where it is.
			 * @return const std::optional< Place > & Nothing before the first goal.
			 */
			[[nodiscard]]
			const std::optional< Place > &
			present () const noexcept
			{
				return m_present;
			}

		private:

			/**
			 * @brief Returns how far a rotation turns.
			 * @param turn The rotation. Of unit length.
			 * @return precision_t 0 to Pi.
			 */
			[[nodiscard]]
			static
			precision_t
			angleOf (const Math::Quaternion< precision_t > & turn) noexcept
			{
				return precision_t{2} * Math::arcTangent2(turn.complex().length(), std::abs(turn.real()));
			}

			std::optional< Place > m_present;
	};
}

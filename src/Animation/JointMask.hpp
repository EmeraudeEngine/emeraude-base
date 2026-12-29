/*
 * src/Animation/JointMask.hpp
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
#include <cstddef>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Joint.hpp"
#include "Skeleton.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief How much of an animation layer each joint of a skeleton takes: 0 leaves the joint to what is under the layer, 1
	 * gives it to the layer.
	 * @note Immutable, so one mask is shared by every character of a skeleton.
	 * @note A mask covers a whole BRANCH: from a joint to its children the weight never decreases. A joint of weight 0
	 * therefore has no ancestor over 0.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class JointMask final
	{
		public:

			/**
			 * @brief Builds the mask of a joint and of everything under it.
			 * @note The transition spreads the border over several joints down the branch: with 3, the named joint takes a
			 * third of the layer, its children two thirds, everything below the whole. For a torso, the twist between the
			 * legs and the arms is then shared by the spine instead of breaking at one joint.
			 * @param skeleton The skeleton.
			 * @param jointName The joint the branch starts at.
			 * @param transitionJoints Over how many joints the weight reaches 1. Default 1, a sharp border.
			 * @return std::optional< JointMask > Nothing when the skeleton is invalid, holds no such joint, or the transition is 0.
			 */
			[[nodiscard]]
			static
			std::optional< JointMask >
			fromBranch (const Skeleton< precision_t > & skeleton, const std::string & jointName, size_t transitionJoints = 1) noexcept
			{
				const auto branchIndex = skeleton.findJoint(jointName);

				if ( branchIndex == NoParent || transitionJoints == 0 || !skeleton.isValid() )
				{
					return std::nullopt;
				}

				const auto branch = static_cast< size_t >(branchIndex);

				/* How many joints down the branch each one is, the named joint being the first; 0 outside the branch. */
				std::vector< size_t > ranks(skeleton.jointCount(), 0);
				std::vector< precision_t > weights(skeleton.jointCount(), precision_t{0});

				/* NOTE: The parents come first (isValid()), so one pass is enough. */
				for ( size_t index = branch; index < ranks.size(); ++index )
				{
					if ( index == branch )
					{
						ranks[index] = 1;
					}
					else if ( const auto parentIndex = skeleton.joint(index).parentIndex; parentIndex != NoParent && ranks[static_cast< size_t >(parentIndex)] > 0 )
					{
						ranks[index] = ranks[static_cast< size_t >(parentIndex)] + 1;
					}

					weights[index] = static_cast< precision_t >(std::min(ranks[index], transitionJoints)) / static_cast< precision_t >(transitionJoints);
				}

				return JointMask{std::move(weights)};
			}

			/**
			 * @brief Returns the number of joints of the skeleton the mask was built for.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			jointCount () const noexcept
			{
				return m_weights.size();
			}

			/**
			 * @brief Returns the weight of a joint.
			 * @param index The index of the joint in the skeleton.
			 * @return precision_t In [0, 1]; 0 for a joint the skeleton does not have.
			 */
			[[nodiscard]]
			precision_t
			weight (size_t index) const noexcept
			{
				return index < m_weights.size() ? m_weights[index] : precision_t{0};
			}

		private:

			/**
			 * @brief Constructs a mask from its weights.
			 * @param weights One weight per joint.
			 */
			explicit
			JointMask (std::vector< precision_t > weights) noexcept
				: m_weights{std::move(weights)}
			{

			}

			std::vector< precision_t > m_weights;
	};

	using JointMaskF = JointMask< float >;
	using JointMaskD = JointMask< double >;
}

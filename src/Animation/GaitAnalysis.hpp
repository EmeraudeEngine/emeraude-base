/*
 * src/Animation/GaitAnalysis.hpp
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
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

/* Local inclusions. */
#include "AnimationClip.hpp"
#include "Joint.hpp"
#include "JointPose.hpp"
#include "Math/Vector.hpp"
#include "Skeleton.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief The two joints a character stands on, by name. For a quadruped, the two feet of one pair.
	 */
	struct FootJoints final
	{
		std::string left;
		std::string right;
	};

	/**
	 * @brief What the feet of a walk or a run clip do over one cycle.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct GaitCycle final
	{
		/** @brief When the left foot lands, as a phase (time / duration) in [0, 1). */
		precision_t leftContact{0};
		/** @brief When the right foot lands, as a phase in [0, 1). */
		precision_t rightContact{0};
		/**
		 * @brief The velocity the body must have for the feet not to slide, in the units of the skeleton per second: its
		 * length is the speed of the clip, its direction the way it walks. Horizontal.
		 */
		Math::Vector< 3, precision_t > velocity;
	};

	namespace GaitAnalysis
	{
		/** @brief How many instants of the cycle are looked at. */
		constexpr size_t SampleCount{128};

		/** @brief Under which share of its lift a foot is flat on the ground. */
		constexpr auto FlatShare{0.1};

		/** @brief Over which share of the speed of the ground a foot that goes back is down. */
		constexpr auto DownShare{0.5};

		/** @brief Under which share of the height of the character its feet travel too little to walk: a rest. */
		constexpr auto LeastTravel{0.05};

		/**
		 * @brief A foot at one instant of the cycle.
		 * @tparam precision_t Floating point type.
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		struct FootSample final
		{
			Math::Vector< 3, precision_t > position;
			/** @brief Along the ground. */
			Math::Vector< 3, precision_t > velocity;
		};

		/**
		 * @brief The motion of one foot over a cycle.
		 * @tparam precision_t Floating point type.
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		struct FootMotion final
		{
			/** @brief SampleCount instants, evenly spread over the cycle. */
			std::vector< FootSample< precision_t > > samples = std::vector< FootSample< precision_t > >(SampleCount);
			precision_t lowest{0};
			precision_t highest{0};
		};

		/**
		 * @brief Returns where a joint is in the character.
		 * @param skeleton The skeleton.
		 * @param pose The pose, one element per joint.
		 * @param index The joint.
		 * @pre The skeleton is valid, and `index` is one of its joints.
		 * @return Math::Vector< 3, precision_t >
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		[[nodiscard]]
		Math::Vector< 3, precision_t >
		jointPosition (const Skeleton< precision_t > & skeleton, const std::vector< JointPose< precision_t > > & pose, size_t index) noexcept
		{
			auto position = pose[index].translation;

			/* NOTE: A parent comes before its child (isValid()): the walk up ends. */
			for ( auto parentIndex = skeleton.joint(index).parentIndex; parentIndex != NoParent; parentIndex = skeleton.joint(static_cast< size_t >(parentIndex)).parentIndex )
			{
				const auto & parent = pose[static_cast< size_t >(parentIndex)];

				position = (parent.rotation * (position * parent.scale)) + parent.translation;
			}

			return position;
		}

		/**
		 * @brief Completes the motion of a foot from its positions: its velocities along the ground, round the cycle, and its
		 * heights.
		 * @param foot The foot.
		 * @param duration The length of the cycle, in seconds.
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		void
		complete (FootMotion< precision_t > & foot, precision_t duration) noexcept
		{
			const auto rate = static_cast< precision_t >(SampleCount) / (precision_t{2} * duration);

			foot.lowest = foot.samples.front().position[Math::Y];
			foot.highest = foot.lowest;

			for ( size_t index = 0; index < SampleCount; ++index )
			{
				const auto & after = foot.samples[(index + 1) % SampleCount].position;
				const auto & before = foot.samples[(index + SampleCount - 1) % SampleCount].position;
				auto & sample = foot.samples[index];

				sample.velocity = (after - before) * rate;
				sample.velocity[Math::Y] = precision_t{0};
				foot.lowest = std::min(foot.lowest, sample.position[Math::Y]);
				foot.highest = std::max(foot.highest, sample.position[Math::Y]);
			}
		}

		/**
		 * @brief Returns the speed of the ground: the one of the feet, along it, while they are flat.
		 * @note Their MEDIAN: the heel that lands and the toe that leaves are flat for an instant too.
		 * @param feet The two feet.
		 * @param backward The way the ground goes, a unit vector.
		 * @return precision_t 0 when no foot ever goes back flat.
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		[[nodiscard]]
		precision_t
		groundSpeed (const std::array< FootMotion< precision_t >, 2 > & feet, const Math::Vector< 3, precision_t > & backward) noexcept
		{
			std::vector< precision_t > speeds;
			speeds.reserve(SampleCount * feet.size());

			for ( const auto & foot : feet )
			{
				const auto flat = foot.lowest + ((foot.highest - foot.lowest) * static_cast< precision_t >(FlatShare));

				for ( const auto & sample : foot.samples )
				{
					const auto speed = Math::Vector< 3, precision_t >::dotProduct(sample.velocity, backward);

					if ( sample.position[Math::Y] <= flat && speed > precision_t{0} )
					{
						speeds.push_back(speed);
					}
				}
			}

			if ( speeds.empty() )
			{
				return precision_t{0};
			}

			const auto middle = std::next(speeds.begin(), static_cast< std::ptrdiff_t >(speeds.size() / 2));
			std::ranges::nth_element(speeds, middle);

			return *middle;
		}

		/**
		 * @brief Returns how far a foot travels along the ground over a cycle.
		 * @param foot The foot.
		 * @param backward The way the ground goes, a unit vector.
		 * @return precision_t
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		[[nodiscard]]
		precision_t
		travel (const FootMotion< precision_t > & foot, const Math::Vector< 3, precision_t > & backward) noexcept
		{
			auto least = Math::Vector< 3, precision_t >::dotProduct(foot.samples.front().position, backward);
			auto most = least;

			for ( const auto & sample : foot.samples )
			{
				const auto place = Math::Vector< 3, precision_t >::dotProduct(sample.position, backward);

				least = std::min(least, place);
				most = std::max(most, place);
			}

			return most - least;
		}

		/**
		 * @brief Returns the height of a character in a pose, from its lowest joint to its highest.
		 * @param skeleton The skeleton.
		 * @param pose The pose, one element per joint.
		 * @pre The skeleton is valid and has a joint.
		 * @return precision_t
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		[[nodiscard]]
		precision_t
		height (const Skeleton< precision_t > & skeleton, const std::vector< JointPose< precision_t > > & pose) noexcept
		{
			auto lowest = jointPosition(skeleton, pose, 0)[Math::Y];
			auto highest = lowest;

			for ( size_t index = 1; index < pose.size(); ++index )
			{
				const auto place = jointPosition(skeleton, pose, index)[Math::Y];

				lowest = std::min(lowest, place);
				highest = std::max(highest, place);
			}

			return highest - lowest;
		}

		/**
		 * @brief Returns when a foot lands: the beginning of the longest time it goes back with the ground.
		 * @param foot The foot.
		 * @param backward The way the ground goes, a unit vector.
		 * @param speed The speed of the ground.
		 * @return std::optional< precision_t > A phase in [0, 1). Nothing when it never goes back, or always does.
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		[[nodiscard]]
		std::optional< precision_t >
		landing (const FootMotion< precision_t > & foot, const Math::Vector< 3, precision_t > & backward, precision_t speed) noexcept
		{
			const auto threshold = speed * static_cast< precision_t >(DownShare);

			const auto speedAt = [&foot, &backward] (size_t index) {
				return Math::Vector< 3, precision_t >::dotProduct(foot.samples[index % SampleCount].velocity, backward);
			};

			size_t longest = 0;
			precision_t contact{0};

			for ( size_t index = 0; index < SampleCount; ++index )
			{
				const auto before = speedAt(index + SampleCount - 1);
				const auto now = speedAt(index);

				if ( before >= threshold || now < threshold )
				{
					continue;
				}

				size_t length = 1;

				while ( length < SampleCount && speedAt(index + length) >= threshold )
				{
					++length;
				}

				if ( length > longest )
				{
					/* Between the two instants, where the threshold is crossed. */
					const auto crossed = (threshold - before) / (now - before);
					const auto phase = (static_cast< precision_t >(index) - precision_t{1} + crossed) / static_cast< precision_t >(SampleCount);

					longest = length;
					contact = phase < precision_t{0} ? phase + precision_t{1} : phase;
				}
			}

			if ( longest == 0 )
			{
				return std::nullopt;
			}

			return contact;
		}
	}

	/**
	 * @brief Finds when each foot lands in a looping walk or run made IN PLACE, and how fast its ground goes by.
	 *
	 * A foot on the ground goes back with it, at the speed of the walk; in the air it comes forward again. The foot is
	 * down while it goes back faster than half the speed of the ground, and it lands when that begins. The ground speed is
	 * the one the foot has around the middle of its stance, where it is flat: the heel that lands and the toe that leaves
	 * move otherwise.
	 *
	 * @note It evaluates the whole clip many times: to call once per clip, at load, never per frame.
	 * @param clip The clip. Its root must not travel (a root motion hides the way the feet go back).
	 * @param skeleton The skeleton. Its up axis is +Y.
	 * @param feet The two joints.
	 * @return std::optional< GaitCycle< precision_t > > Nothing when the skeleton is invalid or lacks one of the joints, the
	 * clip has no duration, or its feet do not walk (a rest).
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	std::optional< GaitCycle< precision_t > >
	analyzeGait (const AnimationClip< precision_t > & clip, const Skeleton< precision_t > & skeleton, const FootJoints & feet) noexcept
	{
		using namespace GaitAnalysis;

		using Vector = Math::Vector< 3, precision_t >;

		const std::array< int32_t, 2 > joints{skeleton.findJoint(feet.left), skeleton.findJoint(feet.right)};

		if ( joints[0] == NoParent || joints[1] == NoParent || !skeleton.isValid() || !(clip.duration() > precision_t{0}) )
		{
			return std::nullopt;
		}

		std::array< FootMotion< precision_t >, 2 > motions{};
		std::vector< JointPose< precision_t > > pose(skeleton.jointCount());
		const std::span< JointPose< precision_t > > writable{pose};

		for ( size_t index = 0; index < SampleCount; ++index )
		{
			sampleClipPose(clip, skeleton, clip.duration() * static_cast< precision_t >(index) / static_cast< precision_t >(SampleCount), writable);

			motions[0].samples[index].position = jointPosition(skeleton, pose, static_cast< size_t >(joints[0]));
			motions[1].samples[index].position = jointPosition(skeleton, pose, static_cast< size_t >(joints[1]));
		}

		/* The way the ground goes: the one the feet follow when they are low. Over a cycle their velocities add up to nothing,
		 * so what is left once each one is weighted by how low the foot is, is what they do near the ground. */
		Vector backward;

		for ( auto & motion : motions )
		{
			complete(motion, clip.duration());

			for ( const auto & sample : motion.samples )
			{
				backward += sample.velocity * (motion.highest - sample.position[Math::Y]);
			}
		}

		if ( !(backward.length() > precision_t{0}) )
		{
			return std::nullopt;
		}

		backward = backward.normalized();

		const auto least = height(skeleton, pose) * static_cast< precision_t >(LeastTravel);
		const auto speed = groundSpeed(motions, backward);

		/* NOTE: Written so that a value that is not a number fails. */
		if ( !(speed > precision_t{0}) || !(travel(motions[0], backward) >= least) || !(travel(motions[1], backward) >= least) )
		{
			return std::nullopt;
		}

		const auto left = landing(motions[0], backward, speed);
		const auto right = landing(motions[1], backward, speed);

		if ( !left.has_value() || !right.has_value() )
		{
			return std::nullopt;
		}

		return GaitCycle< precision_t >{.leftContact = *left, .rightContact = *right, .velocity = backward * -speed};
	}
}

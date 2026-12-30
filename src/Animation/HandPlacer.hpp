/*
 * src/Animation/HandPlacer.hpp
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
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <span>
#include <type_traits>

/* Local inclusions. */
#include "JointPose.hpp"
#include "LimbReach.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "Skeleton.hpp"
#include "SkeletonRig.hpp"
#include "StaticVector.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief How the hands of a character are placed. Lengths are shares of its arm: the same for a giant and for a child.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct HandPlacementSettings final
	{
		/** @brief How far from the shoulder a hand holds: beyond, the arm would be straight, and the hand lets go. */
		precision_t farthest{static_cast< precision_t >(0.985)};
		/** @brief Within which distance it comes back to what it let go. Under `farthest`: a grip at the limit is not taken and let go in turns. */
		precision_t comeback{static_cast< precision_t >(0.93)};
		/** @brief How far a grip goes in one cycle and is still the same one: beyond, the hand travels to it. */
		precision_t leap{static_cast< precision_t >(0.25)};
		/** @brief How much of the roll of the hand its forearm takes: a wrist does not roll, the two bones of the forearm do. */
		precision_t forearmShare{static_cast< precision_t >(0.5)};
		/** @brief How long a hand takes to let go of what is out of reach, in seconds. */
		precision_t letGo{static_cast< precision_t >(0.25)};
	};

	/**
	 * @brief Puts the hands of a character on what they hold, whatever its clips do.
	 *
	 * A GRIP is where the centre of the palm goes and how the palm is turned there. It is either on a joint of the character, for a weapon it
	 * carries: the second hand on the handle of a sword the first one holds, both hands on a rifle held by the chest; or in the world, for a
	 * lever, a rail, a wall. The shoulder and the elbow follow, the elbow in the plane the clip bends it in. The wrist bends within its limit,
	 * and the forearm takes its share of the roll of the hand.
	 *
	 * A hand comes to its grip and leaves it over a fade. Out of reach, it lets go smoothly, and comes back once the grip is well within reach.
	 *
	 * To call once per cycle, after everything that moves the shoulders: the feet, the gaze.
	 *
	 * @note One per character: it remembers what its hands hold.
	 * @note The same service as the Two Bone IK of Unreal Engine 5 with an effector on a weapon, and as Unity's Two Bone IK Constraint with
	 * its Twist Correction; written from what they do, not from their code.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class HandPlacer final
	{
		public:

			using Vector = Math::Vector< 3, precision_t >;
			using Rotation = Math::Quaternion< precision_t >;
			using Pose = JointPose< precision_t >;

			/** @brief What a palm is put on: +Z along the fingers, +Y to the thumb side. */
			struct Grip final
			{
				/** @brief The joint the grip is on. Nothing for a grip in the world. */
				std::optional< size_t > joint;
				/** @brief The place that is held, from the joint and along its axes, or in the world. In the unit of the world in both cases. */
				Vector position;
				/** @brief The orientation of the palm, in the joint or in the world. Of unit length. */
				Rotation rotation;
				/** @brief How far in front of the bones of the palm that place is: the flesh, and the radius of a handle whose axis is held. In the
				 * unit of the world. */
				precision_t depth{0};
				/** @brief Whether the hand may be anywhere around the thumb axis, as on a round handle: it stays the nearest to the clip. */
				bool isRound{false};
			};

			/** @brief What a hand does. */
			struct Target final
			{
				/** @brief What it holds. Nothing for a hand of the clips. */
				std::optional< Grip > grip;
				/** @brief How long it takes to come to it, or to go back to the clips, in seconds. Above 0. */
				precision_t fade{static_cast< precision_t >(0.25)};
			};

			/**
			 * @brief Sets how the hands are placed.
			 * @param settings The settings. Every value above 0.
			 */
			void
			setSettings (const HandPlacementSettings< precision_t > & settings) noexcept
			{
				m_settings = settings;
			}

			/**
			 * @brief Returns how the hands are placed.
			 * @return const HandPlacementSettings< precision_t > &
			 */
			[[nodiscard]]
			const HandPlacementSettings< precision_t > &
			settings () const noexcept
			{
				return m_settings;
			}

			/**
			 * @brief Places the hands of a pose.
			 * @param skeleton The skeleton.
			 * @param rig Its joints.
			 * @param pose The pose to change: the joints of the arms alone. Untouched when no hand holds anything, nor comes back from it.
			 * @param body Where the character is in the world: its base, its orientation of unit length, its uniform scale.
			 * @param targets What each hand does, in the order of the arms of the rig.
			 * @param seconds The time elapsed since the last call. Above 0.
			 * @pre The rig was built from the skeleton, `pose` holds all its joints, `body` is finite with a scale above 0, the grips are finite, and
			 * their joints exist, none of them under the arm of the hand that holds it.
			 */
			void
			place (const Skeleton< precision_t > & skeleton, const SkeletonRig< precision_t > & rig, std::span< Pose > pose, const Pose & body, std::span< const Target > targets, precision_t seconds) noexcept
			{
				const auto arms = rig.arms();

				if ( targets.size() != arms.size() )
				{
					return;
				}

				/* NOTE: Never full: a rig has no more than MaxArms. */
				while ( m_states.size() < arms.size() )
				{
					m_states.push_back({});
				}

				/* A hand whose grip is on what the other one carries comes after it. */
				if ( arms.size() > 1 && isOnArm(skeleton, targets.front(), arms.back()) )
				{
					this->placeHand(skeleton, arms.back(), pose, body, targets.back(), m_states.back(), seconds);
					this->placeHand(skeleton, arms.front(), pose, body, targets.front(), m_states.front(), seconds);

					return;
				}

				for ( size_t index = 0; index < arms.size(); ++index )
				{
					this->placeHand(skeleton, arms[index], pose, body, targets[index], m_states[index], seconds);
				}
			}

			/**
			 * @brief Forgets what the hands were holding: they are those of the clips.
			 */
			void
			reset () noexcept
			{
				for ( auto & state : m_states )
				{
					state = {};
				}
			}

			/**
			 * @brief Returns how much of the correction of a hand is applied.
			 * @param index The arm, in the order of the rig.
			 * @return precision_t 0 to 1. 0 for an arm that does not exist.
			 */
			[[nodiscard]]
			precision_t
			weight (size_t index) const noexcept
			{
				return index < m_states.size() ? eased(m_states[index].progress) : Zero;
			}

			/**
			 * @brief Returns whether a hand holds its grip, or comes to it: there is one, and it is not out of reach.
			 * @param index The arm, in the order of the rig.
			 * @return bool False for an arm that does not exist.
			 */
			[[nodiscard]]
			bool
			isHolding (size_t index) const noexcept
			{
				return index < m_states.size() && m_states[index].isHolding;
			}

			/**
			 * @brief Returns how far the centre of a palm is from its grip.
			 * @param index The arm, in the order of the rig.
			 * @return precision_t In the unit of the world. 0 for a hand that has no grip, or an arm that does not exist.
			 */
			[[nodiscard]]
			precision_t
			gap (size_t index) const noexcept
			{
				return index < m_states.size() ? m_states[index].gap : Zero;
			}

		private:

			static constexpr precision_t Zero{0};
			static constexpr precision_t One{1};
			static constexpr precision_t Two{2};
			static constexpr precision_t Pi{std::numbers::pi_v< precision_t >};

			/** @brief What is remembered of a hand. */
			struct State final
			{
				/** @brief Where its palm goes, in the character. */
				Pose goal;
				/** @brief How far from there it was when it changed grip. */
				Pose offset;
				/** @brief What is left of that way, 1 to 0. */
				precision_t offsetLeft{0};
				/** @brief How far the fade is, 0 to 1. */
				precision_t progress{0};
				precision_t gap{0};
				/** @brief The joint of its grip. */
				std::optional< size_t > joint;
				bool isHolding{false};
			};

			/** @brief The hand seen from its forearm. */
			struct Wrist final
			{
				/** @brief The line of the forearm, from the elbow to the hand. Of unit length. */
				Vector axis;
				/** @brief The orientation of the hand. */
				Rotation rotation;
			};

			/**
			 * @brief Returns a share that leaves and arrives slowly.
			 * @param share The share, 0 to 1.
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			eased (precision_t share) noexcept
			{
				return share * share * (precision_t{3} - (Two * share));
			}

			/**
			 * @brief Returns whether the grip of a hand is on a joint of an arm, or on what hangs from it.
			 * @param skeleton The skeleton.
			 * @param target What the hand does.
			 * @param arm The arm.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isOnArm (const Skeleton< precision_t > & skeleton, const Target & target, const RigArm< precision_t > & arm) noexcept
			{
				return target.grip.has_value() && target.grip->joint.has_value() && isUnder(skeleton, {.joint = *target.grip->joint, .ancestor = arm.limb.upper});
			}

			/**
			 * @brief Returns where a palm goes, in the character.
			 * @param skeleton The skeleton.
			 * @param arm The arm.
			 * @param pose The pose.
			 * @param body Where the character is in the world.
			 * @param grip The grip.
			 * @return Pose
			 */
			[[nodiscard]]
			static
			Pose
			goalOf (const Skeleton< precision_t > & skeleton, const RigArm< precision_t > & arm, std::span< const Pose > pose, const Pose & body, const Grip & grip) noexcept
			{
				const auto scale = body.scale[Math::Y];

				Pose goal;

				if ( grip.joint.has_value() )
				{
					const auto carrier = jointInCharacter(skeleton, pose, *grip.joint);
					const auto rotation = carrier.rotation.normalized();

					goal.translation = carrier.translation + (rotation * (grip.position / scale));
					goal.rotation = (rotation * grip.rotation).normalized();
				}
				else
				{
					const auto toCharacter = body.rotation.conjugated();

					goal.translation = (toCharacter * (grip.position - body.translation)) / scale;
					goal.rotation = (toCharacter * grip.rotation).normalized();
				}

				if ( grip.isRound )
				{
					const Vector thumb{Zero, One, Zero};
					const auto palm = jointInCharacter(skeleton, pose, arm.limb.end).rotation.normalized() * arm.palmRotation;

					goal.rotation = (LimbReach::shortestRotation(palm * thumb, goal.rotation * thumb) * palm).normalized();
				}

				/* NOTE: With the fingers along +Z and the thumb along +Y, a left palm faces -X and a right one +X. */
				const Vector faced{arm.side == BodySide::Left ? -One : One, Zero, Zero};

				goal.translation -= goal.rotation * (faced * (grip.depth / scale));

				return goal;
			}

			/**
			 * @brief Returns where a palm is on its way from a grip to another one.
			 * @param state What is remembered of the hand.
			 * @return Pose Its goal, once it is there.
			 */
			[[nodiscard]]
			static
			Pose
			onTheWay (const State & state) noexcept
			{
				const auto left = mixJointPose(Pose{}, state.offset, eased(state.offsetLeft));

				return {.translation = state.goal.translation + left.translation, .rotation = (left.rotation * state.goal.rotation).normalized()};
			}

			/**
			 * @brief Takes the place of a grip for this cycle. Another grip than the one that was held is travelled to.
			 * @param state What is remembered of the hand.
			 * @param goal Where the palm goes, in the character.
			 * @param joint The joint of the grip.
			 * @param leap How far the same grip goes at most.
			 */
			static
			void
			follow (State & state, const Pose & goal, const std::optional< size_t > & joint, precision_t leap) noexcept
			{
				if ( state.progress > Zero && (state.joint != joint || (goal.translation - state.goal.translation).length() > leap) )
				{
					const auto shown = onTheWay(state);

					state.offset = {.translation = shown.translation - goal.translation, .rotation = (shown.rotation * goal.rotation.conjugated()).normalized()};
					state.offsetLeft = One;
				}

				state.goal = goal;
				state.joint = joint;
			}

			/**
			 * @brief Returns the hand whose palm is in a place.
			 * @param arm The arm.
			 * @param palm Where the palm is, in the character.
			 * @return Pose
			 */
			[[nodiscard]]
			static
			Pose
			handOf (const RigArm< precision_t > & arm, const Pose & palm) noexcept
			{
				const auto rotation = (palm.rotation * arm.palmRotation.conjugated()).normalized();

				return {.translation = palm.translation - (rotation * arm.palm), .rotation = rotation};
			}

			/**
			 * @brief Returns how far the palm of a hand is from where it goes, in the character.
			 * @param arm The arm.
			 * @param hand The hand, in the character.
			 * @param goal Where its palm goes.
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			gapOf (const RigArm< precision_t > & arm, const Pose & hand, const Pose & goal) noexcept
			{
				return (hand.translation + (hand.rotation.normalized() * arm.palm) - goal.translation).length();
			}

			/**
			 * @brief Returns how a hand is turned on its forearm.
			 * @param skeleton The skeleton.
			 * @param pose The pose.
			 * @param arm The arm.
			 * @return std::optional< Wrist > Nothing for a forearm that has no length.
			 */
			[[nodiscard]]
			static
			std::optional< Wrist >
			wristOf (const Skeleton< precision_t > & skeleton, std::span< const Pose > pose, const RigArm< precision_t > & arm) noexcept
			{
				const auto forearm = jointInCharacter(skeleton, pose, arm.limb.middle);
				const auto hand = jointInCharacter(skeleton, pose, arm.limb.end);
				const auto line = hand.translation - forearm.translation;

				if ( line.length() <= arm.length * static_cast< precision_t >(LimbReach::LeastBend) )
				{
					return std::nullopt;
				}

				const auto toForearm = forearm.rotation.normalized().conjugated();

				return Wrist{.axis = toForearm * line.normalized(), .rotation = (toForearm * hand.rotation).normalized()};
			}

			/**
			 * @brief Returns where the line of a forearm goes on, in its hand, seen from the forearm.
			 * @param arm The arm.
			 * @param wrist How the hand is turned on the forearm.
			 * @return Vector The line itself for a wrist that does not bend, however the hand is rolled. Of unit length.
			 */
			[[nodiscard]]
			static
			Vector
			lineInHand (const RigArm< precision_t > & arm, const Wrist & wrist) noexcept
			{
				return (wrist.rotation * arm.rest.conjugated()) * wrist.axis;
			}

			/**
			 * @brief Returns how far a wrist bends.
			 * @param arm The arm.
			 * @param wrist How the hand is turned on the forearm.
			 * @return precision_t In radians, 0 to Pi.
			 */
			[[nodiscard]]
			static
			precision_t
			bendOf (const RigArm< precision_t > & arm, const Wrist & wrist) noexcept
			{
				return Math::arcCosine(std::clamp(Vector::dotProduct(lineInHand(arm, wrist), wrist.axis), -One, One));
			}

			/**
			 * @brief Bends an arm for its hand to be somewhere, its wrist within its limit: beyond, the palm is in its place, turned less.
			 * @param skeleton The skeleton.
			 * @param arm The arm.
			 * @param pose The pose to change.
			 * @param placed Where the hand goes, in the character.
			 */
			static
			void
			bendArm (const Skeleton< precision_t > & skeleton, const RigArm< precision_t > & arm, std::span< Pose > pose, const Pose & placed) noexcept
			{
				const std::span< const Pose > current{pose};
				/* The elbow is a hinge of the arm: where it points is told by the arm. */
				const auto elbow = jointInCharacter(skeleton, current, arm.limb.upper).rotation.normalized() * arm.facing;
				const auto ofClip = wristOf(skeleton, current, arm);

				reachWithLimb(skeleton, pose, arm.limb, {.position = placed.translation, .rotation = placed.rotation, .bend = elbow}, arm.fold);

				const auto wrist = wristOf(skeleton, current, arm);

				if ( !ofClip.has_value() || !wrist.has_value() )
				{
					return;
				}

				/* NOTE: The limit is one of the correction: a clip that bends the wrist further is left at that. */
				const auto most = std::max(arm.wrist, bendOf(arm, *ofClip));
				const auto bend = bendOf(arm, *wrist);

				if ( bend <= most )
				{
					return;
				}

				const auto unbend = mixJointPose(Pose{}, Pose{.translation = {}, .rotation = LimbReach::shortestRotation(lineInHand(arm, *wrist), wrist->axis)}, (bend - most) / bend).rotation;
				const auto rotation = (jointInCharacter(skeleton, current, arm.limb.middle).rotation.normalized() * unbend * wrist->rotation).normalized();
				const auto palm = placed.translation + (placed.rotation * arm.palm);

				reachWithLimb(skeleton, pose, arm.limb, {.position = palm - (rotation * arm.palm), .rotation = rotation, .bend = elbow}, arm.fold);
			}

			/**
			 * @brief Gives a forearm its share of what the hand was rolled around it. The hand does not move.
			 * @param skeleton The skeleton.
			 * @param arm The arm.
			 * @param pose The pose to change.
			 * @param ofClip How the hand was turned on the forearm by the clips.
			 * @param share The share, 0 to 1.
			 */
			static
			void
			rollForearm (const Skeleton< precision_t > & skeleton, const RigArm< precision_t > & arm, std::span< Pose > pose, const Wrist & ofClip, precision_t share) noexcept
			{
				const std::span< const Pose > current{pose};
				const auto wrist = wristOf(skeleton, current, arm);

				if ( !wrist.has_value() )
				{
					return;
				}

				const auto change = wrist->rotation * ofClip.rotation.conjugated();
				auto roll = Two * Math::arcTangent2(Vector::dotProduct(change.complex(), wrist->axis), change.real());

				if ( std::abs(roll) > Pi )
				{
					roll -= std::copysign(Two * Pi, roll);
				}

				/* NOTE: Half a turn is as far one way as the other: the share comes back to nothing there, instead of jumping from a side to
				 * the other. */
				const auto half = std::copysign(std::min(std::abs(roll), Two * (Pi - std::abs(roll))), roll) * share / Two;
				const auto forearm = jointInCharacter(skeleton, current, arm.limb.middle).rotation.normalized();
				const auto hand = jointInCharacter(skeleton, current, arm.limb.end).rotation.normalized();

				LimbReach::orient(skeleton, pose, arm.limb.middle, (forearm * Rotation{wrist->axis * Math::sine(half), Math::cosine(half)}).normalized());
				LimbReach::orient(skeleton, pose, arm.limb.end, hand);
			}

			/**
			 * @brief Places a hand of a pose.
			 * @param skeleton The skeleton.
			 * @param arm The arm.
			 * @param pose The pose to change.
			 * @param body Where the character is in the world.
			 * @param target What the hand does.
			 * @param state What is remembered of it.
			 * @param seconds The time elapsed since the last call.
			 */
			void
			placeHand (const Skeleton< precision_t > & skeleton, const RigArm< precision_t > & arm, std::span< Pose > pose, const Pose & body, const Target & target, State & state, precision_t seconds) const noexcept
			{
				const std::span< const Pose > current{pose};
				const auto hand = jointInCharacter(skeleton, current, arm.limb.end);
				const auto handRotation = hand.rotation.normalized();

				if ( target.grip.has_value() )
				{
					follow(state, goalOf(skeleton, arm, current, body, *target.grip), target.grip->joint, arm.length * m_settings.leap);

					const auto distance = (handOf(arm, state.goal).translation - jointInCharacter(skeleton, current, arm.limb.upper).translation).length();

					state.isHolding = distance <= arm.length * (state.isHolding ? m_settings.farthest : m_settings.comeback);
				}
				else
				{
					state.isHolding = false;
				}

				const auto fade = state.isHolding || !target.grip.has_value() ? target.fade : m_settings.letGo;

				state.progress = state.isHolding ? std::min(state.progress + (seconds / fade), One) : std::max(state.progress - (seconds / fade), Zero);
				state.offsetLeft = std::max(state.offsetLeft - (seconds / target.fade), Zero);

				if ( state.progress > Zero )
				{
					const auto ofClip = wristOf(skeleton, current, arm);

					bendArm(skeleton, arm, pose, mixJointPose(Pose{.translation = hand.translation, .rotation = handRotation}, handOf(arm, onTheWay(state)), eased(state.progress)));

					if ( ofClip.has_value() )
					{
						rollForearm(skeleton, arm, pose, *ofClip, m_settings.forearmShare);
					}
				}
				else
				{
					state.offsetLeft = Zero;
				}

				state.gap = target.grip.has_value() ? gapOf(arm, jointInCharacter(skeleton, current, arm.limb.end), state.goal) * body.scale[Math::Y] : Zero;
			}

			HandPlacementSettings< precision_t > m_settings;
			StaticVector< State, SkeletonRig< precision_t >::MaxArms > m_states;
	};

	using HandPlacerF = HandPlacer< float >;
	using HandPlacerD = HandPlacer< double >;
}

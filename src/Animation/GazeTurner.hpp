/*
 * src/Animation/GazeTurner.hpp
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
#include "Follower.hpp"
#include "JointPose.hpp"
#include "LimbReach.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/TwistAngle.hpp"
#include "Math/Vector.hpp"
#include "Skeleton.hpp"
#include "SkeletonRig.hpp"
#include "StaticVector.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief The way something looks: two angles from the way the character faces, in radians.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct GazeAngles final
	{
		/** @brief To its left. Under 0 to its right. */
		precision_t turn{0};
		/** @brief Upward. Under 0 downward. */
		precision_t tilt{0};
	};

	/**
	 * @brief How a character turns its head. Times in seconds, angles in radians.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct GazeSettings final
	{
		/** @brief How long the head takes to go from a target to another one. */
		precision_t settling{static_cast< precision_t >(0.2)};
		/** @brief How far beyond what the joints allow a target is still watched, the head at its limit: 20 degrees. */
		precision_t patience{static_cast< precision_t >(0.35)};
		/** @brief How far within it a target that was given up must come back to be watched again: 10 degrees. */
		precision_t comeback{static_cast< precision_t >(0.17)};
		/** @brief The fastest a target goes round the character without having jumped, per second. */
		precision_t fastest{6};
	};

	/**
	 * @brief Turns the head of a character toward a place of the world, its neck and its back taking their share, whatever its clips do.
	 *
	 * The head POINTS at the target: a torso that twists under a blow leaves the eyes on the opponent. A target out of reach is
	 * watched at the limit for a while, then given up without a jump; it is watched again when it comes back well within reach. So a target that
	 * goes round the back of the character never throws the head from a shoulder to the other.
	 *
	 * The limits are those of the joints together, counted from the joint they hang from. They bound what is asked of the head, never the clip:
	 * a head the clip turns further is left at that.
	 *
	 * @note One per character: it remembers where the character was looking.
	 * @note It changes the joints of SkeletonRig::gaze() alone, none of which carries a leg: before or after FootPlacer, but after it the height of
	 * the head is the real one.
	 * @note The same service as Unreal Engine 5's Look At and Unity's Animator.SetLookAtPosition(); both turn the head to its limit and keep it there.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class GazeTurner final
	{
		public:

			using Vector = Math::Vector< 3, precision_t >;
			using Rotation = Math::Quaternion< precision_t >;
			using Pose = JointPose< precision_t >;
			using Angles = GazeAngles< precision_t >;

			/** @brief What the character looks at. */
			struct Target final
			{
				/** @brief The place, in the world. Nothing for a character that looks where its clips make it look. */
				std::optional< Vector > place;
				/** @brief How long the head takes to come to it, or to go back to the clips, in seconds. Above 0. */
				precision_t fade{static_cast< precision_t >(0.25)};
			};

			/**
			 * @brief Sets how the head turns.
			 * @param settings The settings. Every value above 0.
			 */
			void
			setSettings (const GazeSettings< precision_t > & settings) noexcept
			{
				m_settings = settings;
			}

			/**
			 * @brief Returns how the head turns.
			 * @return const GazeSettings< precision_t > &
			 */
			[[nodiscard]]
			const GazeSettings< precision_t > &
			settings () const noexcept
			{
				return m_settings;
			}

			/**
			 * @brief Turns the head of a pose.
			 * @param skeleton The skeleton.
			 * @param rig Its joints.
			 * @param pose The pose to change: the joints of the gaze alone. Untouched when there is nothing to look at, nor to come back from.
			 * @param body Where the character is in the world: its base, its orientation of unit length, its uniform scale.
			 * @param target What it looks at.
			 * @param seconds The time elapsed since the last call. Above 0.
			 * @pre The rig was built from the skeleton, `pose` holds all its joints, `body` is finite with a scale above 0, and the place is finite.
			 */
			void
			turn (const Skeleton< precision_t > & skeleton, const SkeletonRig< precision_t > & rig, std::span< Pose > pose, const Pose & body, const Target & target, precision_t seconds) noexcept
			{
				const auto & gaze = rig.gaze();

				if ( gaze.joints.empty() || (!target.place.has_value() && m_weight.value() <= Zero) )
				{
					this->reset();

					return;
				}

				const auto head = jointInCharacter(skeleton, std::span< const Pose >{pose}, gaze.joints.back().index);

				this->watch(gaze, wayTo(target.place, body, head.translation), body, seconds);

				const auto weight = m_weight.follow({.value = m_isWatching ? One : Zero}, {.seconds = seconds, .settling = target.fade});

				if ( !m_isWatching && weight < Negligible )
				{
					this->reset();

					return;
				}

				/* From here on, everything is seen from the joint the gaze hangs from. */
				const auto base = (jointInCharacter(skeleton, std::span< const Pose >{pose}, gaze.base).rotation.normalized() * gaze.baseRest.conjugated()).normalized();
				const auto ofClip = anglesOf(base.conjugated() * (head.rotation.normalized() * gaze.ahead));
				auto wanted = anglesOf(base.conjugated() * wayOf({.turn = m_turn.value(), .tilt = m_tilt.value()}));

				/* The side is the one the character sees the target on. Hips that a clip turns away from it have it behind them: the head stays at its
				 * limit on that side, it does not go round by the other one. */
				const auto carried = Math::twistAbout(base, Math::Y);
				const auto expected = m_turn.value() - carried;
				const auto astray = std::remainder(wanted.turn - expected, precision_t{2} * std::numbers::pi_v< precision_t >);

				wanted.turn = expected + astray;

				/* NOTE: Hips that turned their back to where the character faces, or that are upside down, have no side either. */
				const auto amount = std::clamp(weight, Zero, One) * sideOf(ofClip) * sideOf({.turn = carried, .tilt = wanted.tilt}) * sideOf({.turn = astray, .tilt = Zero});

				m_correction = {
					.turn = amount * (within(wanted.turn, gaze.turn, ofClip.turn) - ofClip.turn),
					.tilt = amount * (within(wanted.tilt, gaze.tilt, ofClip.tilt) - ofClip.tilt)
				};

				this->share(skeleton, gaze, pose, base, ofClip);
			}

			/**
			 * @brief Forgets where the character was looking: its head is that of the clips.
			 */
			void
			reset () noexcept
			{
				m_turn.reset(Zero);
				m_tilt.reset(Zero);
				m_weight.reset(Zero);
				m_former.reset();
				m_correction = {};
				m_isWatching = false;
			}

			/**
			 * @brief Returns how much of the correction is applied.
			 * @return precision_t 0 to 1.
			 */
			[[nodiscard]]
			precision_t
			weight () const noexcept
			{
				return std::clamp(m_weight.value(), Zero, One);
			}

			/**
			 * @brief Returns whether the target is watched: there is one, and it is not out of reach.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isWatching () const noexcept
			{
				return m_isWatching;
			}

			/**
			 * @brief Returns how far the head is turned from its clip.
			 * @return const Angles &
			 */
			[[nodiscard]]
			const Angles &
			correction () const noexcept
			{
				return m_correction;
			}

		private:

			static constexpr precision_t Zero{0};
			static constexpr precision_t One{1};

			/** @brief The weight under which what is left of the correction is not seen: a tenth of a degree out of ninety. */
			static constexpr precision_t Negligible{static_cast< precision_t >(0.001)};

			/** @brief Under which distance a target is in the head, as a share of its distance to the base of the character. */
			static constexpr precision_t Nearest{static_cast< precision_t >(0.05)};

			/** @brief What is remembered of the cycle before. */
			struct Former final
			{
				/** @brief Where the target was seen. */
				Angles target;
				/** @brief The way the character faced in the world. */
				precision_t heading{0};
			};

			/**
			 * @brief Returns the angles of a direction.
			 * @param way The direction. Not null.
			 * @return Angles
			 */
			[[nodiscard]]
			static
			Angles
			anglesOf (const Vector & way) noexcept
			{
				return {
					.turn = Math::arcTangent2(way[Math::X], way[Math::Z]),
					.tilt = Math::arcTangent2(way[Math::Y], std::sqrt((way[Math::X] * way[Math::X]) + (way[Math::Z] * way[Math::Z])))
				};
			}

			/**
			 * @brief Returns the orientation of a head that looks some way, level.
			 * @param angles The way.
			 * @return Rotation
			 */
			[[nodiscard]]
			static
			Rotation
			rotationOf (const Angles & angles) noexcept
			{
				Rotation turn;
				Rotation tilt;

				return turn.fromAngleAxis(angles.turn, {0, 1, 0}) * tilt.fromAngleAxis(-angles.tilt, {1, 0, 0});
			}

			/**
			 * @brief Returns the direction of two angles.
			 * @param angles The angles.
			 * @return Vector Of unit length.
			 */
			[[nodiscard]]
			static
			Vector
			wayOf (const Angles & angles) noexcept
			{
				return rotationOf(angles) * Vector{0, 0, 1};
			}

			/**
			 * @brief Returns the way to the target, seen from the head, in the character.
			 * @param place The target, in the world.
			 * @param body Where the character is.
			 * @param head Where its head is, in the character.
			 * @return std::optional< Angles > Nothing without a target, or for one that is in the head.
			 */
			[[nodiscard]]
			static
			std::optional< Angles >
			wayTo (const std::optional< Vector > & place, const Pose & body, const Vector & head) noexcept
			{
				if ( !place.has_value() )
				{
					return std::nullopt;
				}

				const auto way = ((body.rotation.conjugated() * (*place - body.translation)) / body.scale[Math::Y]) - head;

				if ( way.length() <= head.length() * Nearest )
				{
					return std::nullopt;
				}

				return anglesOf(way);
			}

			/**
			 * @brief Returns an angle within what is allowed, and within what the clip does already.
			 * @param angle The angle.
			 * @param most The most, on both sides.
			 * @param ofClip That of the clip.
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			within (precision_t angle, precision_t most, precision_t ofClip) noexcept
			{
				return std::clamp(angle, std::min(-most, ofClip), std::max(most, ofClip));
			}

			/**
			 * @brief Returns how much a direction has a side: straight up, straight down and straight behind it has none, and the head would spin.
			 * @note A head the clip throws back beyond the vertical looks behind: its left and its right are exchanged.
			 * @param angles The direction.
			 * @return precision_t 1 under 75 degrees of tilt and 140 of turn, 0 over 85 of tilt or 170 of turn.
			 */
			[[nodiscard]]
			static
			precision_t
			sideOf (const Angles & angles) noexcept
			{
				constexpr auto FirstTilt{static_cast< precision_t >(1.31)};
				constexpr auto LastTilt{static_cast< precision_t >(1.48)};
				constexpr auto FirstTurn{static_cast< precision_t >(2.44)};
				constexpr auto LastTurn{static_cast< precision_t >(2.97)};

				return std::clamp((LastTilt - std::abs(angles.tilt)) / (LastTilt - FirstTilt), Zero, One) * std::clamp((LastTurn - std::abs(angles.turn)) / (LastTurn - FirstTurn), Zero, One);
			}

			/**
			 * @brief Follows the target, or gives it up.
			 * @param gaze What turns.
			 * @param seen Where the target is seen, nothing for none.
			 * @param body Where the character is.
			 * @param seconds The time elapsed.
			 */
			void
			watch (const RigGaze< precision_t > & gaze, const std::optional< Angles > & seen, const Pose & body, precision_t seconds) noexcept
			{
				const auto facing = body.rotation * Vector{0, 0, 1};
				const auto heading = Math::arcTangent2(facing[Math::X], facing[Math::Z]);

				/* NOTE: Easier to go on watching than to start: a target at the limit does not make the head hesitate. */
				const auto margin = m_isWatching ? m_settings.patience : -m_settings.comeback;

				m_isWatching = seen.has_value() && std::abs(seen->turn) <= gaze.turn + margin && std::abs(seen->tilt) <= gaze.tilt + margin;

				if ( !m_isWatching )
				{
					/* The head goes back to the clips from where it is: it turns with the character meanwhile. */
					m_former.reset();

					return;
				}

				if ( m_weight.value() <= Zero )
				{
					m_turn.reset(seen->turn);
					m_tilt.reset(seen->tilt);
				}
				else if ( m_former.has_value() )
				{
					/* The eyes stay on the world while the character turns under them. */
					const auto turned = std::remainder(heading - m_former->heading, std::numbers::pi_v< precision_t > * precision_t{2});

					m_turn.shift(-turned);

					const auto step = FollowStep< precision_t >{.seconds = seconds, .settling = m_settings.settling};
					const auto speed = [this, seconds] (precision_t change) {
						const auto value = change / seconds;

						/* NOTE: Faster than any target: it is another one. */
						return std::abs(value) <= m_settings.fastest ? value : Zero;
					};

					m_turn.follow({.value = seen->turn, .speed = speed(seen->turn - m_former->target.turn + turned)}, step);
					m_tilt.follow({.value = seen->tilt, .speed = speed(seen->tilt - m_former->target.tilt)}, step);
				}
				else
				{
					const auto step = FollowStep< precision_t >{.seconds = seconds, .settling = m_settings.settling};

					m_turn.follow({.value = seen->turn}, step);
					m_tilt.follow({.value = seen->tilt}, step);
				}

				m_former = Former{.target = *seen, .heading = heading};
			}

			/**
			 * @brief Shares the correction between the joints, each one within its own limits.
			 * @param skeleton The skeleton.
			 * @param gaze The joints.
			 * @param pose The pose to change.
			 * @param base How the joint they hang from is turned, from the bind pose.
			 * @param ofClip Where the clip looks, seen from that joint.
			 */
			void
			share (const Skeleton< precision_t > & skeleton, const RigGaze< precision_t > & gaze, std::span< Pose > pose, const Rotation & base, const Angles & ofClip) const noexcept
			{
				StaticVector< Rotation, RigGaze< precision_t >::MaxJoints > rotations;

				/* NOTE: Read before any of them turns: each one carries the next. */
				for ( const auto & joint : gaze.joints )
				{
					rotations.push_back(jointInCharacter(skeleton, std::span< const Pose >{pose}, joint.index).rotation.normalized());
				}

				/* A head that looks where the clip looks, taken back to the character. */
				const auto fromClip = (base * rotationOf(ofClip)).conjugated();

				for ( size_t index = 0; index < gaze.joints.size(); ++index )
				{
					const auto & joint = gaze.joints[index];
					const auto angles = Angles{.turn = ofClip.turn + (m_correction.turn * joint.turnShare), .tilt = ofClip.tilt + (m_correction.tilt * joint.tiltShare)};

					LimbReach::orient(skeleton, pose, joint.index, (base * rotationOf(angles) * fromClip * rotations[index]).normalized());
				}
			}

			GazeSettings< precision_t > m_settings;
			SpringFollower< precision_t > m_turn;
			SpringFollower< precision_t > m_tilt;
			SpringFollower< precision_t > m_weight;
			std::optional< Former > m_former;
			Angles m_correction;
			bool m_isWatching{false};
	};

	using GazeTurnerF = GazeTurner< float >;
	using GazeTurnerD = GazeTurner< double >;
}

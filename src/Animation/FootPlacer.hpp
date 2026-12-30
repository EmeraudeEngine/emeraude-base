/*
 * src/Animation/FootPlacer.hpp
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
#include <limits>
#include <optional>
#include <span>
#include <type_traits>

/* Local inclusions. */
#include "GroundPoint.hpp"
#include "Joint.hpp"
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
	 * @brief How a value that follows another one is moved on.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct FollowStep final
	{
		/** @brief The time elapsed, in seconds. Above 0. */
		precision_t seconds{1};
		/** @brief How long it takes to settle on a new value, in seconds: each follower says what is left by then. Above 0. */
		precision_t settling{1};
	};

	/**
	 * @brief A value that follows another one: without any lag when it goes at a steady speed, smoothly when it jumps.
	 * @note The double exponential smoothing of R. G. Brown (1956), which is the critically damped alpha-beta filter: a body that climbs a
	 * slope is followed exactly, the steps of a stair become a slope. It overshoots a lone jump by 13 %.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class SteadyFollower final
	{
		public:

			/**
			 * @brief Puts it on a value, at rest.
			 * @param value The value.
			 */
			void
			reset (precision_t value) noexcept
			{
				m_value = value;
				m_speed = precision_t{0};
			}

			/**
			 * @brief Moves it on.
			 * @param target The value it follows.
			 * @param step The time elapsed, and how long it takes to forget a jump: the time constant.
			 * @return precision_t Where it is.
			 */
			precision_t
			follow (precision_t target, const FollowStep< precision_t > & step) noexcept
			{
				const auto [seconds, settling] = step;
				const auto kept = Math::exponential(-seconds / settling);
				const auto expected = m_value + (m_speed * seconds);
				const auto error = target - expected;

				m_value = expected + ((precision_t{1} - (kept * kept)) * error);
				m_speed += (precision_t{1} - kept) * (precision_t{1} - kept) * error / seconds;

				return m_value;
			}

			/**
			 * @brief Returns where it is.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			value () const noexcept
			{
				return m_value;
			}

			/**
			 * @brief Returns how fast it goes.
			 * @return precision_t Per second.
			 */
			[[nodiscard]]
			precision_t
			speed () const noexcept
			{
				return m_speed;
			}

		private:

			precision_t m_value{0};
			precision_t m_speed{0};
	};

	/**
	 * @brief What a SpringFollower follows.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct SteadyTarget final
	{
		precision_t value{0};
		/** @brief How fast it goes, per second. 0 for a target that jumps from a value to another. */
		precision_t speed{0};
	};

	/**
	 * @brief A value pulled to another one by a critically damped spring: its SPEED never jumps, and it does not overshoot from rest.
	 * @note The exact solution of the spring over the time elapsed: the same way whatever the frame rate. Told how fast its target goes, it
	 * follows it without any lag.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class SpringFollower final
	{
		public:

			/**
			 * @brief Puts it on a value, at rest.
			 * @param value The value.
			 */
			void
			reset (precision_t value) noexcept
			{
				m_value = value;
				m_speed = precision_t{0};
			}

			/**
			 * @brief Moves it on.
			 * @param target The value it follows, and how fast that one goes.
			 * @param step The time elapsed, and how long it takes to cover most of a jump: after twice that time, 9 % of it is left.
			 * @return precision_t Where it is.
			 */
			precision_t
			follow (const SteadyTarget< precision_t > & target, const FollowStep< precision_t > & step) noexcept
			{
				const auto [seconds, settling] = step;
				const auto stiffness = precision_t{2} / settling;
				const auto kept = Math::exponential(-stiffness * seconds);
				const auto gap = m_value + (target.speed * seconds) - target.value;
				const auto pull = ((m_speed - target.speed) + (stiffness * gap)) * seconds;

				m_value = target.value + ((gap + pull) * kept);
				m_speed = target.speed + ((m_speed - target.speed - (stiffness * pull)) * kept);

				return m_value;
			}

			/**
			 * @brief Returns where it is.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			value () const noexcept
			{
				return m_value;
			}

		private:

			precision_t m_value{0};
			precision_t m_speed{0};
	};

	/**
	 * @brief How the feet of a character are placed. Lengths are shares of its leg: the same for a giant and for a fox.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct FootPlacementSettings final
	{
		/** @brief How far above and under the base of the body the ground is looked for. */
		precision_t search{static_cast< precision_t >(0.6)};
		/** @brief How high a foot may be and still be down. */
		precision_t downHeight{static_cast< precision_t >(0.05)};
		/** @brief How high a foot is when it no longer leans with the ground. */
		precision_t levelHeight{static_cast< precision_t >(0.2)};
		/** @brief How far a foot that is held may be from where the clip puts it: beyond, it is let go. */
		precision_t holdReach{static_cast< precision_t >(0.25)};
		/** @brief Under which speed over the ground a foot is down, in leg lengths per second. */
		precision_t downSpeed{static_cast< precision_t >(0.4)};
		/** @brief The most a foot leans with the ground, as a cosine: 40 degrees. */
		precision_t steepestCosine{static_cast< precision_t >(0.766)};
		/** @brief How far the heel rises around the ball for a leg to reach its ground, in radians: 35 degrees. */
		precision_t heelRise{static_cast< precision_t >(0.61)};
		/** @brief How long the body takes to settle on a higher ground, in seconds: a step of a stair. */
		precision_t riseSettling{static_cast< precision_t >(0.2)};
		/** @brief How long it takes to settle on a lower one. Shorter: until then the lower foot does not reach its ground. */
		precision_t fallSettling{static_cast< precision_t >(0.12)};
		/** @brief How long a foot takes to settle on a higher ground, in seconds. The shortest: until then it is in the step. */
		precision_t footRiseSettling{static_cast< precision_t >(0.05)};
		/** @brief How long it takes to settle on a lower one, in seconds. */
		precision_t footFallSettling{static_cast< precision_t >(0.08)};
		/** @brief How long it takes to lean with a new slope, in seconds. */
		precision_t leanSettling{static_cast< precision_t >(0.04)};
		/** @brief How long a foot that is let go takes to get back to the clip, in seconds. */
		precision_t releaseSettling{static_cast< precision_t >(0.08)};
		/** @brief How long ahead a foot that swings looks at the ground, in seconds: it rises before the step, not on it. Never further
		 * than where it lands. */
		precision_t foresight{static_cast< precision_t >(0.1)};
		/** @brief The furthest ahead it looks: a clip that fades into another one throws a foot faster than any step. */
		precision_t farthestSight{static_cast< precision_t >(0.35)};
		/** @brief How long the whole correction takes to appear and to vanish, in seconds. */
		precision_t fade{static_cast< precision_t >(0.15)};
	};

	/**
	 * @brief Puts the feet of a character on the real ground, whatever the ground its clips were made on.
	 *
	 * Each foot takes the height and the slope of the ground under it and keeps what the clip does above it: a foot that lifts
	 * lifts as much. The body stays at the height of its base, between those of its feet, and goes down only when a foot that is
	 * down no longer reaches its ground, its heel raised. A foot that is down is HELD where it landed until it lifts: it no longer
	 * slides when the body turns or brakes; too far from the clip, it is let go. When a foot is down is read from the pose itself,
	 * by its height and its speed over the ground: any mix of clips is served.
	 *
	 * Once per cycle, in this order: look(), which tells where the ground must be known; then place(), with the ground found there.
	 *
	 * @note One per character: it remembers where its feet are.
	 * @note Everything is in the world, in its unit: the character is upright, its up is +Y.
	 * @note The same service as Unreal Engine 5's Foot Placement; written from what it does, not from its code.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class FootPlacer final
	{
		public:

			using Vector = Math::Vector< 3, precision_t >;
			using Rotation = Math::Quaternion< precision_t >;
			using Pose = JointPose< precision_t >;
			using Ground = std::optional< GroundPoint< precision_t > >;

			/** @brief How many places are looked at for a foot: under its heel, under its ball, and where its ball goes. */
			static constexpr size_t PointsPerFoot{3};

			/** @brief Where the ground must be known: PointsPerFoot points per leg, in that order. The last two are the same for a foot that
			 * is held. */
			using Points = StaticVector< Vector, SkeletonRig< precision_t >::MaxLegs * PointsPerFoot >;

			/** @brief The most points look() gives. */
			static constexpr size_t MaxPoints{SkeletonRig< precision_t >::MaxLegs * PointsPerFoot};

			/**
			 * @brief Sets how the feet are placed.
			 * @param settings The settings. Every value above 0.
			 */
			void
			setSettings (const FootPlacementSettings< precision_t > & settings) noexcept
			{
				m_settings = settings;
			}

			/**
			 * @brief Returns how the feet are placed.
			 * @return const FootPlacementSettings< precision_t > &
			 */
			[[nodiscard]]
			const FootPlacementSettings< precision_t > &
			settings () const noexcept
			{
				return m_settings;
			}

			/**
			 * @brief Reads the feet of a pose, and tells where the ground must be known under them.
			 * @param skeleton The skeleton.
			 * @param rig Its joints.
			 * @param pose The pose of the clips, one element per joint.
			 * @param body Where the character is in the world: its base, its orientation of unit length, its uniform scale.
			 * @pre The rig was built from the skeleton, and `body` is finite with a scale above 0.
			 * @return const Points & Points at the height of the base of the character. Valid until the next call.
			 */
			const Points &
			look (const Skeleton< precision_t > & skeleton, const SkeletonRig< precision_t > & rig, std::span< const Pose > pose, const Pose & body) noexcept
			{
				m_body = body;
				m_feet.clear();
				m_points.clear();

				/* NOTE: Never full: a rig has no more than MaxLegs. */
				while ( m_states.size() < rig.legs().size() )
				{
					m_states.push_back({});
				}

				size_t index{0};

				for ( const auto & leg : rig.legs() )
				{
					const auto scale = body.scale[Math::Y];
					const auto ankle = toWorld(jointInCharacter(skeleton, pose, leg.limb.end));
					const auto ball = toWorld(jointInCharacter(skeleton, pose, leg.ball)).translation;

					const Foot foot{
						.ankle = ankle,
						.hip = toWorld(jointInCharacter(skeleton, pose, leg.limb.upper)).translation,
						.contact = {ball[Math::X], body.translation[Math::Y], ball[Math::Z]},
						.lift = std::max(ball[Math::Y] - body.translation[Math::Y] - (leg.ballHeight * scale), Zero),
						.legLength = leg.length * scale
					};

					const auto & state = m_states[index];

					/* NOTE: A foot that is held keeps the ground it landed on: its heel lifts over the edge of a step, its ground does not change. */
					const auto heel = state.isHeld ? foot.contact + state.heel : Vector{ankle.translation[Math::X], body.translation[Math::Y], ankle.translation[Math::Z]};

					m_points.push_back(heel + state.drift);
					m_points.push_back(foot.contact + state.drift);
					m_points.push_back(foot.contact + state.drift + this->wayAhead(state, foot));
					m_feet.push_back(foot);

					++index;
				}

				return m_points;
			}

			/**
			 * @brief Returns how far above and under the points of look() the ground counts.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			searchReach () const noexcept
			{
				precision_t longest{0};

				for ( const auto & foot : m_feet )
				{
					longest = std::max(longest, foot.legLength);
				}

				return longest * m_settings.search;
			}

			/**
			 * @brief Places the feet of the pose given to look().
			 * @param skeleton The skeleton given to look().
			 * @param rig The rig given to look().
			 * @param pose The pose to change: the pelvis and the legs alone.
			 * @param grounds The ground under each point of look(), in the same order; nothing where there is none within searchReach().
			 * @param seconds The time elapsed since the last call. Above 0.
			 * @param amount How much of the correction is wanted, 0 to 1. 0 in the air: the pose goes back to that of the clips.
			 */
			void
			place (const Skeleton< precision_t > & skeleton, const SkeletonRig< precision_t > & rig, std::span< Pose > pose, std::span< const Ground > grounds, precision_t seconds, precision_t amount) noexcept
			{
				if ( grounds.size() != m_points.size() || m_feet.size() != rig.legs().size() )
				{
					return;
				}

				this->forgetAfterAJump();

				const auto isUpright = (m_body.rotation * Up)[Math::Y] >= Upright;

				m_weight = approach(m_weight, isUpright ? std::clamp(amount, Zero, One) : Zero, seconds / m_settings.fade);

				if ( m_weight <= Zero )
				{
					this->reset();
					m_formerBody = m_body.translation;
					m_hasFormer = true;

					return;
				}

				StaticVector< Stance, SkeletonRig< precision_t >::MaxLegs > stances;

				for ( size_t index = 0; index < m_feet.size(); ++index )
				{
					stances.push_back(this->placeFoot(index, grounds.subspan(index * PointsPerFoot, PointsPerFoot), seconds));
				}

				this->moveBody(skeleton, rig, pose, this->wantedHeight({stances.data(), stances.size()}), seconds);

				for ( size_t index = 0; index < m_feet.size(); ++index )
				{
					const auto & leg = rig.legs()[index];
					const auto & foot = m_feet[index];
					const auto placed = this->withHeelRaised(stances[index], foot.hip + (Up * m_bodyShift), legReach(foot));
					const auto ankle = this->toCharacter(mixJointPose(foot.ankle, placed, m_weight * m_states[index].weight));

					reachWithLimb(skeleton, pose, leg.limb, {.position = ankle.translation, .rotation = ankle.rotation, .bend = ankle.rotation * leg.facing}, leg.fold);
				}

				m_formerBody = m_body.translation;
				m_hasFormer = true;
			}

			/**
			 * @brief Forgets where the feet were: the next pose starts from that of the clips.
			 */
			void
			reset () noexcept
			{
				for ( auto & state : m_states )
				{
					state = {};
				}

				m_weight = Zero;
				m_bodyShift = Zero;
				m_hasFormer = false;
				m_hasHeight = false;
			}

			/**
			 * @brief Returns how much of the correction is applied.
			 * @return precision_t 0 to 1.
			 */
			[[nodiscard]]
			precision_t
			weight () const noexcept
			{
				return m_weight;
			}

			/**
			 * @brief Returns whether a foot is held on the ground.
			 * @param index The leg, in the order of the rig.
			 * @return bool False for a leg that does not exist.
			 */
			[[nodiscard]]
			bool
			isHeld (size_t index) const noexcept
			{
				return index < m_states.size() && m_states[index].isHeld;
			}

			/**
			 * @brief Returns how far the body was moved, upward.
			 * @return precision_t In the unit of the world. Under 0 when it is lowered.
			 */
			[[nodiscard]]
			precision_t
			bodyShift () const noexcept
			{
				return m_bodyShift;
			}

		private:

			static constexpr precision_t Zero{0};
			static constexpr precision_t One{1};
			static constexpr Vector Up{0, 1, 0};

			/** @brief How upright the body must be, as a cosine: 25 degrees. A body that lies down is left to its clip. */
			static constexpr precision_t Upright{static_cast< precision_t >(0.9)};

			/** @brief How far a body goes in one cycle without being put elsewhere, in leg lengths. */
			static constexpr precision_t Teleport{1};

			/** @brief How far the ground of the heel may be from the slope of the ball, in leg lengths: beyond, there is an edge between them. */
			static constexpr precision_t EdgeHeight{static_cast< precision_t >(0.04)};

			/** @brief The steepest thing that is still a ground, as a cosine: 75 degrees. A wall is none. */
			static constexpr precision_t Steep{static_cast< precision_t >(0.26)};

			/** @brief A foot of the clips, in the world. */
			struct Foot final
			{
				Pose ankle;
				/** @brief Where its leg starts. */
				Vector hip;
				/** @brief What it stands on, brought down to the base of the body. */
				Vector contact;
				/** @brief How high it is above where it stands. */
				precision_t lift{0};
				precision_t legLength{0};
			};

			/** @brief A foot on its ground, in the world. */
			struct Stance final
			{
				Pose ankle;
				/** @brief The place of the ground its ball stands on. */
				Vector stand;
			};

			/** @brief What is remembered of a foot. */
			struct State final
			{
				SpringFollower< precision_t > height;
				/** @brief The way up of the ground under it. */
				Vector normal{0, 1, 0};
				/** @brief How far it is from the clip, over the ground. */
				Vector drift;
				/** @brief Where it is held. */
				Vector hold;
				/** @brief Where its heel was from its ball when it landed, over the ground. */
				Vector heel;
				Vector formerContact;
				precision_t formerLift{0};
				/** @brief How fast the foot of the clip goes over the ground. */
				Vector velocity;
				/** @brief How fast it goes down. Under 0 when it rises. */
				precision_t descent{0};
				/** @brief How much of the ground it takes: 0 when there is none under it. */
				precision_t weight{0};
				bool isHeld{false};
				bool hasFormer{false};
			};

			/**
			 * @brief Moves a weight toward another one.
			 * @param weight The weight.
			 * @param wanted The other one.
			 * @param step How far it goes at most.
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			approach (precision_t weight, precision_t wanted, precision_t step) noexcept
			{
				return weight < wanted ? std::min(weight + step, wanted) : std::max(weight - step, wanted);
			}

			/**
			 * @brief Returns how far ahead of a foot the ground counts.
			 * @param state What is remembered of the foot.
			 * @param foot The foot of the clips.
			 * @return Vector Null for a foot that is held.
			 */
			[[nodiscard]]
			Vector
			wayAhead (const State & state, const Foot & foot) const noexcept
			{
				if ( state.isHeld )
				{
					return {};
				}

				/* A foot that comes down looks at where it lands, no further. */
				const auto landing = state.descent > Zero ? foot.lift / state.descent : m_settings.foresight;
				const auto way = state.velocity * std::min(landing, m_settings.foresight);
				const auto farthest = foot.legLength * m_settings.farthestSight;
				const auto length = overGround(way);

				return length > farthest ? way * (farthest / length) : way;
			}

			/**
			 * @brief Returns how far a vector goes over the ground, whatever it climbs.
			 * @param way The vector.
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			overGround (const Vector & way) noexcept
			{
				return std::sqrt((way[Math::X] * way[Math::X]) + (way[Math::Z] * way[Math::Z]));
			}

			/**
			 * @brief Returns a joint of the character, in the world.
			 * @param joint The joint, in the space of the character.
			 * @return Pose Its orientation is of unit length.
			 */
			[[nodiscard]]
			Pose
			toWorld (const Pose & joint) const noexcept
			{
				return {
					.translation = (m_body.rotation * (joint.translation * m_body.scale)) + m_body.translation,
					.rotation = (m_body.rotation * joint.rotation).normalized(),
					.scale = joint.scale
				};
			}

			/**
			 * @brief Returns a joint of the world, in the space of the character.
			 * @param joint The joint, in the world.
			 * @return Pose Its orientation is of unit length.
			 */
			[[nodiscard]]
			Pose
			toCharacter (const Pose & joint) const noexcept
			{
				return {
					.translation = (m_body.rotation.conjugated() * (joint.translation - m_body.translation)) / m_body.scale[Math::Y],
					.rotation = (m_body.rotation.conjugated() * joint.rotation).normalized(),
					.scale = joint.scale
				};
			}

			/**
			 * @brief Returns the height of a slope at a place.
			 * @param slope The slope: one of its points, its normal.
			 * @param place The place. Its height does not count.
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			heightAt (const GroundPoint< precision_t > & slope, const Vector & place) noexcept
			{
				const auto along = place - slope.position;

				return slope.position[Math::Y] - (((slope.normal[Math::X] * along[Math::X]) + (slope.normal[Math::Z] * along[Math::Z])) / slope.normal[Math::Y]);
			}

			/**
			 * @brief Returns how fast something that goes over a slope climbs.
			 * @param slope The slope.
			 * @param velocity How fast it goes. Its height does not count.
			 * @return precision_t Under 0 when it goes down.
			 */
			[[nodiscard]]
			static
			precision_t
			climbOf (const GroundPoint< precision_t > & slope, const Vector & velocity) noexcept
			{
				return -((slope.normal[Math::X] * velocity[Math::X]) + (slope.normal[Math::Z] * velocity[Math::Z])) / slope.normal[Math::Y];
			}

			/**
			 * @brief Returns what there is to stand on.
			 * @param ground What was found.
			 * @return const GroundPoint< precision_t > * Null for nothing, and for a wall. In `ground`.
			 */
			[[nodiscard]]
			static
			const GroundPoint< precision_t > *
			standable (const Ground & ground) noexcept
			{
				return ground.has_value() && ground->normal[Math::Y] > Steep ? &*ground : nullptr;
			}

			/**
			 * @brief Returns the ground a foot stands on, from what is under its heel and its ball.
			 * @note On an even slope, the mean of both. With an edge between them, a step of a stair, the higher one: a foot stands on the
			 * step, it does not lean over the edge.
			 * @param heel The ground under the heel.
			 * @param ball The ground under the ball.
			 * @return Ground Nothing when there is none under either.
			 */
			[[nodiscard]]
			Ground
			groundUnder (const Ground & heel, const Ground & ball) const noexcept
			{
				const auto * underHeel = standable(heel);
				const auto * underBall = standable(ball);

				if ( underHeel == nullptr || underBall == nullptr )
				{
					const auto * under = underBall != nullptr ? underBall : underHeel;

					return under != nullptr ? Ground{*under} : std::nullopt;
				}

				const auto edge = m_feet.front().legLength * EdgeHeight;

				if ( std::abs(heightAt(*underBall, underHeel->position) - underHeel->position[Math::Y]) > edge || std::abs(heightAt(*underHeel, underBall->position) - underBall->position[Math::Y]) > edge )
				{
					return underHeel->position[Math::Y] > underBall->position[Math::Y] ? *underHeel : *underBall;
				}

				return GroundPoint< precision_t >{.position = (underHeel->position + underBall->position) / precision_t{2}, .normal = (underHeel->normal + underBall->normal).normalized()};
			}

			/**
			 * @brief Forgets everything when the body was put elsewhere.
			 */
			void
			forgetAfterAJump () noexcept
			{
				if ( m_hasFormer && !m_feet.empty() && (m_body.translation - m_formerBody).length() > m_feet.front().legLength * Teleport )
				{
					this->reset();
				}
			}

			/**
			 * @brief Holds a foot that is down where it is, and lets it go when it lifts or when it is too far from the clip.
			 * @param foot The foot of the clips.
			 * @param state What is remembered of it.
			 * @param seconds The time elapsed.
			 */
			void
			hold (const Foot & foot, State & state, precision_t seconds) const noexcept
			{
				state.velocity = state.hasFormer ? (foot.contact - state.formerContact) / seconds : Vector{};
				state.velocity[Math::Y] = Zero;
				state.descent = state.hasFormer ? (state.formerLift - foot.lift) / seconds : Zero;

				const auto speed = state.hasFormer ? overGround(state.velocity) : std::numeric_limits< precision_t >::max();
				const auto slow = foot.legLength * m_settings.downSpeed;
				const auto low = foot.legLength * m_settings.downHeight;
				const auto reach = foot.legLength * m_settings.holdReach;

				/* NOTE: Easier to stay down than to land: a foot at the limit does not hesitate. */
				if ( state.isHeld )
				{
					state.isHeld = foot.lift < low * precision_t{2} && speed < slow * precision_t{2} && overGround(state.hold - foot.contact) < reach;
				}
				else if ( foot.lift < low && speed < slow && overGround(state.drift) < reach / precision_t{2} )
				{
					state.isHeld = true;
					state.hold = foot.contact + state.drift;
					state.heel = foot.ankle.translation - foot.contact;
					state.heel[Math::Y] = Zero;
				}

				if ( state.isHeld )
				{
					state.drift = state.hold - foot.contact;
					state.drift[Math::Y] = Zero;
				}
				else
				{
					state.drift = state.drift * Math::exponential(-seconds / m_settings.releaseSettling);
				}

				state.formerContact = foot.contact;
				state.formerLift = foot.lift;
				state.hasFormer = true;
			}

			/**
			 * @brief Places a foot on its ground.
			 * @param index The foot.
			 * @param grounds The ground at its points.
			 * @param seconds The time elapsed.
			 * @return Stance
			 */
			[[nodiscard]]
			Stance
			placeFoot (size_t index, std::span< const Ground > grounds, precision_t seconds) noexcept
			{
				const auto & foot = m_feet[index];
				auto & state = m_states[index];
				const auto ground = this->groundUnder(grounds[0], grounds[1]);
				const auto isNew = state.weight <= Zero;

				state.weight = approach(state.weight, ground.has_value() ? One : Zero, isNew && m_weight <= seconds / m_settings.fade ? One : seconds / m_settings.fade);

				this->hold(foot, state, seconds);

				const auto place = foot.contact + state.drift;
				auto normal = Up;

				if ( ground.has_value() )
				{
					auto height = heightAt(*ground, place);

					/* A foot that swings toward a higher ground is already on its way up. */
					if ( const auto * ahead = standable(grounds[2]); ahead != nullptr && !state.isHeld )
					{
						height = std::max(height, ahead->position[Math::Y]);
					}

					if ( isNew )
					{
						state.height.reset(height);
					}
					else
					{
						state.height.follow({.value = height, .speed = state.isHeld ? Zero : climbOf(*ground, state.velocity)}, {.seconds = seconds, .settling = height > state.height.value() ? m_settings.footRiseSettling : m_settings.footFallSettling});
					}

					/* A foot that lifts gets back level: it swings as in the clip. */
					const auto lean = std::clamp(One - (foot.lift / (foot.legLength * m_settings.levelHeight)), Zero, One);

					normal = (Up + ((this->withinSteepest(ground->normal) - Up) * lean)).normalized();
				}

				state.normal = isNew ? normal : (normal + ((state.normal - normal) * Math::exponential(-seconds / m_settings.leanSettling))).normalized();

				/* The foot turns as a whole around what it stands on. */
				const auto turn = LimbReach::shortestRotation(Up, state.normal);
				const Vector stand{place[Math::X], state.height.value(), place[Math::Z]};

				return {
					.ankle = {
						.translation = stand + (turn * (foot.ankle.translation - foot.contact)),
						.rotation = (turn * foot.ankle.rotation).normalized(),
						.scale = foot.ankle.scale
					},
					.stand = stand
				};
			}

			/**
			 * @brief Returns the normal of a slope, brought back to the steepest one a foot leans with.
			 * @param normal The normal. Of unit length, upward.
			 * @return Vector Of unit length.
			 */
			[[nodiscard]]
			Vector
			withinSteepest (const Vector & normal) const noexcept
			{
				if ( normal[Math::Y] >= m_settings.steepestCosine )
				{
					return normal;
				}

				/* NOTE: Steeper than a cosine under 1: its horizontal part is not null. */
				const auto side = Vector{normal[Math::X], Zero, normal[Math::Z]}.normalized();
				const auto sine = std::sqrt(std::max(One - (m_settings.steepestCosine * m_settings.steepestCosine), Zero));

				return (side * sine) + (Up * m_settings.steepestCosine);
			}

			/**
			 * @brief Returns how far a leg goes: no straighter than a leg does, or than its clip has it.
			 * @param foot The foot.
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			legReach (const Foot & foot) noexcept
			{
				return std::max(foot.legLength * static_cast< precision_t >(LimbReach::Straightest), (foot.ankle.translation - foot.hip).length());
			}

			/**
			 * @brief Returns how high a hip may be for its leg to reach an ankle.
			 * @param ankle Where the ankle goes.
			 * @param hip Where the hip is over the ground.
			 * @param reach How far the leg goes.
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			highestHip (const Vector & ankle, const Vector & hip, precision_t reach) noexcept
			{
				const auto aside = overGround(ankle - hip);

				return ankle[Math::Y] + std::sqrt(std::max((reach * reach) - (aside * aside), Zero));
			}

			/**
			 * @brief Returns the axis a heel rises around.
			 * @param arm From the ball to the ankle.
			 * @return Vector Of unit length. Null for an ankle right above its ball: that heel does not rise.
			 */
			[[nodiscard]]
			static
			Vector
			heelAxis (const Vector & arm) noexcept
			{
				const auto axis = Vector::crossProduct(arm, Up);
				const auto length = axis.length();

				return length > arm.length() * static_cast< precision_t >(0.1) ? axis / length : Vector{};
			}

			/**
			 * @brief Returns an ankle whose heel rises around its ball.
			 * @param stance The foot, flat on its ground.
			 * @param angle How much it rises, in radians.
			 * @return Pose
			 */
			[[nodiscard]]
			static
			Pose
			turnedHeel (const Stance & stance, precision_t angle) noexcept
			{
				const auto arm = stance.ankle.translation - stance.stand;
				const auto axis = heelAxis(arm);

				if ( angle <= Zero || axis.isZero() )
				{
					return stance.ankle;
				}

				Rotation turn;
				turn.fromAngleAxis(angle, axis);

				return {
					.translation = stance.stand + (turn * arm),
					.rotation = (turn * stance.ankle.rotation).normalized(),
					.scale = stance.ankle.scale
				};
			}

			/**
			 * @brief Returns an ankle whose heel rises just enough for its leg to reach it.
			 * @param stance The foot, flat on its ground.
			 * @param hip Where its leg starts.
			 * @param reach How far the leg goes.
			 * @return Pose Its heel no higher than the settings allow.
			 */
			[[nodiscard]]
			Pose
			withHeelRaised (const Stance & stance, const Vector & hip, precision_t reach) const noexcept
			{
				const auto arm = stance.ankle.translation - stance.stand;
				const auto axis = heelAxis(arm);
				const auto toHip = hip - stance.stand;

				/* The ankle turns on a circle around the ball: it is within reach where arm . toHip is at least this much. */
				const auto needed = (Vector::dotProduct(toHip, toHip) + Vector::dotProduct(arm, arm) - (reach * reach)) / precision_t{2};
				const auto along = Vector::dotProduct(arm, toHip);

				if ( along >= needed || axis.isZero() )
				{
					return stance.ankle;
				}

				const auto across = Vector::dotProduct(Vector::crossProduct(axis, arm), toHip);
				const auto nearest = Math::arcTangent2(across, along);
				const auto widest = std::sqrt((along * along) + (across * across));
				/* NOTE: Out of reach at any angle: the nearest it gets. */
				const auto angle = needed >= widest ? nearest : nearest - Math::arcCosine(needed / widest);

				return turnedHeel(stance, std::clamp(angle, Zero, m_settings.heelRise));
			}

			/**
			 * @brief Returns the height the body should stand at: that of its base, within those of its feet, or lower for a foot that is down
			 * or on its way down to reach its ground.
			 * @note Not the height of the lowest foot: the body would climb an even slope by jolts, one per stride.
			 * @param stances The feet on their ground.
			 * @return precision_t In the world. The base of the body without any ground.
			 */
			[[nodiscard]]
			precision_t
			wantedHeight (std::span< const Stance > stances) const noexcept
			{
				const auto base = m_body.translation[Math::Y];
				auto lowest = std::numeric_limits< precision_t >::max();
				auto highest = std::numeric_limits< precision_t >::lowest();
				auto reachable = std::numeric_limits< precision_t >::max();

				for ( size_t index = 0; index < m_feet.size(); ++index )
				{
					const auto & foot = m_feet[index];
					const auto & state = m_states[index];

					if ( state.weight <= Zero )
					{
						continue;
					}

					lowest = std::min(lowest, state.height.value());
					highest = std::max(highest, state.height.value());

					/* NOTE: From the moment the foot goes down: lowered when it lands only, the body falls onto it. */
					if ( state.isHeld || state.descent > Zero )
					{
						/* The higher the heel, the higher the hip may be. */
						const auto reach = legReach(foot);
						const auto flat = highestHip(stances[index].ankle.translation, foot.hip, reach);
						const auto raised = highestHip(turnedHeel(stances[index], m_settings.heelRise).translation, foot.hip, reach);

						reachable = std::min(reachable, base + std::max(flat, raised) - foot.hip[Math::Y]);
					}
				}

				return lowest <= highest ? std::min(std::clamp(base, lowest, highest), reachable) : base;
			}

			/**
			 * @brief Moves the whole body to a height, smoothly.
			 * @param skeleton The skeleton.
			 * @param rig Its joints.
			 * @param pose The pose to change: the pelvis alone.
			 * @param wanted The height it should stand at, in the world.
			 * @param seconds The time elapsed.
			 */
			void
			moveBody (const Skeleton< precision_t > & skeleton, const SkeletonRig< precision_t > & rig, std::span< Pose > pose, precision_t wanted, precision_t seconds) noexcept
			{
				const auto base = m_body.translation[Math::Y];

				/* NOTE: The height is followed in the WORLD: when the body jumps onto a step, the ground of its lower foot does not. */
				if ( m_hasHeight )
				{
					m_climb.follow(base, {.seconds = seconds, .settling = m_settings.riseSettling});
					m_height.follow({.value = wanted, .speed = m_climb.speed()}, {.seconds = seconds, .settling = wanted > m_height.value() ? m_settings.riseSettling : m_settings.fallSettling});
				}
				else
				{
					m_climb.reset(base);
					m_height.reset(wanted);
					m_hasHeight = true;
				}

				const auto reach = this->searchReach();

				m_bodyShift = std::clamp(m_height.value() - base, -reach, reach) * m_weight;

				/* From the world to the parent of the pelvis. */
				auto shift = (m_body.rotation.conjugated() * (Up * m_bodyShift)) / m_body.scale[Math::Y];

				if ( const auto parentIndex = skeleton.joint(rig.pelvis()).parentIndex; parentIndex != NoParent )
				{
					const auto parent = jointInCharacter(skeleton, std::span< const Pose >{pose}, static_cast< size_t >(parentIndex));

					shift = (parent.rotation.normalized().conjugated() * shift) / parent.scale[Math::Y];
				}

				auto & pelvis = pose[rig.pelvis()];

				pelvis.translation += shift;
			}

			FootPlacementSettings< precision_t > m_settings;
			StaticVector< State, SkeletonRig< precision_t >::MaxLegs > m_states;
			StaticVector< Foot, SkeletonRig< precision_t >::MaxLegs > m_feet;
			Points m_points;
			Pose m_body;
			Vector m_formerBody;
			/** @brief The height the body stands at, in the world. */
			SpringFollower< precision_t > m_height;
			/** @brief The base of the body, without its jumps: how fast the ground climbs. */
			SteadyFollower< precision_t > m_climb;
			precision_t m_weight{0};
			precision_t m_bodyShift{0};
			bool m_hasFormer{false};
			bool m_hasHeight{false};
	};

	using FootPlacerF = FootPlacer< float >;
	using FootPlacerD = FootPlacer< double >;
}

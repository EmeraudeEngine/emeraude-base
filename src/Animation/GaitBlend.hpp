/*
 * src/Animation/GaitBlend.hpp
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
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "AnimationClip.hpp"
#include "JointPose.hpp"
#include "LimbReach.hpp"
#include "Math/Base.hpp"
#include "Math/Vector.hpp"
#include "PlaybackWrap.hpp"
#include "Skeleton.hpp"
#include "StaticVector.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief A clip that walks or runs one way, as GaitBlend mixes it.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Gait final
	{
		/** @brief The clip, made in place. It loops. */
		std::shared_ptr< const AnimationClip< precision_t > > clip;
		/** @brief When the left foot lands, as a phase (time / duration) in [0, 1). */
		precision_t leftContact{0};
		/** @brief When the right foot lands, as a phase in [0, 1). */
		precision_t rightContact{0};
		/** @brief The velocity at which its feet do not slide, in the frame of the character: horizontal, its direction the way
		 * the clip walks, its length in the unit the blend is driven with. */
		Math::Vector< 3, precision_t > velocity{};
	};

	/**
	 * @brief The gaits of one pace: the walks, or the runs, one per direction.
	 * @note Either ONE, for a character that always goes where it faces: it is played whatever the direction. Or a RING: three or
	 * more all around the character, any two neighbours less than half a turn apart.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Pace final
	{
		std::vector< Gait< precision_t > > gaits;
	};

	/**
	 * @brief The joints of the two legs of a character, by name.
	 */
	struct LegJoints final
	{
		LimbNames left;
		LimbNames right;
	};

	/**
	 * @brief A leg of a character, for its foot to stay where the gaits put it.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct GaitLeg final
	{
		Limb limb;
		/** @brief The way the character faces, seen from the foot of the bind pose: where the knee of a straight leg bends. */
		Math::Vector< 3, precision_t > facing;
	};

	/**
	 * @brief The two legs of a character.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct GaitLegs final
	{
		GaitLeg< precision_t > left;
		GaitLeg< precision_t > right;

		/**
		 * @brief Finds the legs in a skeleton.
		 * @param skeleton The skeleton. It faces +Z.
		 * @param joints The joints of the legs.
		 * @return std::optional< GaitLegs > Nothing when one of the two is not a limb (Limb::find()).
		 */
		[[nodiscard]]
		static
		std::optional< GaitLegs >
		find (const Skeleton< precision_t > & skeleton, const LegJoints & joints) noexcept
		{
			const auto leftLimb = Limb::find(skeleton, joints.left);
			const auto rightLimb = Limb::find(skeleton, joints.right);

			if ( !leftLimb.has_value() || !rightLimb.has_value() )
			{
				return std::nullopt;
			}

			std::vector< JointPose< precision_t > > bind(skeleton.jointCount());
			sampleBindPose(skeleton, std::span< JointPose< precision_t > >{bind});

			const auto legOf = [&skeleton, &bind] (const Limb & limb) {
				const auto foot = jointInCharacter(skeleton, std::span< const JointPose< precision_t > >{bind}, limb.end);

				return GaitLeg< precision_t >{.limb = limb, .facing = foot.rotation.normalized().conjugated() * Math::Vector< 3, precision_t >{0, 0, 1}};
			};

			return GaitLegs{.left = legOf(*leftLimb), .right = legOf(*rightLimb)};
		}
	};

	/**
	 * @brief Where a character is in a GaitBlend: everything its pose depends on.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct GaitState final
	{
		/** @brief The velocity the legs show, in the frame of the character. It follows the one of the body with a short delay
		 * (GaitBlend::ResponseTime). */
		Math::Vector< 3, precision_t > velocity;
		/** @brief The place in the stride, common to every gait: 0 when the left foot lands, 0.5 when the right one does. */
		precision_t stride{0};
		/** @brief The time inside the clip at rest, in seconds. */
		precision_t restTime{0};
	};

	/**
	 * @brief The clips of a character at rest, walking and running, mixed by its velocity.
	 *
	 * At a speed between those of two paces the pose is a mix of both; under the slowest one, a mix of it and of the clip at
	 * rest: the stride shrinks down to nothing, without a threshold. Inside a pace, a direction between those of two gaits is a
	 * mix of these two, in the shares that make the feet go exactly that way. All the gaits share ONE place in the stride,
	 * counted from one landing of a foot to the next: the same foot is down in each of them whatever the length and the rhythm
	 * of their clips. Each step lasts what the body takes to cover its ground: the foot that is down does not slide.
	 *
	 * Mixing two poses joint by joint does not mix the places of their feet: hips turned aside in a step to the side and
	 * straight in a walk make the legs of the two cancel each other. With its legs (GaitLegs), the FEET are mixed in the space
	 * of the character, and the legs are folded to reach them.
	 *
	 * @note Immutable, so one blend is shared by every character of a kind. What changes is in a GaitState, and the pose is a
	 * function of it alone.
	 * @note The velocities are in the unit the maker of the blend chose: it scales those of analyzeGait().
	 * @note References: S. I. Park, H. J. Shin, S. Y. Shin, "On-line locomotion generation based on motion blending", SCA
	 * 2002 (the common stride, its rate mixed from the clips', the feet put back in place after the mix); L. Kovar,
	 * M. Gleicher, "Flexible automatic motion blending with registration curves", SCA 2003.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class GaitBlend final
	{
		public:

			/** @brief The most paces a blend mixes, the rest not counted. */
			static constexpr size_t MaxPaces{4};

			/** @brief The most directions a pace has. */
			static constexpr size_t MaxDirections{8};

			/** @brief The most clips a pose is mixed from: two directions of two paces. */
			static constexpr size_t MaxParts{4};

			/** @brief How long the legs take to follow a sudden change of velocity, in seconds: 95 % of it is done by then. */
			static constexpr precision_t ResponseTime{static_cast< precision_t >(0.2)};

			/** @brief The most a gait is accelerated to keep up with the body: beyond, the feet slide. */
			static constexpr precision_t MaxRate{static_cast< precision_t >(1.5)};

			/** @brief The shortest step a gait may have, from a foot to the other, as a share of its cycle. */
			static constexpr precision_t MinStep{static_cast< precision_t >(0.02)};

			/** @brief The least two neighbours of a ring are apart, and short of half a turn, as a sine: about a degree. */
			static constexpr precision_t MinTurn{static_cast< precision_t >(0.02)};

			/**
			 * @brief A clip in the pose.
			 */
			struct Part final
			{
				/** @brief The clip. The blend owns it. */
				const AnimationClip< precision_t > * clip{nullptr};
				/** @brief Its share. Those of the parts add up to 1. */
				precision_t weight{0};
				/** @brief The time inside it, in seconds. */
				precision_t time{0};
			};

			using Parts = StaticVector< Part, MaxParts >;

			/** @brief The gaits of a pace in the order of their directions, turning from +Z toward +X. */
			using Ring = StaticVector< Gait< precision_t >, MaxDirections >;

			/**
			 * @brief Builds a blend.
			 * @param name The name it is played by.
			 * @param rest The clip at rest. It loops.
			 * @param paces The paces, from the slowest to the fastest: all of them with one gait, or all of them rings.
			 * @param legs The legs, to put the feet back in place after a mix (GaitLegs::find()). Default none: the poses are mixed
			 * joint by joint, enough for gaits whose hips are turned alike.
			 * @return std::optional< GaitBlend > Nothing when the rest is null, there is no pace or more than MaxPaces, a pace that
			 * is not one gait or a ring (Pace), or one of the gaits is unusable: no clip, no duration, a contact outside [0, 1), its
			 * two feet landing together (MinStep), a velocity that is not finite, horizontal and over 0, or not faster than the pace
			 * before in its direction. A run found slower than the walk is a clip misread: sorting them would hide it.
			 */
			[[nodiscard]]
			static
			std::optional< GaitBlend >
			build (std::string name, std::shared_ptr< const AnimationClip< precision_t > > rest, std::span< const Pace< precision_t > > paces, const std::optional< GaitLegs< precision_t > > & legs = std::nullopt) noexcept
			{
				if ( rest == nullptr || paces.empty() || paces.size() > MaxPaces )
				{
					return std::nullopt;
				}

				GaitBlend blend;
				blend.m_name = std::move(name);
				blend.m_rest = std::move(rest);
				blend.m_legs = legs;

				for ( const auto & pace : paces )
				{
					auto ring = makeRing(pace);

					if ( !ring.has_value() || (!blend.m_paces.empty() && !isFaster(*ring, blend.m_paces.back())) )
					{
						return std::nullopt;
					}

					blend.m_paces.push_back(*std::move(ring));
				}

				return blend;
			}

			/**
			 * @brief Builds the blend of a character that always goes where it faces: one gait per pace.
			 * @param name The name it is played by.
			 * @param rest The clip at rest. It loops.
			 * @param gaits The gaits, from the slowest to the fastest.
			 * @param legs The legs. Default none.
			 * @return std::optional< GaitBlend > Nothing, as above.
			 */
			[[nodiscard]]
			static
			std::optional< GaitBlend >
			build (std::string name, std::shared_ptr< const AnimationClip< precision_t > > rest, std::span< const Gait< precision_t > > gaits, const std::optional< GaitLegs< precision_t > > & legs = std::nullopt) noexcept
			{
				std::vector< Pace< precision_t > > paces;
				paces.reserve(gaits.size());

				for ( const auto & gait : gaits )
				{
					paces.push_back({.gaits = {gait}});
				}

				return build(std::move(name), std::move(rest), std::span< const Pace< precision_t > >{paces}, legs);
			}

			/**
			 * @brief Returns the name.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			name () const noexcept
			{
				return m_name;
			}

			/**
			 * @brief Returns the clip at rest.
			 * @return const AnimationClip< precision_t > &
			 */
			[[nodiscard]]
			const AnimationClip< precision_t > &
			rest () const noexcept
			{
				return *m_rest;
			}

			/**
			 * @brief Returns the paces, from the slowest to the fastest.
			 * @return const StaticVector< Ring, MaxPaces > &
			 */
			[[nodiscard]]
			const StaticVector< Ring, MaxPaces > &
			paces () const noexcept
			{
				return m_paces;
			}

			/**
			 * @brief Returns whether the direction of the body counts: its paces are rings.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDirectional () const noexcept
			{
				return m_paces.front().size() > 1;
			}

			/**
			 * @brief Returns whether the feet are put back in place after a mix.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasLegs () const noexcept
			{
				return m_legs.has_value();
			}

			/**
			 * @brief Returns the clips of the pose, with their shares: at most two directions of two paces, or the rest and two.
			 * @param state The state.
			 * @return Parts From the slowest. Those without a share are left out.
			 */
			[[nodiscard]]
			Parts
			parts (const GaitState< precision_t > & state) const noexcept
			{
				const auto mix = this->mixAt(state.velocity);

				Parts parts;

				if ( mix.lower != nullptr )
				{
					addParts(parts, wayAt(*mix.lower, mix.direction), {.weight = One - mix.share, .stride = state.stride});
				}
				else if ( mix.share < One )
				{
					parts.push_back({.clip = m_rest.get(), .weight = One - mix.share, .time = state.restTime});
				}

				addParts(parts, wayAt(*mix.upper, mix.direction), {.weight = mix.share, .stride = state.stride});

				return parts;
			}

			/**
			 * @brief Moves a character on.
			 * @note At a settled velocity the result does not depend on how the time is cut into steps.
			 * @param state The state to change.
			 * @param deltaSeconds The time elapsed, in seconds.
			 * @pre `deltaSeconds` is finite, 0 or more.
			 * @param bodyVelocity The velocity of the body, in the frame of the character.
			 * @pre `bodyVelocity` is finite and horizontal.
			 */
			void
			advance (GaitState< precision_t > & state, precision_t deltaSeconds, const Math::Vector< 3, precision_t > & bodyVelocity) const noexcept
			{
				state.velocity = this->follow(state.velocity, bodyVelocity, deltaSeconds);
				state.restTime = wrapPlaybackTime(state.restTime + deltaSeconds, m_rest->duration(), PlaybackWrap::Loop).time;
				state.stride = this->advanceStride(state, {.seconds = deltaSeconds, .bodySpeed = bodyVelocity.length()});
			}

			/**
			 * @brief Writes the pose.
			 * @param state The state.
			 * @param skeleton The skeleton the clips drive, the one the legs were found in.
			 * @param pose The pose to write, one element per joint.
			 * @param scratch A working pose of the same size. Its content is lost.
			 */
			void
			evaluate (const GaitState< precision_t > & state, const Skeleton< precision_t > & skeleton, std::span< JointPose< precision_t > > pose, std::span< JointPose< precision_t > > scratch) const noexcept
			{
				const auto parts = this->parts(state);
				/* NOTE: A clip alone has its feet in place. */
				const auto * legs = parts.size() > 1 && m_legs.has_value() ? &*m_legs : nullptr;

				Feet feet{};
				precision_t total{0};

				for ( const auto & part : parts )
				{
					const auto isFirst = total <= Zero;
					const auto sampled = isFirst ? pose : scratch;

					sampleClipPose(*part.clip, skeleton, part.time, sampled);

					total += part.weight;

					/* The share of this clip among those mixed so far: at the end each one has its own. */
					const auto share = isFirst ? One : part.weight / total;

					if ( legs != nullptr )
					{
						feet.left = mixJointPose(feet.left, jointInCharacter(skeleton, std::span< const JointPose< precision_t > >{sampled}, legs->left.limb.end), share);
						feet.right = mixJointPose(feet.right, jointInCharacter(skeleton, std::span< const JointPose< precision_t > >{sampled}, legs->right.limb.end), share);
					}

					if ( !isFirst )
					{
						mixPose(pose, std::span< const JointPose< precision_t > >{scratch}, share);
					}
				}

				if ( legs != nullptr )
				{
					placeFoot(skeleton, pose, legs->left, feet.left);
					placeFoot(skeleton, pose, legs->right, feet.right);
				}
			}

		private:

			using Vector = Math::Vector< 3, precision_t >;

			static constexpr precision_t Zero{0};
			static constexpr precision_t One{1};
			static constexpr precision_t Two{2};
			static constexpr precision_t Half{static_cast< precision_t >(0.5)};

			/**
			 * @brief What a pace has in a pose.
			 */
			struct Place final
			{
				/** @brief Its share. */
				precision_t weight{0};
				/** @brief The place in the stride. */
				precision_t stride{0};
			};

			/**
			 * @brief The two feet of a pose, in the space of the character.
			 */
			struct Feet final
			{
				JointPose< precision_t > left;
				JointPose< precision_t > right;
			};

			/**
			 * @brief A pace in one direction: the two gaits beside it.
			 */
			struct Way final
			{
				const Gait< precision_t > * first{nullptr};
				/** @brief Null when the first one is alone. */
				const Gait< precision_t > * second{nullptr};
				/** @brief The share of the second one. The first one has the rest of it. */
				precision_t share{0};
				/** @brief The speed of the pace that way. */
				precision_t speed{0};
			};

			/**
			 * @brief The two paces a velocity falls between: a pace, and the one under it or the rest.
			 */
			struct Mix final
			{
				/** @brief The faster one. */
				const Ring * upper{nullptr};
				/** @brief The slower one. Null when it is the clip at rest, or when the upper one is alone. */
				const Ring * lower{nullptr};
				/** @brief The share of the faster one. The other one has the rest of it. */
				precision_t share{1};
				/** @brief The way the velocity goes, of unit length. */
				Vector direction{0, 0, 1};
			};

			/**
			 * @brief A step of the mix, from the landing of a foot to that of the other.
			 */
			struct Step final
			{
				/** @brief How long it lasts at the pace of the clips, in seconds. */
				precision_t duration{0};
				/** @brief The ground it covers. */
				precision_t ground{0};
			};

			/**
			 * @brief What a pace brings to the steps of the mix.
			 */
			struct Shares final
			{
				/** @brief Its share of how long they last. */
				precision_t rhythm{0};
				/** @brief Its share of the ground they cover. */
				precision_t ground{0};
			};

			/**
			 * @brief The time that passes, and what the body does during it.
			 */
			struct Elapsed final
			{
				/** @brief How long, in seconds. */
				precision_t seconds{0};
				/** @brief The speed of the body. */
				precision_t bodySpeed{0};
			};

			/**
			 * @brief Constructs an empty blend. build() fills it.
			 */
			GaitBlend () noexcept = default;

			/**
			 * @brief Returns whether a gait can be mixed.
			 * @param gait The gait.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isUsable (const Gait< precision_t > & gait) noexcept
			{
				/* NOTE: Written so that a value that is not a number fails. */
				const auto isPhase = [] (precision_t phase) {
					return phase >= Zero && phase < One;
				};

				if ( gait.clip == nullptr || !(gait.clip->duration() > Zero) || !isPhase(gait.leftContact) || !isPhase(gait.rightContact) )
				{
					return false;
				}

				const auto step = firstStep(gait);
				const auto speed = gait.velocity.length();

				return step >= MinStep && step <= One - MinStep && std::isfinite(speed) && speed > Zero && gait.velocity[Math::Y] == Zero;
			}

			/**
			 * @brief Returns the sine of the turn from a direction to another, from +Z toward +X, times their lengths.
			 * @param from The first direction.
			 * @param to The second one.
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			turn (const Vector & from, const Vector & to) noexcept
			{
				return (from[Math::Z] * to[Math::X]) - (from[Math::X] * to[Math::Z]);
			}

			/**
			 * @brief Makes a ring from the gaits of a pace, put in the order of their directions.
			 * @param pace The pace.
			 * @return std::optional< Ring > Nothing when a gait is unusable, or when they are neither one nor all around.
			 */
			[[nodiscard]]
			static
			std::optional< Ring >
			makeRing (const Pace< precision_t > & pace) noexcept
			{
				if ( pace.gaits.empty() || pace.gaits.size() > MaxDirections || !std::ranges::all_of(pace.gaits, isUsable) )
				{
					return std::nullopt;
				}

				Ring ring;

				for ( const auto & gait : pace.gaits )
				{
					ring.push_back(gait);
				}

				if ( ring.size() == 1 )
				{
					return ring;
				}

				std::sort(ring.begin(), ring.end(), [] (const auto & left, const auto & right) {
					return Math::arcTangent2(left.velocity[Math::X], left.velocity[Math::Z]) < Math::arcTangent2(right.velocity[Math::X], right.velocity[Math::Z]);
				});

				for ( size_t index = 0; index < ring.size(); ++index )
				{
					const auto & from = ring[index].velocity;
					const auto & to = ring[(index + 1) % ring.size()].velocity;

					/* Under half a turn between them, and not the same direction twice. */
					if ( turn(from, to) < MinTurn * from.length() * to.length() )
					{
						return std::nullopt;
					}
				}

				return ring;
			}

			/**
			 * @brief Returns whether a pace is faster than another in every direction.
			 * @note Looked at in the directions of their gaits alone: between two of them, the inverse of the speed of a ring is
			 * linear.
			 * @param faster The pace.
			 * @param slower The other one.
			 * @return bool False as well when one is a ring and the other is not.
			 */
			[[nodiscard]]
			static
			bool
			isFaster (const Ring & faster, const Ring & slower) noexcept
			{
				if ( (faster.size() == 1) != (slower.size() == 1) )
				{
					return false;
				}

				const auto holds = [&faster, &slower] (const Gait< precision_t > & gait) {
					const auto direction = gait.velocity.normalized();

					return wayAt(faster, direction).speed > wayAt(slower, direction).speed;
				};

				return std::all_of(faster.begin(), faster.end(), holds) && std::all_of(slower.begin(), slower.end(), holds);
			}

			/**
			 * @brief Finds a pace in one direction.
			 * @param ring The pace.
			 * @param direction The direction, of unit length.
			 * @return Way
			 */
			[[nodiscard]]
			static
			Way
			wayAt (const Ring & ring, const Vector & direction) noexcept
			{
				if ( ring.size() == 1 )
				{
					return {.first = &ring.front(), .second = nullptr, .share = Zero, .speed = ring.front().velocity.length()};
				}

				Way way;
				auto inside = -One;

				for ( size_t index = 0; index < ring.size(); ++index )
				{
					const auto & first = ring[index];
					const auto & second = ring[(index + 1) % ring.size()];
					const auto whole = turn(first.velocity, second.velocity);

					/* The direction as a sum of the two velocities: it is between them when it takes a part of each. */
					const auto ofFirst = turn(direction, second.velocity) / whole;
					const auto ofSecond = turn(first.velocity, direction) / whole;

					/* NOTE: The rounding may leave a direction just outside its two gaits: the best of them all is kept. Weighed
					 * by the speeds, a pair does not win for being slow. */
					const auto least = std::min(ofFirst * first.velocity.length(), ofSecond * second.velocity.length());

					if ( way.first != nullptr && least <= inside )
					{
						continue;
					}

					const auto parts = std::array{std::max(ofFirst, Zero), std::max(ofSecond, Zero)};

					/* The two clips are played over the same step, whatever their lengths: what adds up to the direction is the
					 * ground of their cycles, not their speeds. */
					const auto firstCycles = parts[0] / first.clip->duration();
					const auto secondCycles = parts[1] / second.clip->duration();

					inside = least;
					way = {.first = &first, .second = &second, .share = secondCycles / (firstCycles + secondCycles), .speed = One / (parts[0] + parts[1])};
				}

				return way;
			}

			/**
			 * @brief Adds the clips of a pace to a pose.
			 * @param parts The clips of the pose.
			 * @param way The pace, in the direction of the character.
			 * @param place What the pace has in the pose.
			 */
			static
			void
			addParts (Parts & parts, const Way & way, const Place & place) noexcept
			{
				const auto add = [&parts, &place] (const Gait< precision_t > & gait, precision_t share) {
					/* NOTE: Two paces of two gaits are MaxParts, and the rest comes with a single pace. */
					if ( share > Zero )
					{
						parts.push_back({.clip = gait.clip.get(), .weight = share, .time = gaitTime(gait, place.stride)});
					}
				};

				add(*way.first, place.weight * (One - way.share));

				if ( way.second != nullptr )
				{
					add(*way.second, place.weight * way.share);
				}
			}

			/**
			 * @brief Brings a phase back into [0, 1).
			 * @param phase The phase.
			 * @pre In [0, 2).
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			wrapPhase (precision_t phase) noexcept
			{
				return phase >= One ? phase - One : phase;
			}

			/**
			 * @brief Returns the share of the cycle between the landing of the left foot and that of the right one.
			 * @param gait The gait.
			 * @return precision_t In [0, 1).
			 */
			[[nodiscard]]
			static
			precision_t
			firstStep (const Gait< precision_t > & gait) noexcept
			{
				return wrapPhase(gait.rightContact - gait.leftContact + One);
			}

			/**
			 * @brief Returns the time inside the clip of a gait, in seconds.
			 * @param gait The gait.
			 * @param stride The place in the stride (GaitState::stride).
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			gaitTime (const Gait< precision_t > & gait, precision_t stride) noexcept
			{
				const auto step = firstStep(gait);

				/* Two steps, each stretched over half of the stride. */
				const auto halves = stride * Two;
				const auto phase = gait.leftContact + (halves < One ? step * halves : step + ((One - step) * (halves - One)));

				return wrapPhase(phase) * gait.clip->duration();
			}

			/**
			 * @brief Moves the velocity the legs show toward the one of the body.
			 * @note As a vector: from a velocity to the opposite one it goes through the rest, as a body that brakes and leaves again.
			 * @param velocity The velocity the legs show.
			 * @param bodyVelocity The velocity of the body.
			 * @param seconds The time that passes.
			 * @return Vector
			 */
			[[nodiscard]]
			Vector
			follow (const Vector & velocity, const Vector & bodyVelocity, precision_t seconds) const noexcept
			{
				/* NOTE: An exponential reaches 95 % of its way after three times its time constant. */
				const auto left = (velocity - bodyVelocity) * Math::exponential(static_cast< precision_t >(-3) * seconds / ResponseTime);

				/* It would never arrive: under a thousandth of a walk it has, and a body at rest plays its rest alone. */
				return left.length() < m_paces.front().front().velocity.length() * static_cast< precision_t >(0.001) ? bodyVelocity : bodyVelocity + left;
			}

			/**
			 * @brief Finds what a velocity is a mix of.
			 * @param velocity The velocity the legs show.
			 * @return Mix
			 */
			[[nodiscard]]
			Mix
			mixAt (const Vector & velocity) const noexcept
			{
				const auto speed = velocity.length();

				Mix mix;

				if ( speed > Zero )
				{
					mix.direction = velocity / speed;
				}

				precision_t slower{0};

				for ( const auto & pace : m_paces )
				{
					const auto faster = wayAt(pace, mix.direction).speed;

					mix.lower = mix.upper;
					mix.upper = &pace;

					if ( speed < faster )
					{
						mix.share = (speed - slower) / (faster - slower);

						return mix;
					}

					slower = faster;
				}

				/* Beyond the last pace: it is alone. */
				mix.lower = nullptr;
				mix.share = One;

				return mix;
			}

			/**
			 * @brief Adds the two steps of a pace to those of the mix.
			 * @param steps The steps of the mix.
			 * @param way The pace, in the direction of the character.
			 * @param shares What it brings to the mix.
			 */
			static
			void
			addTo (std::array< Step, 2 > & steps, const Way & way, const Shares & shares) noexcept
			{
				const auto add = [&steps, &way, &shares] (const Gait< precision_t > & gait, precision_t share) {
					const auto step = firstStep(gait);
					const auto first = gait.clip->duration() * step * share;
					const auto second = gait.clip->duration() * (One - step) * share;

					/* NOTE: The two gaits of a pace are mixed so that together they go its way, at its speed. */
					steps[0].duration += shares.rhythm * first;
					steps[0].ground += shares.ground * first * way.speed;
					steps[1].duration += shares.rhythm * second;
					steps[1].ground += shares.ground * second * way.speed;
				};

				add(*way.first, One - way.share);

				if ( way.second != nullptr )
				{
					add(*way.second, way.share);
				}
			}

			/**
			 * @brief Returns the place in the stride after a time.
			 * @param state The state, its velocity already up to date.
			 * @param elapsed The time that passes, and the speed of the body.
			 * @return precision_t In [0, 1).
			 */
			[[nodiscard]]
			precision_t
			advanceStride (const GaitState< precision_t > & state, const Elapsed & elapsed) const noexcept
			{
				if ( elapsed.bodySpeed <= Zero )
				{
					return state.stride;
				}

				const auto mix = this->mixAt(state.velocity);

				/* The two steps of the mix: from the left foot to the right one, then back. The rest covers no ground, and has no
				 * rhythm: it leaves it to the pace. */
				std::array< Step, 2 > steps{};

				addTo(steps, wayAt(*mix.upper, mix.direction), {.rhythm = mix.lower == nullptr ? One : mix.share, .ground = mix.share});

				if ( mix.lower != nullptr )
				{
					addTo(steps, wayAt(*mix.lower, mix.direction), {.rhythm = One - mix.share, .ground = One - mix.share});
				}

				/* A step lasts what the body takes to cover its ground: the foot that is down goes back as fast as the body goes
				 * forward. MaxRate bounds it. */
				const auto firstDuration = std::max(steps[0].ground / elapsed.bodySpeed, steps[0].duration / MaxRate);
				const auto secondDuration = std::max(steps[1].ground / elapsed.bodySpeed, steps[1].duration / MaxRate);

				/* Whole cycles come back to the same place. */
				auto remaining = std::fmod(elapsed.seconds, firstDuration + secondDuration);
				auto stride = state.stride;

				/* NOTE: Less than a cycle crosses two landings at most, so it is spent in three goes at most. */
				for ( size_t go = 0; go < 3; ++go )
				{
					const auto inFirst = stride < Half;
					const auto duration = inFirst ? firstDuration : secondDuration;
					const auto end = inFirst ? Half : One;
					const auto needed = (end - stride) * Two * duration;

					if ( remaining < needed )
					{
						/* NOTE: The rounding must not reach the end: a stride is under 1. */
						return std::min(stride + (remaining / (Two * duration)), std::nextafter(end, Zero));
					}

					remaining -= needed;
					stride = inFirst ? Half : Zero;
				}

				return stride;
			}

			/**
			 * @brief Folds a leg so that its foot is where it was mixed.
			 * @param skeleton The skeleton.
			 * @param pose The pose to change.
			 * @param leg The leg.
			 * @param foot The place of its foot, in the space of the character.
			 */
			static
			void
			placeFoot (const Skeleton< precision_t > & skeleton, std::span< JointPose< precision_t > > pose, const GaitLeg< precision_t > & leg, const JointPose< precision_t > & foot) noexcept
			{
				const auto rotation = foot.rotation.normalized();

				reachWithLimb(skeleton, pose, leg.limb, LimbTarget< precision_t >{.position = foot.translation, .rotation = rotation, .bend = rotation * leg.facing});
			}

			std::string m_name;
			std::shared_ptr< const AnimationClip< precision_t > > m_rest;
			StaticVector< Ring, MaxPaces > m_paces;
			std::optional< GaitLegs< precision_t > > m_legs;
	};

	using GaitBlendF = GaitBlend< float >;
	using GaitBlendD = GaitBlend< double >;
}

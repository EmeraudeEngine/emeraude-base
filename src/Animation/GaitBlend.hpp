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

/* Local inclusions. */
#include "AnimationClip.hpp"
#include "JointPose.hpp"
#include "Math/Base.hpp"
#include "PlaybackWrap.hpp"
#include "Skeleton.hpp"
#include "StaticVector.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief A walk or a run, as GaitBlend mixes it.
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
		/** @brief The speed at which its feet do not slide, in the unit the blend is driven with. */
		precision_t speed{0};
	};

	/**
	 * @brief Where a character is in a GaitBlend: everything its pose depends on.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct GaitState final
	{
		/** @brief The speed the legs show. It follows the speed of the body with a short delay (GaitBlend::ResponseTime). */
		precision_t speed{0};
		/** @brief The place in the stride, common to every gait: 0 when the left foot lands, 0.5 when the right one does. */
		precision_t stride{0};
		/** @brief The time inside the clip at rest, in seconds. */
		precision_t restTime{0};
	};

	/**
	 * @brief The clips of a character at rest, walking and running, mixed by its speed.
	 *
	 * At a speed between those of two gaits the pose is a mix of both; under the slowest one, a mix of it and of the clip at
	 * rest: the stride shrinks down to nothing, without a threshold. The gaits share ONE place in the stride, counted from
	 * one landing of a foot to the next: the same foot is down in both whatever the length and the rhythm of their clips.
	 * Each step lasts what the body takes to cover its ground: the foot that is down does not slide.
	 *
	 * @note Immutable, so one blend is shared by every character of a kind. What changes is in a GaitState, and the pose is a
	 * function of it alone.
	 * @note The speeds are in the unit the maker of the blend chose: it scales those of analyzeGait().
	 * @note References: S. I. Park, H. J. Shin, S. Y. Shin, "On-line locomotion generation based on motion blending", SCA
	 * 2002 (the common stride, its rate mixed from the clips'); L. Kovar, M. Gleicher, "Flexible automatic motion blending
	 * with registration curves", SCA 2003.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class GaitBlend final
	{
		public:

			/** @brief The most gaits a blend mixes, the rest not counted. */
			static constexpr size_t MaxGaits{4};

			/** @brief How long the legs take to follow a sudden change of speed, in seconds: 95 % of it is done by then. */
			static constexpr precision_t ResponseTime{static_cast< precision_t >(0.2)};

			/** @brief The most a gait is accelerated to keep up with the body: beyond, the feet slide. */
			static constexpr precision_t MaxRate{static_cast< precision_t >(1.5)};

			/** @brief The shortest step a gait may have, from a foot to the other, as a share of its cycle. */
			static constexpr precision_t MinStep{static_cast< precision_t >(0.02)};

			/**
			 * @brief Builds a blend.
			 * @param name The name it is played by.
			 * @param rest The clip at rest. It loops.
			 * @param gaits The gaits, from the slowest to the fastest.
			 * @return std::optional< GaitBlend > Nothing when the rest is null, there is no gait or more than MaxGaits, or one of
			 * them is unusable: no clip, no duration, a contact outside [0, 1), its two feet landing together (MinStep), a
			 * speed that is not finite and positive, or not over the one before. A run found slower than the walk is a clip
			 * misread: sorting them would hide it.
			 */
			[[nodiscard]]
			static
			std::optional< GaitBlend >
			build (std::string name, std::shared_ptr< const AnimationClip< precision_t > > rest, std::span< const Gait< precision_t > > gaits) noexcept
			{
				if ( rest == nullptr || gaits.empty() || gaits.size() > MaxGaits )
				{
					return std::nullopt;
				}

				GaitBlend blend;
				blend.m_name = std::move(name);
				blend.m_rest = std::move(rest);

				for ( const auto & gait : gaits )
				{
					if ( !isUsable(gait) || (!blend.m_gaits.empty() && gait.speed <= blend.m_gaits.back().speed) )
					{
						return std::nullopt;
					}

					blend.m_gaits.push_back(gait);
				}

				return blend;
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
			 * @brief Returns the gaits, from the slowest to the fastest.
			 * @return std::span< const Gait< precision_t > >
			 */
			[[nodiscard]]
			std::span< const Gait< precision_t > >
			gaits () const noexcept
			{
				return std::span< const Gait< precision_t > >(m_gaits.data(), m_gaits.size());
			}

			/**
			 * @brief Returns the share of the clip at rest in the pose.
			 * @param speed The speed the legs show (GaitState::speed).
			 * @return precision_t In [0, 1].
			 */
			[[nodiscard]]
			precision_t
			restWeight (precision_t speed) const noexcept
			{
				const auto mix = this->mixAt(speed);

				return mix.fromRest ? One - mix.share : Zero;
			}

			/**
			 * @brief Returns the share of a gait in the pose. With the rest, the shares add up to 1.
			 * @param index The index in gaits().
			 * @param speed The speed the legs show (GaitState::speed).
			 * @return precision_t In [0, 1]; 0 when there is no such gait.
			 */
			[[nodiscard]]
			precision_t
			gaitWeight (size_t index, precision_t speed) const noexcept
			{
				const auto mix = this->mixAt(speed);

				if ( index == mix.upper )
				{
					return mix.share;
				}

				return !mix.fromRest && index + 1 == mix.upper ? One - mix.share : Zero;
			}

			/**
			 * @brief Returns the time inside the clip of a gait, in seconds.
			 * @param index The index in gaits().
			 * @pre `index` is a gait.
			 * @param stride The place in the stride (GaitState::stride).
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			gaitTime (size_t index, precision_t stride) const noexcept
			{
				const auto & gait = m_gaits[index];
				const auto step = firstStep(gait);

				/* Two steps, each stretched over half of the stride. */
				const auto halves = stride * Two;
				const auto phase = gait.leftContact + (halves < One ? step * halves : step + ((One - step) * (halves - One)));

				return wrapPhase(phase) * gait.clip->duration();
			}

			/**
			 * @brief Moves a character on.
			 * @note At a settled speed the result does not depend on how the time is cut into steps.
			 * @param state The state to change.
			 * @param deltaSeconds The time elapsed, in seconds.
			 * @pre `deltaSeconds` is finite, 0 or more.
			 * @param bodySpeed The speed of the body.
			 * @pre `bodySpeed` is finite, 0 or more.
			 */
			void
			advance (GaitState< precision_t > & state, precision_t deltaSeconds, precision_t bodySpeed) const noexcept
			{
				const Elapsed elapsed{.seconds = deltaSeconds, .bodySpeed = bodySpeed};

				state.speed = this->follow(state.speed, elapsed);
				state.restTime = wrapPlaybackTime(state.restTime + deltaSeconds, m_rest->duration(), PlaybackWrap::Loop).time;
				state.stride = this->advanceStride(state, elapsed);
			}

			/**
			 * @brief Writes the pose.
			 * @param state The state.
			 * @param skeleton The skeleton the clips drive.
			 * @param pose The pose to write, one element per joint.
			 * @param scratch A working pose of the same size. Its content is lost.
			 */
			void
			evaluate (const GaitState< precision_t > & state, const Skeleton< precision_t > & skeleton, std::span< JointPose< precision_t > > pose, std::span< JointPose< precision_t > > scratch) const noexcept
			{
				const auto mix = this->mixAt(state.speed);
				const auto & upper = m_gaits[mix.upper];
				const auto upperTime = this->gaitTime(mix.upper, state.stride);

				if ( mix.share >= One )
				{
					sampleClipPose(*upper.clip, skeleton, upperTime, pose);

					return;
				}

				if ( mix.fromRest )
				{
					sampleClipPose(*m_rest, skeleton, state.restTime, pose);
				}
				else
				{
					sampleClipPose(*m_gaits[mix.upper - 1].clip, skeleton, this->gaitTime(mix.upper - 1, state.stride), pose);
				}

				if ( mix.share <= Zero )
				{
					return;
				}

				sampleClipPose(*upper.clip, skeleton, upperTime, scratch);
				mixPose(pose, std::span< const JointPose< precision_t > >{scratch}, mix.share);
			}

		private:

			static constexpr precision_t Zero{0};
			static constexpr precision_t One{1};
			static constexpr precision_t Two{2};
			static constexpr precision_t Half{static_cast< precision_t >(0.5)};

			/**
			 * @brief The two clips a speed falls between: a gait, and the one under it or the rest.
			 */
			struct Mix final
			{
				/** @brief The index of the faster one. */
				size_t upper{0};
				/** @brief Its share. The other one has the rest of it. */
				precision_t share{1};
				/** @brief Whether the slower one is the clip at rest, else the gait before `upper`. */
				bool fromRest{false};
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
			 * @brief What a gait brings to the steps of the mix.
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

				return step >= MinStep && step <= One - MinStep && std::isfinite(gait.speed) && gait.speed > Zero;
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
			 * @brief Moves the speed the legs show toward the one of the body.
			 * @param speed The speed the legs show.
			 * @param elapsed The time that passes, and the speed of the body.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			follow (precision_t speed, const Elapsed & elapsed) const noexcept
			{
				/* NOTE: An exponential reaches 95 % of its way after three times its time constant. */
				const auto left = (speed - elapsed.bodySpeed) * Math::exponential(static_cast< precision_t >(-3) * elapsed.seconds / ResponseTime);

				/* It would never arrive: under a thousandth of a walk it has, and a body at rest plays its rest alone. */
				return std::abs(left) < m_gaits.front().speed * static_cast< precision_t >(0.001) ? elapsed.bodySpeed : elapsed.bodySpeed + left;
			}

			/**
			 * @brief Finds what a speed is a mix of.
			 * @param speed The speed the legs show.
			 * @return Mix
			 */
			[[nodiscard]]
			Mix
			mixAt (precision_t speed) const noexcept
			{
				if ( speed < m_gaits.front().speed )
				{
					return {.upper = 0, .share = speed / m_gaits.front().speed, .fromRest = true};
				}

				for ( size_t index = 1; index < m_gaits.size(); ++index )
				{
					const auto slower = m_gaits[index - 1].speed;
					const auto faster = m_gaits[index].speed;

					if ( speed < faster )
					{
						return {.upper = index, .share = (speed - slower) / (faster - slower), .fromRest = false};
					}
				}

				return {.upper = m_gaits.size() - 1, .share = One, .fromRest = false};
			}

			/**
			 * @brief Adds the two steps of a gait to those of the mix.
			 * @param steps The steps of the mix.
			 * @param gait The gait.
			 * @param shares What it brings to the mix.
			 */
			static
			void
			addTo (std::array< Step, 2 > & steps, const Gait< precision_t > & gait, const Shares & shares) noexcept
			{
				const auto step = firstStep(gait);
				const auto first = gait.clip->duration() * step;
				const auto second = gait.clip->duration() * (One - step);

				steps[0].duration += shares.rhythm * first;
				steps[0].ground += shares.ground * first * gait.speed;
				steps[1].duration += shares.rhythm * second;
				steps[1].ground += shares.ground * second * gait.speed;
			}

			/**
			 * @brief Returns the place in the stride after a time.
			 * @param state The state, its speed already up to date.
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

				const auto mix = this->mixAt(state.speed);

				/* The two steps of the mix: from the left foot to the right one, then back. The rest covers no ground, and has no
				 * rhythm: it leaves it to the gait. */
				std::array< Step, 2 > steps{};

				addTo(steps, m_gaits[mix.upper], {.rhythm = mix.fromRest ? One : mix.share, .ground = mix.share});

				if ( !mix.fromRest && mix.upper > 0 )
				{
					addTo(steps, m_gaits[mix.upper - 1], {.rhythm = One - mix.share, .ground = One - mix.share});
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

			std::string m_name;
			std::shared_ptr< const AnimationClip< precision_t > > m_rest;
			StaticVector< Gait< precision_t >, MaxGaits > m_gaits;
	};

	using GaitBlendF = GaitBlend< float >;
	using GaitBlendD = GaitBlend< double >;
}

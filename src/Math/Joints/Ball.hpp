/*
 * src/Math/Joints/Ball.hpp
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
#include <numbers>
#include <optional>
#include <string_view>
#include <type_traits>

/* Local inclusions for usages. */
#include "Answers.hpp"
#include "AxisSettings.hpp"
#include "CountedAngle.hpp"
#include "DrivenAxis.hpp"
#include "HeldPoint.hpp"
#include "HeldSwing.hpp"
#include "HeldTurn.hpp"
#include "Load.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "Placement.hpp"
#include "Row.hpp"
#include "Softness.hpp"
#include "TurnAboutPoint.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief What a ball joint lets its bodies do. Default: they turn freely about the point.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct BallSettings final
	{
		/** @brief How far the axis of B leans from the one of A, in radians: the angle of a cone from its axis to its side, 0 to Pi. Nothing: as far as it wants. */
		std::optional< precision_t > cone{std::nullopt};
		/** @brief Between which angles B turns about its own axis, in radians. Nothing: it turns freely. */
		std::optional< AxisLimits< precision_t > > twist{std::nullopt};
		/** @brief What it takes to turn B, in newton metres. */
		precision_t friction{0};
		/** @brief Brings B back to an orientation. A frequency of 0: no spring. */
		Spring< precision_t > spring{};
		/** @brief The orientation the spring brings B back to, from the one where the joint was made, in the axes of the joint. Of unit length. */
		Quaternion< precision_t > rest{};
	};

	/**
	 * @brief Returns what is wrong with the settings of a ball joint.
	 * @param settings The settings.
	 * @return std::string_view Empty when nothing is.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	std::string_view
	faultOf (const BallSettings< precision_t > & settings) noexcept
	{
		if ( settings.cone.has_value() && !(*settings.cone >= precision_t{0} && *settings.cone <= std::numbers::pi_v< precision_t >) )
		{
			return "the angle of its cone goes from 0 to half a turn";
		}

		if ( settings.twist.has_value() )
		{
			if ( const auto fault = faultOf(*settings.twist); !fault.empty() )
			{
				return fault;
			}
		}

		if ( !std::isfinite(settings.friction) || settings.friction < precision_t{0} )
		{
			return "its friction is finite and not negative";
		}

		/* NOTE: Written so that a number that is not one is refused too. */
		if ( !(std::abs(settings.rest.squaredLength() - precision_t{1}) < static_cast< precision_t >(1e-3)) )
		{
			return "the rest of its spring is an orientation";
		}

		return faultOf(settings.spring);
	}

	/**
	 * @brief A body held by a point of another one, about which it turns: a link of a chain, a trailer, a shoulder.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class Ball final
	{
		public:

			using Settings = BallSettings< precision_t >;

			/**
			 * @brief Begins a step.
			 * @param start Where the joint is.
			 */
			void
			begin (const Start< precision_t > & start) noexcept
			{
				m_start = start;

				const Placement< precision_t > placement{.a = start.a, .b = start.b, .gap = start.gap};

				m_twistAngle.read(placement);
				m_swingAngle = swingOf(placement).angle;
			}

			/**
			 * @brief Applies again the impulses of the last time.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 */
			template< MovingBody body_t >
			void
			warmStart (body_t & bodyA, body_t & bodyB) const noexcept
			{
				const auto placement = placementOf(m_start, bodyA, bodyB);

				m_friction.warmStart(bodyA, bodyB);
				m_spring.warmStart(bodyA, bodyB);
				m_twist.warmStart(bodyA, bodyB, Ball::twistOf(placement));
				m_swing.warmStart(bodyA, bodyB, placement);
				m_point.warmStart(bodyA, bodyB, placement);
			}

			/**
			 * @brief Holds the bodies by the point, and within what they may do.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param settings What they may do. Without fault: faultOf().
			 * @param subStep The time it is solved over.
			 */
			template< MovingBody body_t >
			void
			solve (body_t & bodyA, body_t & bodyB, const Settings & settings, const SubStep< precision_t > & subStep) noexcept
			{
				const auto placement = placementOf(m_start, bodyA, bodyB);
				const auto twist = m_twistAngle.read(placement);

				if ( Ball::isFree(settings) )
				{
					m_friction = {};
					m_spring = {};
					m_twist = {};
					m_swing = {};
					m_point.solve(bodyA, bodyB, placement, massesOf(answersOf(placement.a.lever, placement.b.lever, bodyA, bodyB).point), subStep.firmness());

					return;
				}

				const TurnAboutPoint< precision_t > turn{placement, bodyA, bodyB};

				if ( settings.friction > precision_t{0} )
				{
					m_point.take(turn.pointImpulse(m_friction.rub(bodyA, bodyB, turn, settings.friction * subStep.seconds)));
				}
				else
				{
					m_friction = {};
				}

				/* NOTE: The spring in both passes: the relaxation alone would undo its damping. */
				if ( settings.spring.frequency > precision_t{0} )
				{
					m_point.take(turn.pointImpulse(m_spring.solve(bodyA, bodyB, turn, placement, settings.rest, softnessOf(settings.spring, subStep.seconds))));
				}
				else
				{
					m_spring = {};
				}

				if ( settings.twist.has_value() )
				{
					const auto row = turn.rowOf(Ball::twistOf(placement).turnB);

					m_point.take(row.along * m_twist.solve(bodyA, bodyB, {.row = row, .value = twist}, {.limits = settings.twist}, subStep));
				}
				else
				{
					m_twist = {};
				}

				if ( settings.cone.has_value() )
				{
					m_point.take(turn.pointImpulse(m_swing.solve(bodyA, bodyB, turn, placement, *settings.cone, subStep)));
				}
				else
				{
					m_swing = {};
				}

				/* NOTE: What holds the bodies goes last: of what cannot all be satisfied, that is what is kept. */
				m_point.solve(bodyA, bodyB, placement, turn.pointMasses(), subStep.firmness());
			}

			/**
			 * @brief Returns how far the axis of B leans from the one of A, at the start of the last step.
			 * @return precision_t In radians, 0 to Pi.
			 */
			[[nodiscard]]
			precision_t
			swing () const noexcept
			{
				return m_swingAngle;
			}

			/**
			 * @brief Returns the angle B turned of about its own axis.
			 * @return precision_t In radians.
			 */
			[[nodiscard]]
			precision_t
			twist () const noexcept
			{
				return m_twistAngle.value();
			}

			/**
			 * @brief Returns what the joint gave in the last sub-step, its limits included.
			 * @return Load< precision_t >
			 */
			[[nodiscard]]
			Load< precision_t >
			load () const noexcept
			{
				const auto twist = m_twist.limitImpulse();

				return {.impulse = std::sqrt(m_point.squaredImpulse()), .turn = std::sqrt(m_swing.squaredImpulse() + (twist * twist))};
			}

		private:

			/**
			 * @brief Returns whether nothing acts on the three rotations: a link of a chain.
			 * @param settings What acts on them.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isFree (const Settings & settings) noexcept
			{
				return !(settings.friction > precision_t{0}) && !(settings.spring.frequency > precision_t{0}) && !settings.twist.has_value() && !settings.cone.has_value();
			}

			/**
			 * @brief Returns the way the bodies move when B turns about its own axis, however it leans.
			 * @param placement Where the joint is.
			 * @return Row< precision_t > Nothing when B leans the other way round: its twist means nothing there.
			 */
			[[nodiscard]]
			static
			Row< precision_t >
			twistOf (const Placement< precision_t > & placement) noexcept
			{
				using Vec3 = Vector< 3, precision_t >;

				/* NOTE: The rate of the twist of a swing-twist decomposition is that of the rotation along the axis halfway between the two,
				 * the more so as they lean from one another. */
				const auto axisA = placement.axisOfA();
				const auto axisB = placement.axisOfB();
				const auto share = precision_t{1} + Vec3::dotProduct(axisA, axisB);

				return share > static_cast< precision_t >(1e-3) ? Row< precision_t >::about((axisA + axisB) / share) : Row< precision_t >{};
			}

			Start< precision_t > m_start{};
			CountedAngle< precision_t > m_twistAngle{};
			precision_t m_swingAngle{0};
			HeldTurn< precision_t > m_friction{};
			HeldTurn< precision_t > m_spring{};
			DrivenAxis< precision_t > m_twist{};
			HeldSwing< precision_t > m_swing{};
			HeldPoint< precision_t > m_point{};
	};
}

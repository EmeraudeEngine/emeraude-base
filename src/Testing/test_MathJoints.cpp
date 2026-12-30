/*
 * src/Testing/test_MathJoints.cpp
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

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Math/Base.hpp"
#include "Math/Joints/AxisSettings.hpp"
#include "Math/Joints/Ball.hpp"
#include "Math/Joints/Fixed.hpp"
#include "Math/Joints/Hinge.hpp"
#include "Math/Joints/Load.hpp"
#include "Math/Joints/Placement.hpp"
#include "Math/Joints/Slider.hpp"
#include "Math/Joints/Softness.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/RigidBody.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base::Math;

namespace
{
	using Vec3 = Vector< 3, float >;
	using Quat = Quaternion< float >;

	constexpr float StepSeconds{1.0F / 60.0F};
	constexpr int SubSteps{4};
	constexpr float SubSeconds{StepSeconds / 4.0F};
	constexpr float Gravity{9.81F};

	/** The stiffness of the engine's solver. */
	constexpr Joints::Spring< float > HeldSpring{.frequency = 60.0F, .damping = 2.0F};

	/** A body as the engine's solver has it, with what the test moves it by. */
	struct JointBody final
	{
		Vec3 position;
		Quat orientation;
		Vec3 linearVelocity;
		Vec3 angularVelocity;
		Vec3 deltaPosition;
		Quat deltaRotation;
		Matrix< 3, float > inverseInertia{0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F};
		/** In the axes of the body. */
		Vec3 inverseMoments;
		float inverseMass{0.0F};
	};

	[[nodiscard]]
	Quat
	turnAbout (const Vec3 & axis, float radians)
	{
		Quat turn;
		turn.setFromScaledAxis(axis * radians);

		return turn;
	}

	[[nodiscard]]
	JointBody
	boxBody (const Vec3 & position, float mass, const Vec3 & size)
	{
		const auto inertia = RigidBody::solidBoxInertia(mass, size).value_or(Matrix< 3, float >{});

		JointBody body;
		body.position = position;
		body.inverseMoments = {1.0F / inertia(0, 0), 1.0F / inertia(1, 1), 1.0F / inertia(2, 2)};
		body.inverseMass = 1.0F / mass;

		return body;
	}

	/** Where a joint is on a body, along its axes. */
	struct LocalSide final
	{
		Vec3 anchor;
		Quat frame;
	};

	/** The bodies, and joints of one kind between them: the step of the engine's solver, without its contacts. */
	template< typename joint_t, typename settings_t >
	class JointRig final
	{
		public:

			struct Link final
			{
				joint_t joint{};
				settings_t settings{};
				size_t a{0};
				size_t b{0};
				LocalSide sideA{};
				LocalSide sideB{};
			};

			/** The body 0 holds the others: nothing moves it. */
			JointRig ()
			{
				bodies.emplace_back();
			}

			/** Joins two bodies where they are. */
			void
			join (std::pair< size_t, size_t > pair, const Vec3 & point, const Quat & frame, const settings_t & settings)
			{
				links.push_back({.settings = settings, .a = pair.first, .b = pair.second, .sideA = this->localSide(pair.first, point, frame), .sideB = this->localSide(pair.second, point, frame)});
			}

			void
			step ()
			{
				for ( auto & body : bodies )
				{
					body.deltaPosition = {};
					body.deltaRotation = Quat{};

					const auto rotation = body.orientation.rotationMatrix();
					const Matrix< 3, float > moments{body.inverseMoments[X], 0.0F, 0.0F, 0.0F, body.inverseMoments[Y], 0.0F, 0.0F, 0.0F, body.inverseMoments[Z]};
					auto back = rotation;

					body.inverseInertia = rotation * moments * back.transpose();
				}

				for ( auto & link : links )
				{
					link.joint.begin(this->startOf(link));
				}

				for ( int index = 0; index < SubSteps; ++index )
				{
					this->subStep();
				}
			}

			void
			run (float seconds)
			{
				for ( int count = static_cast< int >(std::lround(seconds / StepSeconds)); count > 0; --count )
				{
					this->step();
				}
			}

			/** How far the two points of a joint are from each other. */
			[[nodiscard]]
			float
			gapOf (size_t index) const
			{
				return this->startOf(links[index]).gap.length();
			}

			std::vector< JointBody > bodies;
			std::vector< Link > links;
			Vec3 gravity{0.0F, -Gravity, 0.0F};
			Vec3 torque;

		private:

			[[nodiscard]]
			LocalSide
			localSide (size_t index, const Vec3 & point, const Quat & frame) const
			{
				const auto & body = bodies[index];
				const auto back = body.orientation.conjugated();

				return {.anchor = back.rotatedVector(point - body.position), .frame = back * frame};
			}

			[[nodiscard]]
			Joints::Start< float >
			startOf (const Link & link) const
			{
				const auto & a = bodies[link.a];
				const auto & b = bodies[link.b];
				const auto leverA = a.orientation.rotatedVector(link.sideA.anchor);
				const auto leverB = b.orientation.rotatedVector(link.sideB.anchor);

				return {
					.a = {.lever = leverA, .frame = a.orientation * link.sideA.frame},
					.b = {.lever = leverB, .frame = b.orientation * link.sideB.frame},
					.gap = (b.position + leverB) - (a.position + leverA)
				};
			}

			void
			solve (bool isCorrecting)
			{
				const Joints::SubStep< float > subStep{.seconds = SubSeconds, .held = Joints::softnessOf(HeldSpring, SubSeconds), .isCorrecting = isCorrecting};

				for ( auto & link : links )
				{
					if constexpr ( requires { link.joint.solve(bodies[link.a], bodies[link.b], subStep); } )
					{
						link.joint.solve(bodies[link.a], bodies[link.b], subStep);
					}
					else
					{
						link.joint.solve(bodies[link.a], bodies[link.b], link.settings, subStep);
					}
				}
			}

			void
			subStep ()
			{
				for ( auto & body : bodies )
				{
					if ( body.inverseMass > 0.0F )
					{
						body.linearVelocity += gravity * SubSeconds;
						body.angularVelocity += body.inverseInertia * (torque * SubSeconds);
					}
				}

				for ( const auto & link : links )
				{
					link.joint.warmStart(bodies[link.a], bodies[link.b]);
				}

				this->solve(true);

				for ( auto & body : bodies )
				{
					body.position += body.linearVelocity * SubSeconds;
					body.deltaPosition += body.linearVelocity * SubSeconds;
					body.orientation = RigidBody::integrateOrientation(body.orientation, body.angularVelocity, SubSeconds);
					body.deltaRotation = RigidBody::integrateOrientation(body.deltaRotation, body.angularVelocity, SubSeconds);
				}

				this->solve(false);
			}
	};

	using HingeRig = JointRig< Joints::Hinge< float >, Joints::AxisSettings< float > >;
	using SliderRig = JointRig< Joints::Slider< float >, Joints::AxisSettings< float > >;
	using BallRig = JointRig< Joints::Ball< float >, Joints::BallSettings< float > >;
	using FixedRig = JointRig< Joints::Fixed< float >, int >;

	/** Turns the X axis of a joint to another one. */
	[[nodiscard]]
	Quat
	frameAlong (const Vec3 & axis)
	{
		Quat frame;
		frame.rotationFromTo(Vec3{1.0F, 0.0F, 0.0F}, axis);

		return frame;
	}

	/** A door of 20 kg, 1 m wide and 2 m high, its hinges on its left side, along the vertical. */
	[[nodiscard]]
	HingeRig
	door (const Joints::AxisSettings< float > & settings)
	{
		HingeRig rig;

		rig.bodies.push_back(boxBody({0.5F, 1.0F, 0.0F}, 20.0F, {1.0F, 2.0F, 0.05F}));
		rig.join({0, 1}, {0.0F, 1.0F, 0.0F}, frameAlong({0.0F, 1.0F, 0.0F}), settings);

		return rig;
	}

	/** A cabin of 100 kg that slides up and down. */
	[[nodiscard]]
	SliderRig
	lift (const Joints::AxisSettings< float > & settings)
	{
		SliderRig rig;

		rig.bodies.push_back(boxBody({2.0F, 1.0F, 0.0F}, 100.0F, {2.0F, 0.2F, 2.0F}));
		rig.join({0, 1}, {0.0F, 1.0F, 0.0F}, frameAlong({0.0F, 1.0F, 0.0F}), settings);

		return rig;
	}

	/** Links of 1 kg and 0.2 m that hang from the body 0, one under the other. */
	[[nodiscard]]
	BallRig
	chain (size_t count)
	{
		BallRig rig;

		for ( size_t index = 0; index < count; ++index )
		{
			const auto top = -0.2F * static_cast< float >(index);

			rig.bodies.push_back(boxBody({0.0F, top - 0.1F, 0.0F}, 1.0F, {0.05F, 0.2F, 0.05F}));
			rig.join({index, index + 1}, {0.0F, top, 0.0F}, frameAlong({0.0F, -1.0F, 0.0F}), {});
		}

		return rig;
	}

	/** The largest gap between the two points of any joint. */
	template< typename rig_t >
	[[nodiscard]]
	float
	widestGap (const rig_t & rig)
	{
		float widest = 0.0F;

		for ( size_t index = 0; index < rig.links.size(); ++index )
		{
			widest = std::max(widest, rig.gapOf(index));
		}

		return widest;
	}

	/** What moves in the world: the energy of the bodies, their height included. */
	template< typename rig_t >
	[[nodiscard]]
	float
	energyOf (const rig_t & rig)
	{
		float energy = 0.0F;

		for ( const auto & body : rig.bodies )
		{
			if ( body.inverseMass > 0.0F )
			{
				const auto spin = body.orientation.conjugated().rotatedVector(body.angularVelocity);

				energy += ((0.5F * body.linearVelocity.lengthSquared()) + (Gravity * body.position[Y])) / body.inverseMass;
				energy += 0.5F * ((spin[X] * spin[X] / body.inverseMoments[X]) + (spin[Y] * spin[Y] / body.inverseMoments[Y]) + (spin[Z] * spin[Z] / body.inverseMoments[Z]));
			}
		}

		return energy;
	}
}

TEST(MathJoints, softnessIsThatOfADampedSpring)
{
	/* Two poles worked by hand: w = 2 Pi f, a1 = 2 z + h w, a2 = h w a1, a3 = 1 / (1 + a2). */
	const auto softness = Joints::softnessOf(Joints::Spring< double >{.frequency = 60.0, .damping = 2.0}, 1.0 / 240.0);
	const auto omega = 120.0 * std::numbers::pi;
	const auto a1 = 4.0 + (omega / 240.0);
	const auto a2 = omega / 240.0 * a1;

	EXPECT_NEAR(softness.biasRate, omega / a1, 1e-9);
	EXPECT_NEAR(softness.massScale, a2 / (1.0 + a2), 1e-12);
	EXPECT_NEAR(softness.impulseScale, 1.0 / (1.0 + a2), 1e-12);

	/* No spring: nothing answers, whatever its damping. */
	const auto none = Joints::softnessOf(Joints::Spring< float >{.frequency = 0.0F, .damping = 0.0F}, 0.01F);

	EXPECT_EQ(none.biasRate, 0.0F);
	EXPECT_EQ(none.massScale, 0.0F);
}

TEST(MathJoints, pendulumKeepsItsPeriod)
{
	/* A ball of 5 cm at the end of 1 m: T = 2 Pi sqrt(I / (m g L)) for small swings, times (1 + a^2 / 16) for an amplitude a. */
	constexpr float Length{1.0F};
	constexpr float Amplitude{0.2F};
	BallRig rig;
	const auto moment = RigidBody::solidSphereInertia(2.0F, 0.05F).value_or(Matrix< 3, float >{})(0, 0);

	auto & ball = rig.bodies.emplace_back();
	ball.position = {Length * sine(Amplitude), -Length * cosine(Amplitude), 0.0F};
	ball.inverseMoments = {1.0F / moment, 1.0F / moment, 1.0F / moment};
	ball.inverseMass = 0.5F;
	rig.join({0, 1}, {}, {}, {});

	const auto period = 2.0F * std::numbers::pi_v< float > * std::sqrt(((2.0F * Length * Length) + moment) / (2.0F * Gravity * Length)) * (1.0F + (Amplitude * Amplitude / 16.0F));

	/* It crosses the vertical twice per period. */
	int crossings = 0;
	int firstCrossing = 0;
	int lastCrossing = 0;
	auto before = rig.bodies[1].position[X];

	for ( int step = 1; step <= 60 * 60; ++step )
	{
		rig.step();

		if ( const auto now = rig.bodies[1].position[X]; now * before < 0.0F )
		{
			firstCrossing = crossings == 0 ? step : firstCrossing;
			lastCrossing = step;
			++crossings;
			before = now;
		}
	}

	ASSERT_GT(crossings, 10);

	const auto measured = 2.0F * static_cast< float >(lastCrossing - firstCrossing) * StepSeconds / static_cast< float >(crossings - 1);

	EXPECT_NEAR(measured, period, 0.01F * period);
	EXPECT_LT(widestGap(rig), 1e-3F);
}

TEST(MathJoints, pendulumNeverGainsEnergy)
{
	auto rig = chain(3);

	/* Let go from the horizontal: a triple pendulum, as chaotic as it gets. */
	for ( auto & body : rig.bodies )
	{
		body.position = {-body.position[Y], 0.0F, 0.0F};
	}

	for ( size_t index = 1; index < rig.bodies.size(); ++index )
	{
		rig.bodies[index].orientation = turnAbout({0.0F, 0.0F, 1.0F}, 0.5F * std::numbers::pi_v< float >);
	}

	const auto start = energyOf(rig);
	auto highest = start;

	ASSERT_LT(widestGap(rig), 1e-4F);

	for ( int second = 0; second < 30; ++second )
	{
		rig.run(1.0F);
		highest = std::max(highest, energyOf(rig));
	}

	/* 3 kg falling by 0.3 m on average: 8.8 J at stake. */
	EXPECT_LT(highest, start + 0.2F);
	EXPECT_LT(widestGap(rig), 5e-3F);
}

TEST(MathJoints, hingeTurnsAboutItsAxisAlone)
{
	auto rig = door({});

	rig.bodies[1].angularVelocity = {0.0F, 1.0F, 0.0F};
	rig.bodies[1].linearVelocity = Vec3::crossProduct(rig.bodies[1].angularVelocity, rig.bodies[1].position - Vec3{0.0F, 1.0F, 0.0F});
	rig.run(10.0F);

	/* Nothing slows it, and its whole turns are counted: more than one here. */
	EXPECT_NEAR(rig.links[0].joint.value(), 10.0F, 0.1F);

	/* It carries its weight on one side and does not sag. */
	const auto upward = rig.bodies[1].orientation.rotatedVector(Vec3{0.0F, 1.0F, 0.0F});

	EXPECT_NEAR(upward[Y], 1.0F, 1e-5F);
	EXPECT_LT(widestGap(rig), 1e-3F);
}

TEST(MathJoints, hingeStopsAtItsLimits)
{
	auto rig = door({.limits = Joints::AxisLimits< float >{.least = -0.5F, .most = 1.5F}});

	rig.torque = {0.0F, 50.0F, 0.0F};

	auto highest = 0.0F;

	for ( int step = 0; step < 300; ++step )
	{
		rig.step();
		highest = std::max(highest, rig.links[0].joint.value());
	}

	/* It hits its stop, then leans on it. */
	EXPECT_LT(highest, 1.5F + 0.01F);
	EXPECT_NEAR(rig.links[0].joint.value(), 1.5F, 0.005F);

	/* The stop gives what the torque asks: 50 N.m. */
	const auto sideways = rig.links[0].joint.load().turn / SubSeconds;

	EXPECT_GT(sideways, 50.0F);

	rig.torque = {0.0F, -50.0F, 0.0F};
	rig.run(5.0F);

	EXPECT_NEAR(rig.links[0].joint.value(), -0.5F, 0.005F);
}

TEST(MathJoints, hingeMotorGoesToItsGoalAndHoldsIt)
{
	auto rig = door({.motor = {.speed = 1.0F, .force = 100.0F, .goal = 1.2F}});
	auto fastest = 0.0F;
	auto highest = 0.0F;

	for ( int step = 0; step < 240; ++step )
	{
		rig.step();
		fastest = std::max(fastest, rig.bodies[1].angularVelocity[Y]);
		highest = std::max(highest, rig.links[0].joint.value());
	}

	EXPECT_NEAR(rig.links[0].joint.value(), 1.2F, 1e-3F);
	/* NOTE: One step goes 1 % past it, when the motor stops giving all it has. */
	EXPECT_NEAR(fastest, 1.0F, 0.02F);
	EXPECT_LT(highest, 1.2F + 1e-3F);

	/* Pushed with less than it has, it does not move; with more, it gives way. */
	rig.torque = {0.0F, -80.0F, 0.0F};
	rig.run(2.0F);
	EXPECT_NEAR(rig.links[0].joint.value(), 1.2F, 5e-3F);

	rig.torque = {0.0F, -150.0F, 0.0F};
	rig.run(1.0F);
	EXPECT_LT(rig.links[0].joint.value(), 0.5F);
}

TEST(MathJoints, frictionHoldsUnderItsTorqueAndGivesAbove)
{
	auto rig = door({.friction = 10.0F});

	rig.torque = {0.0F, 8.0F, 0.0F};
	rig.run(5.0F);
	EXPECT_NEAR(rig.links[0].joint.value(), 0.0F, 1e-3F);

	/* 4 N.m are left of 14: a door of 20 kg and 1 m has 6.67 kg.m2 about its hinges. */
	rig.torque = {0.0F, 14.0F, 0.0F};
	rig.run(1.0F);
	EXPECT_NEAR(rig.bodies[1].angularVelocity[Y], 4.0F / 6.67F, 0.02F);
}

TEST(MathJoints, hingeSpringSwingsAtItsFrequency)
{
	auto rig = door({.spring = {.spring = {.frequency = 0.5F, .damping = 0.0F}, .rest = 0.3F}});
	auto highest = 0.0F;
	auto crossings = 0;
	auto before = -0.3F;

	for ( int step = 0; step < 600; ++step )
	{
		rig.step();

		const auto away = rig.links[0].joint.value() - 0.3F;

		highest = std::max(highest, away);

		if ( away * before < 0.0F )
		{
			++crossings;
			before = away;
		}
	}

	/* 10 s at 0.5 Hz: 5 swings, 10 crossings. */
	EXPECT_NEAR(crossings, 10, 1);
	EXPECT_NEAR(highest, 0.3F, 0.03F);

	/* Damped, it comes to its rest without passing it. */
	auto damped = door({.spring = {.spring = {.frequency = 1.0F, .damping = 1.0F}, .rest = 0.3F}});

	damped.run(3.0F);
	EXPECT_NEAR(damped.links[0].joint.value(), 0.3F, 1e-3F);
}

TEST(MathJoints, aSpringKeepsItsFrequencyBetweenTwoFreeBodies)
{
	/* Nothing holds them but their joint, away from both middles, and they are not alike: 1 Hz all the same. */
	const auto crossingsOf = [] (auto & rig) {
		auto crossings = 0;
		auto before = rig.links[0].settings.spring.rest;

		for ( int step = 0; step < 600; ++step )
		{
			rig.step();

			if ( const auto away = rig.links[0].settings.spring.rest - rig.links[0].joint.value(); away * before < 0.0F )
			{
				++crossings;
				before = away;
			}
		}

		return crossings;
	};

	HingeRig hinged;

	hinged.gravity = {};
	hinged.bodies.push_back(boxBody({-0.6F, 0.0F, 0.0F}, 2.0F, {1.0F, 0.2F, 0.3F}));
	hinged.bodies.push_back(boxBody({0.4F, 0.1F, 0.0F}, 7.0F, {0.6F, 0.4F, 0.2F}));
	hinged.join({1, 2}, {}, frameAlong({0.0F, 0.0F, 1.0F}), {.spring = {.spring = {.frequency = 1.0F, .damping = 0.0F}, .rest = 0.2F}});
	EXPECT_NEAR(crossingsOf(hinged), 20, 1);

	SliderRig sliding;

	sliding.gravity = {};
	sliding.bodies.push_back(boxBody({-0.6F, 0.0F, 0.0F}, 2.0F, {1.0F, 0.2F, 0.3F}));
	sliding.bodies.push_back(boxBody({0.4F, 0.5F, 0.0F}, 7.0F, {0.6F, 0.4F, 0.2F}));
	sliding.join({1, 2}, {}, frameAlong({1.0F, 0.0F, 0.0F}), {.spring = {.spring = {.frequency = 1.0F, .damping = 0.0F}, .rest = 0.1F}});
	EXPECT_NEAR(crossingsOf(sliding), 20, 1);
}

TEST(MathJoints, sliderCarriesALiftToItsFloor)
{
	/* The cabin weighs 981 N, 2 m away from the rail. */
	auto rig = lift({.limits = Joints::AxisLimits< float >{.least = 0.0F, .most = 6.0F}, .motor = {.speed = 1.5F, .force = 3000.0F, .goal = 4.0F}});

	rig.run(6.0F);

	EXPECT_NEAR(rig.links[0].joint.value(), 4.0F, 2e-3F);
	EXPECT_NEAR(rig.bodies[1].position[Y], 5.0F, 5e-3F);
	EXPECT_NEAR(rig.bodies[1].position[X], 2.0F, 5e-3F);

	/* It carries its weight, and stays level. */
	EXPECT_NEAR(rig.links[0].joint.driveImpulse() / SubSeconds, 981.0F, 10.0F);
	EXPECT_NEAR(rig.bodies[1].orientation.rotatedVector(Vec3{0.0F, 1.0F, 0.0F})[Y], 1.0F, 1e-4F);

	/* The torque that keeps it level: its weight at 2 m. */
	EXPECT_NEAR(rig.links[0].joint.load().turn / SubSeconds, 1962.0F, 40.0F);

	/* A motor too weak for it lets it down to its lower stop. */
	rig.links[0].settings.motor.force = 900.0F;
	rig.run(10.0F);
	EXPECT_NEAR(rig.links[0].joint.value(), 0.0F, 5e-3F);
}

TEST(MathJoints, ballStaysInItsCone)
{
	constexpr float Cone{0.6F};
	BallRig rig;

	/* A rod standing on its joint: without a limit it would fall over. */
	rig.bodies.push_back(boxBody({0.0F, 0.5F, 0.0F}, 3.0F, {0.1F, 1.0F, 0.1F}));
	rig.join({0, 1}, {}, frameAlong({0.0F, 1.0F, 0.0F}), {.cone = Cone});
	rig.bodies[1].angularVelocity = {0.2F, 0.0F, 0.1F};

	auto widest = 0.0F;

	for ( int step = 0; step < 600; ++step )
	{
		rig.step();
		widest = std::max(widest, rig.links[0].joint.swing());
	}

	EXPECT_LT(widest, Cone + 0.01F);
	EXPECT_NEAR(rig.links[0].joint.swing(), Cone, 0.01F);
}

TEST(MathJoints, ballStopsItsTwistHoweverItLeans)
{
	BallRig rig;

	rig.bodies.push_back(boxBody({0.0F, -0.5F, 0.0F}, 3.0F, {0.1F, 1.0F, 0.1F}));
	rig.join({0, 1}, {}, frameAlong({0.0F, -1.0F, 0.0F}), {.twist = Joints::AxisLimits< float >{.least = -0.4F, .most = 0.4F}});
	rig.bodies[1].angularVelocity = {1.5F, 4.0F, 0.0F};
	rig.bodies[1].linearVelocity = Vec3::crossProduct(rig.bodies[1].angularVelocity, rig.bodies[1].position);

	auto widest = 0.0F;

	for ( int step = 0; step < 600; ++step )
	{
		rig.step();
		widest = std::max(widest, std::abs(rig.links[0].joint.twist()));
	}

	EXPECT_GT(widest, 0.3F);
	EXPECT_LT(widest, 0.4F + 0.02F);
}

TEST(MathJoints, ballSpringBringsBackAnOrientation)
{
	BallRig rig;
	const auto rest = turnAbout(Vec3{1.0F, 2.0F, 3.0F}.normalized(), 0.8F);

	rig.gravity = {};
	rig.bodies.push_back(boxBody({0.0F, -0.5F, 0.0F}, 3.0F, {0.1F, 1.0F, 0.1F}));
	rig.join({0, 1}, {}, {}, {.spring = {.frequency = 2.0F, .damping = 1.0F}, .rest = rest});
	rig.run(4.0F);

	const auto away = rig.bodies[1].orientation * rest.conjugated();

	EXPECT_NEAR(std::abs(away.real()), 1.0F, 1e-5F);
}

TEST(MathJoints, ballFrictionStopsAPendulum)
{
	auto rig = chain(1);

	/* Its weight gives at most 0.98 N.m: as much friction holds it wherever it is. */
	rig.bodies[1].position = {0.1F, 0.0F, 0.0F};
	rig.bodies[1].orientation = turnAbout({0.0F, 0.0F, 1.0F}, 0.5F * std::numbers::pi_v< float >);
	rig.links[0].settings.friction = 1.1F;
	rig.run(5.0F);

	EXPECT_NEAR(rig.bodies[1].position[X], 0.1F, 1e-3F);
	EXPECT_NEAR(rig.bodies[1].position[Y], 0.0F, 1e-3F);
}

TEST(MathJoints, fixedHoldsWhatSticksOut)
{
	FixedRig rig;

	/* A sign of 10 kg, its middle 1 m away from the wall. */
	rig.bodies.push_back(boxBody({1.0F, 2.0F, 0.0F}, 10.0F, {2.0F, 0.5F, 0.05F}));
	rig.join({0, 1}, {0.0F, 2.0F, 0.0F}, {}, 0);
	rig.run(5.0F);

	EXPECT_NEAR(rig.bodies[1].position[Y], 2.0F, 2e-3F);

	const auto load = rig.links[0].joint.load();

	EXPECT_NEAR(load.impulse / SubSeconds, 98.1F, 1.0F);
	EXPECT_NEAR(load.turn / SubSeconds, 98.1F, 1.0F);
}

TEST(MathJoints, chainHoldsWhatHangsFromIt)
{
	/* Ten links of 1 kg, then a load. How far the joints open tells how much heavier than a link it may be. */
	const auto gapUnder = [] (float loadMass) {
		auto rig = chain(10);

		rig.bodies.push_back(boxBody({0.0F, -2.25F, 0.0F}, loadMass, {0.5F, 0.5F, 0.5F}));
		rig.join({10, 11}, {0.0F, -2.0F, 0.0F}, {}, {});
		rig.run(5.0F);

		return widestGap(rig);
	};

	const auto light = gapUnder(1.0F);
	const auto heavy = gapUnder(10.0F);
	const auto heaviest = gapUnder(100.0F);

	RecordProperty("gap_mm_load_1", std::to_string(light * 1000.0F));
	RecordProperty("gap_mm_load_10", std::to_string(heavy * 1000.0F));
	RecordProperty("gap_mm_load_100", std::to_string(heaviest * 1000.0F));

	/* NOTE: 1.4, 2.6 and 15.9 mm on 2026-12-30: a joint is held as by a spring, whose stiffness follows the mass of what it holds. */
	EXPECT_LT(light, 2e-3F);
	EXPECT_LT(heavy, 4e-3F);
	EXPECT_LT(heaviest, 2.5e-2F);
}

TEST(MathJoints, aMovingSupportCarriesWhatItHolds)
{
	/* A platform nothing slows down, a lamp of 1 kg under it. */
	auto rig = chain(1);

	rig.bodies[0].linearVelocity = {1.0F, 0.0F, 0.0F};
	rig.bodies[1].linearVelocity = {1.0F, 0.0F, 0.0F};
	rig.run(10.0F);

	EXPECT_NEAR(rig.bodies[1].position[X], rig.bodies[0].position[X], 1e-3F);
	EXPECT_LT(widestGap(rig), 1e-3F);
}

TEST(MathJoints, twoThingsNothingMovesAreLeftAlone)
{
	HingeRig rig;

	rig.bodies.emplace_back();
	rig.join({0, 1}, {}, {}, {.limits = Joints::AxisLimits< float >{.least = 1.0F, .most = 2.0F}, .friction = 1.0F, .motor = {.speed = 1.0F, .force = 1.0F}});
	rig.run(1.0F);

	EXPECT_EQ(rig.bodies[1].angularVelocity.lengthSquared(), 0.0F);
	EXPECT_EQ(rig.links[0].joint.load().impulse, 0.0F);
}

TEST(MathJoints, settingsThatMeanNothingAreNamed)
{
	constexpr auto NaN = std::numeric_limits< float >::quiet_NaN();
	using Axis = Joints::AxisSettings< float >;
	using Limits = Joints::AxisLimits< float >;
	using BallSettings = Joints::BallSettings< float >;

	EXPECT_TRUE(Joints::faultOf(Axis{}).empty());
	EXPECT_TRUE(Joints::faultOf(Axis{.limits = Limits{.least = 1.0F, .most = 1.0F}}).empty());
	EXPECT_FALSE(Joints::faultOf(Axis{.limits = Limits{.least = 1.0F, .most = 0.0F}}).empty());
	EXPECT_FALSE(Joints::faultOf(Axis{.limits = Limits{.least = NaN, .most = 0.0F}}).empty());
	EXPECT_FALSE(Joints::faultOf(Axis{.spring = {.spring = {.frequency = -1.0F}}}).empty());
	EXPECT_FALSE(Joints::faultOf(Axis{.spring = {.rest = NaN}}).empty());
	EXPECT_FALSE(Joints::faultOf(Axis{.friction = -1.0F}).empty());
	EXPECT_FALSE(Joints::faultOf(Axis{.motor = {.speed = NaN}}).empty());
	EXPECT_FALSE(Joints::faultOf(Axis{.motor = {.force = -1.0F}}).empty());
	EXPECT_FALSE(Joints::faultOf(Axis{.motor = {.goal = NaN}}).empty());

	EXPECT_TRUE(Joints::faultOf(BallSettings{}).empty());
	EXPECT_FALSE(Joints::faultOf(BallSettings{.cone = -0.1F}).empty());
	EXPECT_FALSE(Joints::faultOf(BallSettings{.cone = 4.0F}).empty());
	EXPECT_FALSE(Joints::faultOf(BallSettings{.cone = NaN}).empty());
	EXPECT_FALSE(Joints::faultOf(BallSettings{.twist = Limits{.least = 1.0F, .most = 0.0F}}).empty());
	EXPECT_FALSE(Joints::faultOf(BallSettings{.friction = NaN}).empty());
	EXPECT_FALSE(Joints::faultOf(BallSettings{.rest = Quat{0.0F, 0.0F, 0.0F, 0.0F}}).empty());
	EXPECT_FALSE(Joints::faultOf(BallSettings{.spring = {.damping = NaN}}).empty());
}

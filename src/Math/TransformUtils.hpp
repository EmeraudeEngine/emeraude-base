/*
 * src/Math/TransformUtils.hpp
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
#include <array>
#include <cstddef>
#include <limits>
#include <type_traits>

/* Local inclusions for usages. */
#include "Base.hpp"
#include "Matrix.hpp"
#include "Quaternion.hpp"
#include "Vector.hpp"

namespace EmEn::Base::Math
{
	/**
	 * @brief Holds the decomposed Translation, Rotation, Scale components of a transform.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct TRSDecomposition final
	{
		Vector< 3, precision_t > translation{};
		Quaternion< precision_t > rotation{};
		Vector< 3, precision_t > scale{1, 1, 1};
	};

	/**
	 * @brief Decomposes a 4x4 TRS matrix into its Translation, Rotation and Scale components.
	 * @note Assumes the matrix is a valid TRS composition (no shear, no projection).
	 * Scale is extracted from column magnitudes. Negative scale on an odd number of axes
	 * cannot be distinguished from a 180-degree rotation; this function always returns positive scale.
	 * @param matrix A reference to the matrix to decompose.
	 * @return TRSDecomposition< precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	TRSDecomposition< precision_t >
	decomposeTRS (const Matrix< 4, precision_t > & matrix) noexcept
	{
		constexpr auto Zero = static_cast< precision_t >(0);
		constexpr auto One = static_cast< precision_t >(1);

		TRSDecomposition< precision_t > result;

		/* Extract translation from column 3. */
		result.translation = {matrix[M4x4Col3Row0], matrix[M4x4Col3Row1], matrix[M4x4Col3Row2]};

		/* Extract column vectors (rotation * scale). */
		Vector< 3, precision_t > col0{matrix[M4x4Col0Row0], matrix[M4x4Col0Row1], matrix[M4x4Col0Row2]};
		Vector< 3, precision_t > col1{matrix[M4x4Col1Row0], matrix[M4x4Col1Row1], matrix[M4x4Col1Row2]};
		Vector< 3, precision_t > col2{matrix[M4x4Col2Row0], matrix[M4x4Col2Row1], matrix[M4x4Col2Row2]};

		/* Extract scale from column magnitudes. */
		result.scale = {col0.length(), col1.length(), col2.length()};

		/* Remove scale from columns to get pure rotation. */
		if ( result.scale[X] > std::numeric_limits< precision_t >::epsilon() )
		{
			col0 /= result.scale[X];
		}

		if ( result.scale[Y] > std::numeric_limits< precision_t >::epsilon() )
		{
			col1 /= result.scale[Y];
		}

		if ( result.scale[Z] > std::numeric_limits< precision_t >::epsilon() )
		{
			col2 /= result.scale[Z];
		}

		/* Build a pure rotation 4x4 matrix in column-major layout and extract quaternion. */
		const std::array< precision_t, 16 > rotData{
			col0[X], col0[Y], col0[Z], Zero,
			col1[X], col1[Y], col1[Z], Zero,
			col2[X], col2[Y], col2[Z], Zero,
			Zero, Zero, Zero, One
		};

		result.rotation = Quaternion< precision_t >{Matrix< 4, precision_t >{rotData}};

		return result;
	}

	/**
	 * @brief Composes a 4x4 TRS matrix from Translation, Rotation (quaternion) and Scale components.
	 * @note The result is equivalent to T * R * S in matrix multiplication order.
	 * This matches the convention used by CartesianFrame::getModelMatrix().
	 * @param translation A reference to the translation vector.
	 * @param rotation A reference to the rotation quaternion.
	 * @param scale A reference to the scale vector.
	 * @return Matrix< 4, precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	Matrix< 4, precision_t >
	composeTRS (const Vector< 3, precision_t > & translation, const Quaternion< precision_t > & rotation, const Vector< 3, precision_t > & scale) noexcept
	{
		/* Start with a pure rotation matrix. */
		auto matrix = rotation.toRotationMatrix4();

		/* Apply scale to the rotation columns (right-multiplication by scale matrix). */
		if ( !scale.isAllComponentOne() )
		{
			matrix *= Matrix< 4, precision_t >::scaling(scale);
		}

		/* Set translation in column 3. */
		matrix[M4x4Col3Row0] = translation[X];
		matrix[M4x4Col3Row1] = translation[Y];
		matrix[M4x4Col3Row2] = translation[Z];

		return matrix;
	}

	/**
	 * @brief Returns an orientation turned about one of its own axes until it makes a given angle: the angle is SET, not added.
	 *
	 * The axis keeps its direction: the sails of a windmill go on facing the wind, whatever their angle, and any number of turns
	 * can be asked. Nothing is remembered from a call to the next: the same axis and the same angle give the same orientation.
	 *
	 * @warning Never feed it with its own result cycle after cycle: the axis is read on the orientation, and the rounding of every step adds up
	 * (1.6 degrees in an hour at 60 cycles per second). HeldAxis keeps the first orientation, for that.
	 * @note The angle 0 is the orientation nearest to upright: +Y goes as near +Y as the axis allows (+Z near +Z when the axis is
	 * Y). As with Euler angles, an axis that points along that direction has no upright: +/-Z (+/-X, +/-Y) stands for it then.
	 * @param orientation The orientation, unit length.
	 * @param axis The own axis it turns about: X, Y or Z. Any other value reads as Z.
	 * @param radians The angle, by the right-hand rule about that axis.
	 * @return Quaternion< precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	Quaternion< precision_t >
	withAngleAbout (const Quaternion< precision_t > & orientation, size_t axis, precision_t radians) noexcept
	{
		constexpr auto Zero = static_cast< precision_t >(0);
		constexpr auto One = static_cast< precision_t >(1);
		constexpr auto Upright = static_cast< precision_t >(1e-6);

		const Vector< 3, precision_t > unitY{Zero, One, Zero};
		const Vector< 3, precision_t > unitZ{Zero, Zero, One};
		auto own = unitZ;

		if ( axis == X )
		{
			own = Vector< 3, precision_t >{One, Zero, Zero};
		}
		else if ( axis == Y )
		{
			own = unitY;
		}

		const auto direction = orientation.rotatedVector(own).normalized();

		/* The own axis that is kept near its place in the space: Y, or Z when it turns about Y. */
		auto upright = axis == Y ? unitZ : unitY;
		upright -= direction * Vector< 3, precision_t >::dotProduct(direction, upright);

		if ( upright.lengthSquared() < Upright )
		{
			upright = own;
			upright -= direction * Vector< 3, precision_t >::dotProduct(direction, upright);
		}

		upright.normalize();

		const auto side = Vector< 3, precision_t >::crossProduct(direction, upright);
		const auto turned = (upright * cosine(radians)) + (side * sine(radians));

		/* X, Y, Z are right-handed: the third axis is the cross product of the two others, in that order. */
		Matrix< 4, precision_t > axes{Vector< 3, precision_t >::crossProduct(turned, direction), turned, direction};

		if ( axis == X )
		{
			axes = Matrix< 4, precision_t >{direction, turned, Vector< 3, precision_t >::crossProduct(direction, turned)};
		}
		else if ( axis == Y )
		{
			axes = Matrix< 4, precision_t >{Vector< 3, precision_t >::crossProduct(direction, turned), direction, turned};
		}

		auto result = Quaternion< precision_t >{axes};
		result.normalize();

		return result;
	}

	using TRSDecompositionF = TRSDecomposition< float >;
	using TRSDecompositionD = TRSDecomposition< double >;
}

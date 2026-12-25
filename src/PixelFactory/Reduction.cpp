/*
 * src/PixelFactory/Reduction.cpp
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

#include "Reduction.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <optional>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Math/Base.hpp"
#include "PixelFactory/Types.hpp"

namespace EmEn::Base::PixelFactory
{
	namespace
	{
		/**
		 * @brief The modified Bessel function of the first kind, order zero: its power series, summed until a term falls
		 * below 1e-6 of the sum (NVTT's bessel0()). Bounded: the terms (x/2)^2k / (k!)^2 shrink super-exponentially.
		 * @param x The argument, in [0, KaiserAlpha].
		 * @return double
		 */
		[[nodiscard]]
		double
		bessel0 (double x) noexcept
		{
			constexpr double EpsilonRatio{1.0e-6};
			/* The term count for x ≤ 4 is below 15: the cap is a bound, never reached. */
			constexpr int MaxTerms{64};

			const auto halfX = 0.5 * x;
			auto sum = 1.0;
			auto power = 1.0;

			for ( int term = 1; term <= MaxTerms; ++term )
			{
				power *= halfX / static_cast< double >(term);

				const auto squared = power * power;

				sum += squared;

				if ( squared <= sum * EpsilonRatio )
				{
					break;
				}
			}

			return sum;
		}

		/**
		 * @brief Returns the weight of one Kaiser tap: the filter averaged over the source pixel [offset, offset + 1) from the
		 * centre (NVTT's Filter::sampleBox()), in destination units.
		 * @param offset The source pixel's left edge, relative to the centre, in source pixels.
		 * @param scale The destination size over the source size.
		 * @return double
		 */
		[[nodiscard]]
		double
		kaiserTapWeight (double offset, double scale) noexcept
		{
			auto weight = 0.0;

			for ( int sample = 0; sample < ReductionKernel::KaiserBoxSamples; ++sample )
			{
				weight += ReductionKernel::kaiser((offset + ((static_cast< double >(sample) + 0.5) / static_cast< double >(ReductionKernel::KaiserBoxSamples))) * scale);
			}

			return weight / static_cast< double >(ReductionKernel::KaiserBoxSamples);
		}

		/** @brief The lowest exponent of a bucket: below 2^-13 (1.2e-4), every value encodes to 0 (the first threshold is 1.5e-4). */
		constexpr int LowestBucketExponent{-13};
		/** @brief 2^LowestBucketExponent. */
		constexpr float LowestBucketValue{1.0F / 8192.0F};
		/** @brief The mantissa bits indexing a bucket inside its exponent: 32 buckets per octave, at most 3 thresholds each. */
		constexpr uint32_t BucketMantissaBits{5};
		constexpr size_t BucketCount{static_cast< size_t >(-LowestBucketExponent) << BucketMantissaBits};

		/**
		 * @brief Returns the bucket of a linear value, from its float bits: (exponent, top mantissa bits).
		 * @pre linear in [2^LowestBucketExponent, 1).
		 * @param linear The value.
		 * @return size_t
		 */
		[[nodiscard]]
		size_t
		bucketOf (float linear) noexcept
		{
			const auto bits = std::bit_cast< uint32_t >(linear);
			const auto exponent = static_cast< int >(bits >> 23U) - 127;

			return (static_cast< size_t >(exponent - LowestBucketExponent) << BucketMantissaBits) | ((bits >> (23U - BucketMantissaBits)) & ((1U << BucketMantissaBits) - 1U));
		}

		/* NOTE: The two sRGB byte tables are LITERALS (owner decision 2026-12-20, set aside: building them once at the first
		 * call through Math::power(), portable only with EMERAUDE_PORTABLE_FLOATING_POINT). They were generated once by the
		 * ORIGINAL CORE-MATH powf (commit bc3d0280, GCC 14, -ffp-contract=off, Linux arm64), with sRGBToLinear()'s float
		 * arithmetic: the correctly rounded values, the same on every OS whatever the option and the C library (MSVC's UCRT
		 * misses 0.38 % of the decodes, emeraude-base run 2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow). The unit test
		 * PixelFactoryProcessor.sRGBByteTablesAreCorrectlyRounded recomputes every entry through CorrectlyRounded::pow(). */

		/** @brief The 256 sRGB bytes decoded to linear light: sRGBToLinear(byte / 255), correctly rounded. */
		constexpr std::array< float, 256 > SRGBByteDecode{
			0.0F, 0x1.3e4568p-12F, 0x1.3e4568p-11F, 0x1.dd681cp-11F, 0x1.3e4568p-10F, 0x1.8dd6c2p-10F,
			0x1.dd681cp-10F, 0x1.167cbap-9F, 0x1.3e4568p-9F, 0x1.660e16p-9F, 0x1.8dd6c2p-9F, 0x1.b6a31ap-9F,
			0x1.e1e31ap-9F, 0x1.07c38cp-8F, 0x1.1fcc2cp-8F, 0x1.390ffap-8F, 0x1.53936ep-8F, 0x1.6f5adep-8F,
			0x1.8c6a92p-8F, 0x1.aac6c2p-8F, 0x1.ca7382p-8F, 0x1.eb74ep-8F, 0x1.06e76ap-7F, 0x1.18c2a4p-7F,
			0x1.2b4e06p-7F, 0x1.3e8b7cp-7F, 0x1.527cd6p-7F, 0x1.6723eep-7F, 0x1.7c8292p-7F, 0x1.929a86p-7F,
			0x1.a96d8ep-7F, 0x1.c0fd62p-7F, 0x1.d94bbep-7F, 0x1.f25a44p-7F, 0x1.06155p-6F, 0x1.135f3ep-6F,
			0x1.210bb6p-6F, 0x1.2f1b8ap-6F, 0x1.3d8f84p-6F, 0x1.4c6866p-6F, 0x1.5ba6fap-6F, 0x1.6b4c02p-6F,
			0x1.7b584p-6F, 0x1.8bcc72p-6F, 0x1.9ca956p-6F, 0x1.adefaap-6F, 0x1.bfa02p-6F, 0x1.d1bb72p-6F,
			0x1.e44258p-6F, 0x1.f73582p-6F, 0x1.054ad2p-5F, 0x1.0f31b8p-5F, 0x1.194fccp-5F, 0x1.23a55ep-5F,
			0x1.2e32c6p-5F, 0x1.38f85cp-5F, 0x1.43f678p-5F, 0x1.4f2d64p-5F, 0x1.5a9d76p-5F, 0x1.6647p-5F,
			0x1.722a56p-5F, 0x1.7e47c6p-5F, 0x1.8a9fa2p-5F, 0x1.973238p-5F, 0x1.a3ffdep-5F, 0x1.b108d4p-5F,
			0x1.be4d6ep-5F, 0x1.cbcdfcp-5F, 0x1.d98ac8p-5F, 0x1.e7841ep-5F, 0x1.f5ba52p-5F, 0x1.0216cep-4F,
			0x1.096f2ap-4F, 0x1.10e66p-4F, 0x1.187c94p-4F, 0x1.2031ecp-4F, 0x1.28068ap-4F, 0x1.2ffa94p-4F,
			0x1.380e2cp-4F, 0x1.404176p-4F, 0x1.489496p-4F, 0x1.5107aep-4F, 0x1.599aep-4F, 0x1.624e5p-4F,
			0x1.6b2224p-4F, 0x1.741676p-4F, 0x1.7d2b6ap-4F, 0x1.866124p-4F, 0x1.8fb7c4p-4F, 0x1.992f6cp-4F,
			0x1.a2c83ep-4F, 0x1.ac8258p-4F, 0x1.b65ddep-4F, 0x1.c05aeep-4F, 0x1.ca79aap-4F, 0x1.d4ba32p-4F,
			0x1.df1ca4p-4F, 0x1.e9a122p-4F, 0x1.f447dp-4F, 0x1.ff10c2p-4F, 0x1.04fe0ep-3F, 0x1.0a85p-3F,
			0x1.101d46p-3F, 0x1.15c6fp-3F, 0x1.1b820ap-3F, 0x1.214ea8p-3F, 0x1.272cd6p-3F, 0x1.2d1ca4p-3F,
			0x1.331e2p-3F, 0x1.39315ap-3F, 0x1.3f566p-3F, 0x1.458d46p-3F, 0x1.4bd612p-3F, 0x1.5230d8p-3F,
			0x1.589dap-3F, 0x1.5f1c82p-3F, 0x1.65ad88p-3F, 0x1.6c50c2p-3F, 0x1.73063cp-3F, 0x1.79ce06p-3F,
			0x1.80a82cp-3F, 0x1.8794bep-3F, 0x1.8e93c8p-3F, 0x1.95a55cp-3F, 0x1.9cc984p-3F, 0x1.a4004ep-3F,
			0x1.ab49ccp-3F, 0x1.b2a606p-3F, 0x1.ba1516p-3F, 0x1.c196f8p-3F, 0x1.c92bcp-3F, 0x1.d0d37ep-3F,
			0x1.d88e4p-3F, 0x1.e05c18p-3F, 0x1.e83d08p-3F, 0x1.f0312p-3F, 0x1.f8387p-3F, 0x1.002984p-2F,
			0x1.044078p-2F, 0x1.08611ap-2F, 0x1.0c8b74p-2F, 0x1.10bf8ap-2F, 0x1.14fd64p-2F, 0x1.194506p-2F,
			0x1.1d967ap-2F, 0x1.21f1c2p-2F, 0x1.2656e8p-2F, 0x1.2ac5fp-2F, 0x1.2f3ee2p-2F, 0x1.33c1c4p-2F,
			0x1.384e9cp-2F, 0x1.3ce56ep-2F, 0x1.418644p-2F, 0x1.463124p-2F, 0x1.4ae61p-2F, 0x1.4fa512p-2F,
			0x1.546e3p-2F, 0x1.59416ep-2F, 0x1.5e1ed2p-2F, 0x1.630666p-2F, 0x1.67f83p-2F, 0x1.6cf43p-2F,
			0x1.71fa6ep-2F, 0x1.770af2p-2F, 0x1.7c25c2p-2F, 0x1.814ae2p-2F, 0x1.867a5ap-2F, 0x1.8bb42ep-2F,
			0x1.90f866p-2F, 0x1.964706p-2F, 0x1.9ba016p-2F, 0x1.a1039ap-2F, 0x1.a67198p-2F, 0x1.abea16p-2F,
			0x1.b16d1ap-2F, 0x1.b6faa8p-2F, 0x1.bc92cap-2F, 0x1.c23582p-2F, 0x1.c7e2d6p-2F, 0x1.cd9acep-2F,
			0x1.d35d6cp-2F, 0x1.d92abap-2F, 0x1.df02bap-2F, 0x1.e4e574p-2F, 0x1.ead2ecp-2F, 0x1.f0cb28p-2F,
			0x1.f6ce2ep-2F, 0x1.fcdc04p-2F, 0x1.017a5ap-1F, 0x1.048c1cp-1F, 0x1.07a34ep-1F, 0x1.0abff2p-1F,
			0x1.0de20cp-1F, 0x1.11099ep-1F, 0x1.1436acp-1F, 0x1.176936p-1F, 0x1.1aa14p-1F, 0x1.1ddecep-1F,
			0x1.2121e2p-1F, 0x1.246a7cp-1F, 0x1.27b8a2p-1F, 0x1.2b0c56p-1F, 0x1.2e659ap-1F, 0x1.31c472p-1F,
			0x1.3528dep-1F, 0x1.3892e2p-1F, 0x1.3c0282p-1F, 0x1.3f77bep-1F, 0x1.42f29cp-1F, 0x1.46731cp-1F,
			0x1.49f94p-1F, 0x1.4d850cp-1F, 0x1.511682p-1F, 0x1.54ada6p-1F, 0x1.584a7ap-1F, 0x1.5bedp-1F,
			0x1.5f953cp-1F, 0x1.63432ep-1F, 0x1.66f6d8p-1F, 0x1.6ab04p-1F, 0x1.6e6f66p-1F, 0x1.72344cp-1F,
			0x1.75fef8p-1F, 0x1.79cf6ap-1F, 0x1.7da5a4p-1F, 0x1.8181a8p-1F, 0x1.85637cp-1F, 0x1.894b2p-1F,
			0x1.8d3896p-1F, 0x1.912be2p-1F, 0x1.952504p-1F, 0x1.992402p-1F, 0x1.9d28dcp-1F, 0x1.a13396p-1F,
			0x1.a5443p-1F, 0x1.a95aaep-1F, 0x1.ad7714p-1F, 0x1.b1996p-1F, 0x1.b5c19ap-1F, 0x1.b9efcp-1F,
			0x1.be23d8p-1F, 0x1.c25ddcp-1F, 0x1.c69ddep-1F, 0x1.cae3d2p-1F, 0x1.cf2fc6p-1F, 0x1.d381acp-1F,
			0x1.d7d99ap-1F, 0x1.dc377ep-1F, 0x1.e09b7p-1F, 0x1.e5055ep-1F, 0x1.e9755cp-1F, 0x1.edeb5cp-1F,
			0x1.f26772p-1F, 0x1.f6e98cp-1F, 0x1.fb71cp-1F, 0x1p+0F
		};

		/** @brief The 255 linear thresholds halfway between consecutive bytes (in the encoded space):
		 * sRGBToLinear((byte + 0.5) / 255), correctly rounded, strictly increasing. */
		constexpr std::array< float, 255 > SRGBByteThresholds{
			0x1.3e4568p-13F, 0x1.dd681cp-12F, 0x1.8dd6c2p-11F, 0x1.167cbap-10F, 0x1.660e16p-10F, 0x1.b59f6ep-10F,
			0x1.029864p-9F, 0x1.2a611p-9F, 0x1.5229bep-9F, 0x1.79f26cp-9F, 0x1.a1e5ap-9F, 0x1.cbf732p-9F,
			0x1.f86808p-9F, 0x1.13a0bep-8F, 0x1.2c4664p-8F, 0x1.462978p-8F, 0x1.614e6p-8F, 0x1.7db96cp-8F,
			0x1.9b6ed8p-8F, 0x1.ba72cep-8F, 0x1.dac95ep-8F, 0x1.fc7688p-8F, 0x1.0fbf2p-7F, 0x1.21f232p-7F,
			0x1.34d664p-7F, 0x1.486d8ep-7F, 0x1.5cb98ep-7F, 0x1.71bc32p-7F, 0x1.877746p-7F, 0x1.9dec8cp-7F,
			0x1.b51dc4p-7F, 0x1.cd0ca8p-7F, 0x1.e5baep-7F, 0x1.ff2a1cp-7F, 0x1.0cae02p-6F, 0x1.1a291cp-6F,
			0x1.280728p-6F, 0x1.3648f4p-6F, 0x1.44ef4cp-6F, 0x1.53faeep-6F, 0x1.636ca4p-6F, 0x1.73452ep-6F,
			0x1.83854ep-6F, 0x1.942dc2p-6F, 0x1.a53f44p-6F, 0x1.b6ba94p-6F, 0x1.c8a062p-6F, 0x1.daf168p-6F,
			0x1.edae5ap-6F, 0x1.006bf4p-5F, 0x1.0a3766p-5F, 0x1.1439d6p-5F, 0x1.1e73ap-5F, 0x1.28e51p-5F,
			0x1.338e86p-5F, 0x1.3e7058p-5F, 0x1.498acep-5F, 0x1.54de42p-5F, 0x1.606b08p-5F, 0x1.6c316ep-5F,
			0x1.7831c6p-5F, 0x1.846c62p-5F, 0x1.90e19p-5F, 0x1.9d91ap-5F, 0x1.aa7ce8p-5F, 0x1.b7a3a8p-5F,
			0x1.c50632p-5F, 0x1.d2a4d6p-5F, 0x1.e07fdep-5F, 0x1.ee9794p-5F, 0x1.fcec5p-5F, 0x1.05bf24p-4F,
			0x1.0d26e8p-4F, 0x1.14ad98p-4F, 0x1.1c535ap-4F, 0x1.24185p-4F, 0x1.2bfcap-4F, 0x1.34006cp-4F,
			0x1.3c23d8p-4F, 0x1.44670ap-4F, 0x1.4cca2p-4F, 0x1.554d42p-4F, 0x1.5df08ep-4F, 0x1.66b42ep-4F,
			0x1.6f983ap-4F, 0x1.789cd8p-4F, 0x1.81c22cp-4F, 0x1.8b0854p-4F, 0x1.946f76p-4F, 0x1.9df7aep-4F,
			0x1.a7a12p-4F, 0x1.b16becp-4F, 0x1.bb5834p-4F, 0x1.c56616p-4F, 0x1.cf95b2p-4F, 0x1.d9e72cp-4F,
			0x1.e45aap-4F, 0x1.eef034p-4F, 0x1.f9a7fep-4F, 0x1.02411p-3F, 0x1.07bf5ep-3F, 0x1.0d4ef8p-3F,
			0x1.12efeep-3F, 0x1.18a24ep-3F, 0x1.1e6628p-3F, 0x1.243b8cp-3F, 0x1.2a2288p-3F, 0x1.301b2ap-3F,
			0x1.362584p-3F, 0x1.3c41a2p-3F, 0x1.426f96p-3F, 0x1.48af6ep-3F, 0x1.4f0134p-3F, 0x1.5564fcp-3F,
			0x1.5bdad2p-3F, 0x1.6262c4p-3F, 0x1.68fce2p-3F, 0x1.6fa93ap-3F, 0x1.7667dap-3F, 0x1.7d38dp-3F,
			0x1.841c2ap-3F, 0x1.8b11f6p-3F, 0x1.921a44p-3F, 0x1.99352p-3F, 0x1.a06298p-3F, 0x1.a7a2bap-3F,
			0x1.aef594p-3F, 0x1.b65b34p-3F, 0x1.bdd3a6p-3F, 0x1.c55efap-3F, 0x1.ccfd3cp-3F, 0x1.d4ae7ap-3F,
			0x1.dc72cap-3F, 0x1.e44a28p-3F, 0x1.ec34aap-3F, 0x1.f4325cp-3F, 0x1.fc434ep-3F, 0x1.0233c6p-2F,
			0x1.064f9p-2F, 0x1.0a750ep-2F, 0x1.0ea446p-2F, 0x1.12dd3cp-2F, 0x1.171ffap-2F, 0x1.1b6c84p-2F,
			0x1.1fc2ep-2F, 0x1.242316p-2F, 0x1.288d2ep-2F, 0x1.2d012ap-2F, 0x1.317f12p-2F, 0x1.3606eep-2F,
			0x1.3a98c2p-2F, 0x1.3f3496p-2F, 0x1.43da7p-2F, 0x1.488a56p-2F, 0x1.4d444cp-2F, 0x1.52085ap-2F,
			0x1.56d688p-2F, 0x1.5baed8p-2F, 0x1.609154p-2F, 0x1.657e04p-2F, 0x1.6a74e6p-2F, 0x1.6f7604p-2F,
			0x1.748164p-2F, 0x1.79970ep-2F, 0x1.7eb704p-2F, 0x1.83e15p-2F, 0x1.8915f6p-2F, 0x1.8e54fap-2F,
			0x1.939e66p-2F, 0x1.98f23cp-2F, 0x1.9e5086p-2F, 0x1.a3b946p-2F, 0x1.a92c84p-2F, 0x1.aeaa44p-2F,
			0x1.b4328cp-2F, 0x1.b9c564p-2F, 0x1.bf62dp-2F, 0x1.c50ad6p-2F, 0x1.cabd7ap-2F, 0x1.d07ac4p-2F,
			0x1.d642bap-2F, 0x1.dc156p-2F, 0x1.e1f2bcp-2F, 0x1.e7dad4p-2F, 0x1.edcdaep-2F, 0x1.f3cb4ep-2F,
			0x1.f9d3bcp-2F, 0x1.ffe7p-2F, 0x1.03028cp-1F, 0x1.061706p-1F, 0x1.0930fp-1F, 0x1.0c505p-1F,
			0x1.0f7524p-1F, 0x1.129f74p-1F, 0x1.15cf4p-1F, 0x1.19048ap-1F, 0x1.1c3f56p-1F, 0x1.1f7fa6p-1F,
			0x1.22c57cp-1F, 0x1.2610dcp-1F, 0x1.2961cap-1F, 0x1.2cb844p-1F, 0x1.301452p-1F, 0x1.3375f4p-1F,
			0x1.36dd2cp-1F, 0x1.3a49fep-1F, 0x1.3dbc6ap-1F, 0x1.413478p-1F, 0x1.44b226p-1F, 0x1.483576p-1F,
			0x1.4bbe6ep-1F, 0x1.4f4d1p-1F, 0x1.52e15ep-1F, 0x1.567b58p-1F, 0x1.5a1b08p-1F, 0x1.5dc068p-1F,
			0x1.616b7cp-1F, 0x1.651c4ap-1F, 0x1.68d2d2p-1F, 0x1.6c8f18p-1F, 0x1.70511ep-1F, 0x1.7418e8p-1F,
			0x1.77e676p-1F, 0x1.7bb9cap-1F, 0x1.7f92eap-1F, 0x1.8371d6p-1F, 0x1.875692p-1F, 0x1.8b411ep-1F,
			0x1.8f317ep-1F, 0x1.9327b6p-1F, 0x1.9723c6p-1F, 0x1.9b25b2p-1F, 0x1.9f2d7ap-1F, 0x1.a33b24p-1F,
			0x1.a74ebp-1F, 0x1.ab6822p-1F, 0x1.af877ap-1F, 0x1.b3acbep-1F, 0x1.b7d7eep-1F, 0x1.bc090cp-1F,
			0x1.c0401ap-1F, 0x1.c47d1ep-1F, 0x1.c8c01cp-1F, 0x1.cd0908p-1F, 0x1.d157fap-1F, 0x1.d5acdep-1F,
			0x1.da07ccp-1F, 0x1.de68b2p-1F, 0x1.e2cfa6p-1F, 0x1.e73c98p-1F, 0x1.ebaf9ap-1F, 0x1.f028ap-1F,
			0x1.f4a7bcp-1F, 0x1.f92cep-1F, 0x1.fdb81ep-1F
		};

		/** @brief For each bucket, the byte of its lowest value: the count of thresholds at or below it. */
		constexpr std::array< uint8_t, BucketCount > SRGBBucketStart = [] {
			std::array< uint8_t, BucketCount > result{};
			size_t bucket = 0;

			for ( auto & start : result )
			{
				const auto exponent = static_cast< uint32_t >(static_cast< int >(bucket >> BucketMantissaBits) + LowestBucketExponent + 127);
				const auto lowest = std::bit_cast< float >((exponent << 23U) | (static_cast< uint32_t >(bucket & ((1U << BucketMantissaBits) - 1U)) << (23U - BucketMantissaBits)));

				start = static_cast< uint8_t >(std::ranges::upper_bound(SRGBByteThresholds, lowest) - SRGBByteThresholds.begin());
				++bucket;
			}

			return result;
		}();

		/** @brief The most channels a voxel holds. */
		constexpr size_t MaxVolumeChannels{4};

		/** @brief The three one-axis kernels of a volume's reduction. */
		struct VolumeKernels final
		{
			ReductionKernel columns;
			ReductionKernel rows;
			ReductionKernel slices;
		};

		/**
		 * @brief Returns the byte count of a volume.
		 * @param size The size of the volume.
		 * @param channels The channels of a voxel.
		 * @return std::optional< size_t > Nothing when the count does not fit in a size_t.
		 */
		[[nodiscard]]
		std::optional< size_t >
		volumeBytes (const VolumeSize & size, size_t channels) noexcept
		{
			auto bytes = channels;

			for ( const auto axis : {size.width, size.height, size.depth} )
			{
				if ( axis != 0 && bytes > std::numeric_limits< size_t >::max() / axis )
				{
					return std::nullopt;
				}

				bytes *= axis;
			}

			return bytes;
		}

		/**
		 * @brief Reduces one source slice along X and Y.
		 * @param source The source volume.
		 * @param slice The source slice.
		 * @param kernels The kernels of the reduction.
		 * @param filtered Receives the slice: an sRGB-encoded channel in linear light, in [0, 1]; a plain one in [0, 255].
		 */
		void
		reduceSlice (const VolumeView & source, size_t slice, const VolumeKernels & kernels, std::span< float > filtered) noexcept
		{
			const std::span< const float > decodeTable{SRGBByteDecode};
			const auto channels = source.channels;
			const auto sourceRowStride = source.size.width * channels;
			const auto voxels = source.voxels.subspan(slice * source.size.height * sourceRowStride, source.size.height * sourceRowStride);
			const auto rowStride = kernels.columns.destinationSize() * channels;

			std::ranges::fill(filtered, 0.0F);

			for ( size_t targetRow = 0; targetRow < kernels.rows.destinationSize(); ++targetRow )
			{
				const auto targetVoxels = filtered.subspan(targetRow * rowStride, rowStride);

				for ( const auto & rowTap : kernels.rows.taps(targetRow) )
				{
					const auto sourceRow = voxels.subspan(rowTap.index * sourceRowStride, sourceRowStride);

					for ( size_t targetColumn = 0; targetColumn < kernels.columns.destinationSize(); ++targetColumn )
					{
						for ( const auto & columnTap : kernels.columns.taps(targetColumn) )
						{
							const auto weight = columnTap.weight * rowTap.weight;

							for ( size_t channel = 0; channel < channels; ++channel )
							{
								const auto byte = sourceRow[(columnTap.index * channels) + channel];

								targetVoxels[(targetColumn * channels) + channel] += weight * (channel < source.encodedChannels ? decodeTable[byte] : static_cast< float >(byte));
							}
						}
					}
				}
			}
		}
	}

	bool
	reduceVolume (const VolumeView & source, const VolumeSize & destinationSize, std::vector< uint8_t > & destination) noexcept
	{
		const auto channels = source.channels;

		if ( channels == 0 || channels > MaxVolumeChannels || source.encodedChannels > channels )
		{
			return false;
		}

		if ( const auto bytes = volumeBytes(source.size, channels); !bytes.has_value() || *bytes == 0 || source.voxels.size() != *bytes )
		{
			return false;
		}

		const VolumeKernels kernels{
			.columns = ReductionKernel{source.size.width, destinationSize.width, ReductionFilter::Box},
			.rows = ReductionKernel{source.size.height, destinationSize.height, ReductionFilter::Box},
			.slices = ReductionKernel{source.size.depth, destinationSize.depth, ReductionFilter::Box}
		};

		if ( !kernels.columns.isValid() || !kernels.rows.isValid() || !kernels.slices.isValid() )
		{
			return false;
		}

		const auto sliceStride = destinationSize.width * destinationSize.height * channels;
		const auto ringSize = kernels.slices.maximumSpan();

		std::vector< float > ring(ringSize * sliceStride, 0.0F);
		std::vector< size_t > ringSlices(ringSize, std::numeric_limits< size_t >::max());
		std::vector< float > accumulated(sliceStride, 0.0F);
		std::vector< uint8_t > reduced(destinationSize.depth * sliceStride, 0);

		for ( size_t targetSlice = 0; targetSlice < destinationSize.depth; ++targetSlice )
		{
			std::ranges::fill(accumulated, 0.0F);

			for ( const auto & tap : kernels.slices.taps(targetSlice) )
			{
				/* The slices of one destination slice lie within maximumSpan(): their slots are distinct. */
				const auto slot = tap.index % ringSize;
				const auto filtered = std::span{ring}.subspan(slot * sliceStride, sliceStride);

				if ( ringSlices[slot] != tap.index )
				{
					reduceSlice(source, tap.index, kernels, filtered);

					ringSlices[slot] = tap.index;
				}

				for ( size_t index = 0; index < sliceStride; ++index )
				{
					accumulated[index] += filtered[index] * tap.weight;
				}
			}

			const auto target = std::span{reduced}.subspan(targetSlice * sliceStride, sliceStride);

			for ( size_t index = 0; index < sliceStride; ++index )
			{
				target[index] = index % channels < source.encodedChannels ?
					linearToSRGBByte(accumulated[index]) :
					static_cast< uint8_t >(std::lround(std::clamp(accumulated[index], 0.0F, 255.0F)));
			}
		}

		destination = std::move(reduced);

		return true;
	}

	ReductionKernel::ReductionKernel (size_t sourceSize, size_t destinationSize, ReductionFilter filter) noexcept
	{
		if ( sourceSize == 0 || destinationSize == 0 || destinationSize > sourceSize )
		{
			return;
		}

		m_offsets.reserve(destinationSize + 1);
		m_offsets.push_back(0);

		if ( destinationSize == sourceSize )
		{
			this->buildIdentity(destinationSize);
		}
		else if ( filter == ReductionFilter::Box )
		{
			this->buildBox(sourceSize, destinationSize);
		}
		else
		{
			this->buildKaiser(sourceSize, destinationSize);
		}
	}

	void
	ReductionKernel::closeTarget () noexcept
	{
		const auto first = m_taps.begin() + static_cast< std::ptrdiff_t >(m_offsets.back());
		const auto [lowest, highest] = std::ranges::minmax_element(first, m_taps.end(), {}, &ReductionTap::index);

		m_maximumSpan = std::max(m_maximumSpan, highest->index - lowest->index + 1);
		m_offsets.push_back(m_taps.size());
	}

	void
	ReductionKernel::buildIdentity (size_t size) noexcept
	{
		m_taps.reserve(size);

		for ( size_t target = 0; target < size; ++target )
		{
			m_taps.push_back({target, 1.0F});
			this->closeTarget();
		}
	}

	void
	ReductionKernel::buildBox (size_t sourceSize, size_t destinationSize) noexcept
	{
		const auto scale = static_cast< double >(destinationSize) / static_cast< double >(sourceSize);
		const auto inverseScale = static_cast< double >(sourceSize) / static_cast< double >(destinationSize);

		m_taps.reserve(destinationSize * (static_cast< size_t >(std::ceil(inverseScale)) + 1));

		/* Every source pixel the footprint [target, target + 1) × inverseScale overlaps, weighted by the overlap. */
		for ( size_t target = 0; target < destinationSize; ++target )
		{
			const auto start = static_cast< double >(target) * inverseScale;
			const auto end = static_cast< double >(target + 1) * inverseScale;
			const auto last = std::min(static_cast< size_t >(std::ceil(end)), sourceSize);

			for ( auto index = static_cast< size_t >(std::floor(start)); index < last; ++index )
			{
				const auto overlap = std::min(end, static_cast< double >(index + 1)) - std::max(start, static_cast< double >(index));

				if ( overlap > 0.0 )
				{
					m_taps.push_back({index, static_cast< float >(overlap * scale)});
				}
			}

			this->closeTarget();
		}
	}

	void
	ReductionKernel::buildKaiser (size_t sourceSize, size_t destinationSize) noexcept
	{
		const auto scale = static_cast< double >(destinationSize) / static_cast< double >(sourceSize);
		const auto inverseScale = static_cast< double >(sourceSize) / static_cast< double >(destinationSize);

		/* NVTT's PolyphaseKernel: the filter spans ±KaiserWidth destination pixels, i.e. ±KaiserWidth × inverseScale source
		 * pixels; each tap is the filter averaged over its source pixel [k, k + 1). */
		const auto halfWidth = static_cast< double >(KaiserWidth) * inverseScale;
		const auto windowSize = static_cast< size_t >(std::ceil(halfWidth * 2.0)) + 1;
		const auto size = static_cast< int64_t >(sourceSize);

		/* The image repeats as mirrored copies, the edge pixel repeated (index −1 reads 0). */
		const auto mirror = [size] (int64_t index) noexcept {
			const auto period = 2 * size;
			const auto folded = ((index % period) + period) % period;

			return static_cast< size_t >(folded < size ? folded : period - 1 - folded);
		};

		m_taps.reserve(destinationSize * windowSize);

		for ( size_t target = 0; target < destinationSize; ++target )
		{
			const auto first = m_taps.size();
			const auto center = (static_cast< double >(target) + 0.5) * inverseScale;
			const auto left = static_cast< int64_t >(std::floor(center - halfWidth));
			auto total = 0.0;

			for ( size_t step = 0; step < windowSize; ++step )
			{
				const auto pixel = left + static_cast< int64_t >(step);
				const auto weight = kaiserTapWeight(static_cast< double >(pixel) - center, scale);

				total += weight;

				this->addTap(first, mirror(pixel), weight);
			}

			/* The window always holds the centre's pixel, whose weight is positive: the total is never zero. */
			const auto normalization = static_cast< float >(1.0 / total);

			for ( auto & tap : std::span{m_taps}.subspan(first) )
			{
				tap.weight *= normalization;
			}

			this->closeTarget();
		}
	}

	void
	ReductionKernel::addTap (size_t first, size_t index, double weight) noexcept
	{
		/* NOTE: The filter is exactly 0 past its window: such a tap reads nothing. */
		if ( !(std::abs(weight) > 0.0) )
		{
			return;
		}

		/* A mirrored tap may land on a pixel already read: merge it. */
		const auto taps = std::span{m_taps}.subspan(first);

		if ( const auto existing = std::ranges::find(taps, index, &ReductionTap::index); existing != taps.end() )
		{
			existing->weight += static_cast< float >(weight);

			return;
		}

		m_taps.push_back({index, static_cast< float >(weight)});
	}

	double
	ReductionKernel::kaiser (double x) noexcept
	{
		const auto t = x / static_cast< double >(KaiserWidth);
		const auto inside = 1.0 - (t * t);

		if ( inside < 0.0 )
		{
			return 0.0;
		}

		const auto argument = std::numbers::pi * x * static_cast< double >(KaiserStretch);
		const auto sinc = std::abs(argument) < 1.0e-9 ? 1.0 : Math::sine(argument) / argument;

		static const auto normalization = bessel0(static_cast< double >(KaiserAlpha));

		return sinc * bessel0(static_cast< double >(KaiserAlpha) * std::sqrt(inside)) / normalization;
	}

	float
	sRGBToLinear (float encoded) noexcept
	{
		if ( encoded <= 0.04045F )
		{
			return encoded / 12.92F;
		}

		return Math::power((encoded + 0.055F) / 1.055F, 2.4F);
	}

	float
	linearToSRGB (float linear) noexcept
	{
		/* NOTE: The negated comparison sends NaN to 0. */
		if ( !(linear > 0.0F) )
		{
			return 0.0F;
		}

		if ( linear >= 1.0F )
		{
			return 1.0F;
		}

		if ( linear <= 0.0031308F )
		{
			return linear * 12.92F;
		}

		return (1.055F * Math::power(linear, 1.0F / 2.4F)) - 0.055F;
	}

	const std::array< float, 256 > &
	sRGBByteDecodeTable () noexcept
	{
		return SRGBByteDecode;
	}

	float
	sRGBByteToLinear (uint8_t encoded) noexcept
	{
		return std::span< const float, 256 >{SRGBByteDecode}[encoded];
	}

	uint8_t
	linearToSRGBByte (float linear) noexcept
	{
		/* NOTE: The negated comparison sends NaN to 0. */
		if ( !(linear > 0.0F) )
		{
			return 0;
		}

		if ( linear >= 1.0F )
		{
			return 255;
		}

		const std::span< const float > thresholds{SRGBByteThresholds};

		/* The byte is the count of thresholds at or below the value: from the byte of the value's bucket, at most three
		 * thresholds further (32 buckets per octave), never past 255. */
		size_t byte = linear < LowestBucketValue ? 0 : std::span< const uint8_t >{SRGBBucketStart}[bucketOf(linear)];

		while ( byte < thresholds.size() && thresholds[byte] <= linear )
		{
			++byte;
		}

		return static_cast< uint8_t >(byte);
	}
}

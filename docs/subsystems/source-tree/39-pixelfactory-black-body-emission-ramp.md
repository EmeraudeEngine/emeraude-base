## PixelFactory: the light of a hot body, and the ramp a shader reads (2026-12-25)

`src/PixelFactory/BlackBody.{hpp,cpp}` and `src/PixelFactory/EmissionRamp.{hpp,cpp}`. Written for the engine's fire and
explosions: a medium holds a temperature, the ramp says what light it gives.

### `blackBodyLight(kelvin)`
- Planck's law summed over the CIE 1931 2° colour matching functions (380 to 780 nm, every 10 nm), times 683.002 lm/W:
  a colour in linear sRGB of luminance 1 (the convention of `Color::unitLuminanceChromaticity()`) and a luminance in cd/m².
- From 500 K to 40 000 K; outside, or for a value that is not finite: nothing. The usual fits of the Planckian locus
  (Kang 2002, the engine's `linearColorFromTemperature()`) stop at 1667 K and give no luminance.
- Checked against references it was not built from: the CIE illuminant A (2856 K: x = 0.4476, y = 0.4074, within 0.0005)
  and the former definition of the candela (freezing platinum, 2041.4 K: 600 000 cd/m²; 596 000 here, 0.6 % below).
- Orders of magnitude: 0.008 cd/m² at 800 K, 2.7 at 1000 K, 7 700 at 1500 K, 460 000 at 2000 K, 3.1e9 at 6500 K.
- Below ~2000 K the colour is redder than the sRGB red: the negative components are cut and the colour is scaled back to a
  luminance of 1. The luminance is not affected.

### `EmissionRamp`
- 256 texels over a heat in [0, 1], each one four floats: the colour (luminance 1) and the base-2 LOGARITHM of the luminance.
  ⚠️ Never the light itself: it runs over twelve decades, a 16-bit float holds nine and a linear filter between two texels of it
  is wrong. The logarithm is almost straight between two texels, and a contrast is one multiplication:
  `colour * exp2(contrast * logLuminance)`.
- By default the black body, evenly from 800 K to 6500 K (22 K per texel): read between two texels it stays within 1 % of
  `blackBodyLight()`. `heatFromTemperature()` gives the heat of a temperature.
- `fromStops()`: an artist's ramp, 2 to 64 stops (heat, hue, cd/m²). Between two stops the hue is mixed as light and the
  luminance follows its logarithm (100 halfway between 1 and 10 000); beside a black stop, a straight line in cd/m². It
  refuses what is no ramp: the conditions are on its declaration.
- ⚠️ **A black texel** is a colour of zero, and its logarithm is the dimmest LIT neighbour's. A logarithm of "almost
  nothing" would come back with a low contrast (2^-20 at a contrast of 0.25 is 3 %), and the logarithm of the neighbour on the
  other side would give a bright line at the edge. Tests: `PixelFactoryEmissionRamp.fadesToBlack`,
  `hasNoLineAtTheEdgeOfTheBlack`, `keepsTheTwoSidesOfABlackStopApart`.
- `at(heat)` then `radiance(contrast)` do on the CPU what a shader does, a fetch with a linear filter then the contrast: it is
  what integrates a volume to give it its lumens.

⚠️ `Math::exponential()` sends a double to the standard library (doc 32): the last bit of a result may differ between two
systems. This is light, never simulation.

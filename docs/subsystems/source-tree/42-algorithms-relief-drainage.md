## Algorithms: where the water of a relief goes — `ReliefView`, `DepressionFill`, `FlowAccumulation`, `StreamCourses` (2026-12-29)

Four headers of `src/Algorithms/` (header-only, `EmEn::Base::Algorithms`), owner decisions of 2026-12-29 ("Deux classes : DepressionFill +
FlowAccumulation", "Flux multiple, exposant réglable", then "Troisième classe dans emeraude-base" for the courses). They answer two questions
about a grid of heights: how much ground drains through each cell, and along which lines. First user: an application's terrain, which paints dry stream beds where much water passes (engine graphics doc
`64-heightfield-masks.md` § Who writes them).

| Header | What it is |
|---|---|
| `ReliefView.hpp` | `ReliefView`: what the two algorithms read. Two spans it does not own (`heights`, row by row; `sinks`, empty or one value per cell, not 0 where the water leaves the relief: a sea, a lake), `columns`, `rows`. `isValid()`, `isFinite()`, `isSink()`, `isOnBorder()`, `forEachNeighbour(cell, function)` (the 4 straight then the 4 diagonal cells which exist) |
| `DepressionFill.hpp` | `DepressionFill::fill(relief)`: the surface on which the water of every cell reaches an outlet by going down. `surface()`, `filledRelief(sinks)` (the view to hand to the flow), `raisedCount()` |
| `FlowAccumulation.hpp` | `FlowAccumulation::accumulate(relief, exponent)`: one unit of water on every cell, followed down. `drained()`: per cell, the number of cells whose water passes through it, itself included (a `double`) |

| `StreamCourses.hpp` | `StreamCourses::trace(relief, drained, threshold)`: from every cell which drains the threshold at least, the course down to an outlet along the steepest slope, one stretch per cell. `reaches()`: `Reach{from, to, carried}`, by increasing `from`, one per cell at most |

### The contracts

- **A cell is its index** (`row × columns + column`), 32 bits: at most `ReliefView::MaxCellCount` cells. The unit of the heights and the distance
  between two cells are the caller's; a diagonal step is √2 times a straight one. The drained AREA is `drained()` times the area of a cell.
- **Refusals** (`false`, an empty result, one `Logging::error` under the class's `ClassId`): a view which is not valid (sizes which do not match,
  0 column or row, too many cells), a height which is not a finite number, and for the flow an exponent below 0 or which is not a number. What
  was computed before is forgotten either way.
- **The fill** is the "priority-flood + epsilon" of R. Barnes, C. Lehman and D. Mulla, "Priority-flood: An optimal depression-filling and
  watershed-labeling algorithm for digital elevation models", *Computers & Geosciences* 62, 2014. The outlets are the cells of the border and
  the cells beside a sink which is LOWER than they are. The relief is flooded from them, the lowest cell of the shore first. A cell reached
  from a higher one keeps its height; otherwise it is raised to the next float above the cell it was reached from (`std::nextafter`). A sink
  and a cell of the border are never raised. The flood does not cross the sinks: a cell enclosed by sinks which are all as high as it or higher
  is not reached and keeps its height. The largest float has no float above it: a relief at that height is left as it is.
- **The flow** shares the water of a cell between the lower cells around it, in proportion to the slope towards each one raised to the
  exponent (P. Holmgren, *Hydrological Processes* 8(4), 1994). `FlowAccumulation::FreemanExponent` (1.1; T. G. Freeman, *Computers &
  Geosciences* 17(3), 1991) spreads the water widely; the larger, the narrower; infinity gives everything to the steepest neighbour (the "D8"
  of J. F. O'Callaghan and D. M. Mark, 1984); 0 gives equal shares. The water stops where no cell around is lower. A sink takes what reaches it
  and gives nothing. Nothing is created nor lost: the water of the cells which give nothing adds up to the number of cells.
- **The same relief gives the same result** on every run, compiler and OS: two cells of the shore at one height are taken in the order they
  joined it; the cells are emptied from the highest to the lowest through keys which are all different (`KeyOrder::keyOf(height)`, then the
  index); the power is `Math::power` on floats (the correctly rounded one with `EMERAUDE_PORTABLE_FLOATING_POINT`, doc 32). Each slope is
  divided by the steepest one before the power, so the steepest weighs exactly 1 and the total is never 0, whatever the exponent: a step of one
  float beside a drop of 1e30 shares without dividing by zero (tested).
- One thread at a time per object. Memory, for N cells: the fill keeps N floats (the surface) and, during the call, N bytes and a shore of 12
  bytes per cell waiting on it; the flow keeps N doubles (the result) and, during the call, N keys of 8 bytes.

### The courses of the streams: a line is traced, never read off the drained area

`FlowAccumulation::drained()` is a field: a value per cell. A stream is a LINE, and a consumer which needs one (a bed painted on a ground, a
river, a path of erosion) must not threshold the field cell by cell: a course one cell wide which runs diagonally is a chain of cells touching
by their corners, and anything which reads between the cells (a texture filter, a blend) finds a gap at every step. `StreamCourses` gives the
stretches to draw, each with what its course carries there, so that the consumer draws segments of the width it wants.

- The cell a stretch ends at is the lower cell around with the steepest slope (the drop over the length of the step: the single direction
  "D8", J. F. O'Callaghan and D. M. Mark, *Computer Vision, Graphics, and Image Processing* 28(3), 1984). Of two equal slopes the first in the
  order of `ReliefView::forEachNeighbour()` is kept: the same courses on every compiler and OS.
- A sink starts no stretch and may end one; a cell without a lower cell around starts none. A drained value which is not a number is below
  every threshold. Refused, with a message and an empty result: a view which is not valid, a height which is not finite, a number of drained
  values which is not the number of cells, a threshold below 0 or which is not a number.
- ⚠️ **A course begun goes down to the end** (owner decision, 2026-12-29: "Un lit commencé descend jusqu'au bout"). A cell which drains the
  threshold BEGINS a course; every cell below it along the steepest slope is on the course, whatever it drains itself, down to a sink or to a
  cell without a lower cell around. `Reach::carried` is the most drained by a cell which begins a course among the cell of the stretch and
  those above it on the course: never below the threshold, never less than a stretch which ends where this one starts, so a width drawn from
  it does not narrow on the way down. The network of a terrain tool: all that lies below a source is a stream.
  - Why: the first version (pushed at `64df62f`) gave a stretch to the cells which drain the threshold and to them alone. With the water
    shared between several cells, the steepest neighbour may drain less than the threshold where the water spreads (the foot of a valley
    opening on a rounded slope): the course stopped there and began again lower, where the water gathered. Seen on the first user's
    pictures as a bed ending in the grass, found by the macOS peer. Only an accumulation towards the steepest neighbour alone was continuous
    by itself, and that header said so without closing the other case.
  - Several neighbouring cells above the threshold still give parallel courses: drawn wide enough they merge into one bed, or braid.
  - Cost: one byte per cell during the call and a sort of the stretches by height (the first user's relief, 4.2 million cells, 220 735
    stretches: the whole drainage went from about 830 to about 870 ms at load, log values, not a measurement).
- The first user's pictures (an application's terrain, 8 m cells, beds from 1 hectare): an exponent of 4 gives bands 20 to 30 m wide, the
  steepest neighbour alone gives thin courses in straight parallel segments along the eight directions of the grid, 10 was kept by the owner
  (winding beds between the two). 220 735 stretches, 1 972 km (202 822 and 1 809 km before the courses went down to the end).
- Tests: `src/Testing/test_AlgorithmsStreamCourses.cpp`, 10 tests (the refusals, a slope, a diagonal slope, the tie, a valley with the
  thresholds, a sink, a value which is not a number, a filled rough relief, a course across cells which drain nothing with what each stretch
  carries, a valley opening on a rounded ridge where a shared water spreads). The last two failed on the first version (3 stretches for 6;
  11 for more than 14 and one course cut short). No random relief: whole numbers only.

### Known gaps

- ⚠️ **Across a filled depression or a level stretch the flow draws straight lines.** The surface climbs there by one step of a float per cell
  from the outlet: it tells A way out, not the way the water takes across a flat. Closed by a second pass which shapes the flats away from the
  higher ground and towards the lower (J. Garbrecht and L. W. Martz, *Journal of Hydrology* 193, 1997; R. Barnes, C. Lehman and D. Mulla, "An
  efficient assignment of drainage direction over flat surfaces", *Computers & Geosciences* 62, 2014). Not written: on the
  first user's relief 7 % of the cells are raised by the fill, and its picture shows a few straight beds.
- No erosion, no time, no rain map: every cell receives the same unit.

### Measured

A relief of 2049 × 2049 cells (4.2 million, 24 % of them sinks), i9-14900K, GCC 14, Release, one thread: the fill and the flow at exponent 4,
the sampling of the relief and the writing of the result included, 859 to 908 ms over four runs (an application's log; 308 774 cells raised,
7.35 %). Without any sink (the same relief, no sea): 767 029 cells raised (18.3 %), 987 ms, one run. The machine was not checked at rest (another
program used the GPU and two cores during the last run): an order of magnitude, not a reference.

Tests: `src/Testing/test_AlgorithmsDepressionFill.cpp` (2 `AlgorithmsReliefView`, 9 `AlgorithmsDepressionFill`) and
`test_AlgorithmsFlowAccumulation.cpp` (9): the refusals and their messages; a slope left as it is; a bowl raised just above its rim; a basin
filled up to its lowest pass and no higher; a lower sink as an outlet, a higher one which is none; a level stretch; the largest float; on a
random relief of 96 × 64, with and without a lake, no cell lowered, no outlet moved, every other cell with a lower cell around, twice the same
surface; for the flow, nothing moves on a level relief, straight lines down a slope at infinity, every column of a slope holds the water of the
columns above it whatever the exponent, the shares at exponent 1 against their closed form, everything at the bottom of a funnel, a sink, the
very small slope beside a cliff, and on the filled random relief all the water at the border or in the lake with no cell inside keeping any.
The bodies hold assertions only (the ledger's § How clang-tidy counts a GoogleTest assertion).

Verified: Linux x86-64 (GCC and clang, Release and ASan / UBSan), macOS arm64 (AppleClang, Release and ASan / UBSan) and Windows x86-64
(MSVC, Release and ASan), 2026-12-29. On the first user's relief of 4.2 million cells the three give the same counts to the unit (cells raised,
cells above an area), with and without sinks.

## Important Files

### Animation (skeletal data types)
- `Animation/Joint.hpp` - Joint struct (name, parentIndex, T/R/S, inverseBindMatrix)
- `Animation/Skeleton.hpp` - Ordered joint collection, name lookup, hierarchy validation
- `Animation/AnimationChannel.hpp` - Keyframes for one `targetIndex` (joint OR node), 3 interpolation modes, ChannelTarget enum, `sampleVector()`/`sampleQuaternion()`
- `Animation/AnimationClip.hpp` - Named channel collection, auto-computed duration
- `Animation/Skin.hpp` - Mesh-to-skeleton binding, joint remapping, inverse bind matrices, and the root transform above the root joints (`setRootTransform()`, the glTF mesh-node correction, 2026-10-01)
- `Animation/ClipCrossFader.hpp`, `Animation/JointPose.hpp`, `Animation/PlaybackWrap.hpp` - The clips being mixed, a pose and the mix of two, the time of a clip ([`43-animation-cross-fade.md`](43-animation-cross-fade.md))
- `Animation/LayeredClipPlayer.hpp`, `Animation/JointMask.hpp`, `Animation/PoseDifference.hpp` - The clips over a part of the body, the joints they drive, what a clip adds ([`44-animation-overlays.md`](44-animation-overlays.md))
- `Animation/GaitBlend.hpp`, `Animation/GaitAnalysis.hpp` - The gaits of a character mixed by its velocity, the landings of its feet read from a clip ([`45-animation-gait-blend.md`](45-animation-gait-blend.md))
- `Animation/LimbReach.hpp` - A leg or an arm folded to reach a place ([`46-animation-limb-reach.md`](46-animation-limb-reach.md))
- `Animation/SkeletonRig.hpp`, `Animation/FootPlacer.hpp`, `Animation/GroundPoint.hpp` - What the joints are, the feet on the real ground ([`48-animation-feet-on-the-ground.md`](48-animation-feet-on-the-ground.md))
- `Animation/GazeTurner.hpp`, `Animation/Follower.hpp` - A character looks at something, the values that follow another one ([`49-animation-gaze.md`](49-animation-gaze.md))
- `Animation/LoopClosing.hpp` - A clip made to end where it starts ([`50-animation-loop-closing.md`](50-animation-loop-closing.md))
- `Animation/HandPlacer.hpp` - The hands of a character on what they hold ([`51-animation-hands.md`](51-animation-hands.md))
- `Animation/AimTurner.hpp`, `Animation/PlaceFollower.hpp`, `Animation/AngleCopier.hpp`, `Animation/RangedAngle.hpp`, `Animation/LevelHeading.hpp` - A turret that aims, a camera that follows, a gear that copies ([`52-animation-aim-follow-copy.md`](52-animation-aim-follow-copy.md))
- `Animation/RagdollRig.hpp` - The bodies of a character that is left to fall ([`54-animation-ragdoll-rig.md`](54-animation-ragdoll-rig.md))

### Math (critical)
- `Vector.hpp` - 2D/3D/4D vectors
- `Matrix.hpp` - Transformation matrices
- `Quaternion.hpp` - 3D rotations (`toRotationMatrix4()` for standard column-major 4x4)
- `CartesianFrame.hpp` - Coordinate system with orthonormal basis (`fromQuaternion()`, `toQuaternion()`)
- `TransformUtils.hpp` - TRS decomposition/composition (`decomposeTRS()`, `composeTRS()`), an angle set about an axis (`withAngleAbout()`, [`47-math-rigid-motion.md`](47-math-rigid-motion.md))
- `HeldAxis.hpp` - An angle set again at every cycle, the axis it began with kept ([`47-math-rigid-motion.md`](47-math-rigid-motion.md))
- `RigidMotion.hpp` - The velocities between two places of a rigid thing (`motionBetween()`, `afterMotion()`, [`47-math-rigid-motion.md`](47-math-rigid-motion.md))
- `TwistAngle.hpp` - The angle an orientation makes about an axis (`twistAbout()`)
- `Joints/Hinge.hpp`, `Joints/Ball.hpp`, `Joints/Slider.hpp`, `Joints/Fixed.hpp` - What holds two rigid bodies together ([`53-math-joints.md`](53-math-joints.md))
- `Bezier.hpp` - Bezier curves

### Math/Space3D Primitives
- `Point.hpp` - 3D point
- `Line.hpp` - Infinite line (origin + direction)
- `Segment.hpp` - Finite line segment (start + end)
- `Sphere.hpp` - Sphere (center + radius)
- `Capsule.hpp` - Capsule/Stadium solid (axis segment + radius)
- `Triangle.hpp` - Triangle (3 vertices)
- `AACuboid.hpp` - Axis-aligned bounding box. `isValid()` wants a VOLUME: the box of a flat mesh is refused, and `merge()` skips it. `isBounded()` (2026-12-27) accepts it, and
  `withLeastThickness()` returns the box with a least thickness per axis, an axis already as thick kept to the bit. Tests `MathSpace3D.AACuboidIsBounded`, `AACuboidWithLeastThickness`

### Math/Space3D Collisions
- `Collisions/SamePrimitive.hpp` - Same-type collisions (Sphere-Sphere, Capsule-Capsule, etc.)
- `Collisions/CapsulePoint.hpp` - Capsule vs Point
- `Collisions/CapsuleSphere.hpp` - Capsule vs Sphere
- `Collisions/CapsuleCuboid.hpp` - Capsule vs AABB
- `Collisions/CapsuleTriangle.hpp` - Capsule vs Triangle (terrain mesh)

### Math/Space3D Intersections
- `Intersections/LineCapsule.hpp` - Line-Capsule raycasting
- `Intersections/SegmentCapsule.hpp` - Segment-Capsule intersection

### Math/Space2D Primitives
- `Point.hpp` - 2D point (alias of `Vector< 2, precision_t >`)
- `Line.hpp` / `Segment.hpp` / `Circle.hpp` / `Triangle.hpp` - 2D primitives
- `AARectangle.hpp` - Axis-aligned 2D bounding box. **Stored as min/max points** and behaves like
  `Space3D/AACuboid`: the default ctor and `reset()` both yield the **empty/inverted state**
  (`isValid()` false), so point-cloud accumulation is `reset()` (or default) then `merge(Point)` /
  `mergeX` / `mergeY`. Static constexpr factories: `AARectangle::Unit()` (0,0,1,1 unit box) and
  `AARectangle::Zero()` (concrete 0,0,0,0 origin seed for the position+size setters, since they
  can't build on the empty default).
  Parity helpers: `centroid()`, `farthestPoint()`, `highestLength()`, `size()`, `contains(Point)`,
  corner-pair `set()`, non-mutating `merged()` / `intersection()`. `farthestPoint()` is float-only
  (`requires` clause). `centroid()` is `requires`-split per precision: floating returns the exact
  `(min+max)*0.5`, **integer returns the truncated integer midpoint `(min+max)/2`** (never the silent
  `(0,0)` collapse a float `*0.5` cast back to `int` would produce). `isValid()` rejects non-finite
  dimensions for floating types.
  **One intentional deviation from AACuboid**: `width()`/`height()` clamp to 0 when `max ≤ min`
  (AACuboid returns raw `max-min`) — because `AARectangle` is also instantiated for integers, where
  the inverted-sentinel `max-min` would be UB (signed) / wrong (unsigned). Invisible for valid rects.

### General Concepts
- `Observer.hpp` / `Observable.hpp` - Event pattern
- `ThreadPool.hpp` - High-performance thread pool
- `JSON.hpp` - JSON manipulation
- `FlagTrait.hpp` - Flag management
- `NamableTrait.hpp` - Naming trait
- `TokenFormatter.hpp` - Case detection/conversion (zero-allocation design)
- `INIParser.hpp` - INI-style parser (INIVariable, INISection, INIParser)
- `SourceCodeParser.hpp` - Source code parser with annotations
- `SourceIncludeResolver.hpp` - Assembles a source file with its includes (doc 38)
- `SourceMacroMeter.hpp` - Counts the words the macros of a source make, before a compiler expands them (doc 38)
- `SourceText.hpp` - The words of a source text, as a preprocessor cuts them

### I/O Foundation
- `IO/ByteStream.hpp` - Abstract polymorphic stream interface (read/write/seek/tell)
- `IO/FileStream.hpp` - File-backed ByteStream (ifstream/ofstream)
- `IO/MemoryStream.hpp` - Memory-backed ByteStream (random-access)
- `IO/IO.hpp` - File utility functions (exists, extension, etc.)

### Factories (all use unified ByteStream I/O)
- `PixelFactory/` - Image manipulation (`FileIO.hpp`, `StreamIO.hpp`)
- `VertexFactory/` - Geometry generation/manipulation (`FileIO.hpp`, `StreamIO.hpp`)
- `WaveFactory/` - Audio manipulation (`FileIO.hpp`, `StreamIO.hpp`)

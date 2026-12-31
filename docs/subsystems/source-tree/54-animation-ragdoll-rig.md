## Animation: the bodies the physics moves a character with (2026-12-31)

`Animation/RagdollRig.hpp` finds, in a skeleton and on its meshes, the bodies of a character that is left to fall: which ones, how large, how far each one turns. Header-only, portable
trigonometry; it allocates when it is built, never after. It knows neither a solver nor a scene: the engine makes the bodies and the joints out of it. Tests:
`src/Testing/test_AnimationRagdoll.cpp`.

| Piece | What it is |
|---|---|
| `SkeletonDescription::parts` (`BodyPartDescription`) | what the file of the skeleton says: a joint, a weight, how far it leans (`swing`) and turns (`twist`), a correction of its measured size |
| `appendBoundVertices()` | the vertices of a skinned mesh, each one given to the joint it follows the most. Called once per mesh of the character |
| `RagdollRig::build()` | the parts found and measured, or what is wrong, told for a person to read |
| `RagdollRig::placeOf()` | from a pose to the place of a body |
| `RagdollRig::pose()` | from the places of the bodies to a pose |
| `RagdollRig::touching()` | the pairs that touch as the character stands, two thighs, a hand and a hip: left through each other, or the physics would push them apart for ever |
| `RagdollRig::gyration()` | how far the character has its weight from its centre: tells a man from a fox where the physics needs a length |

Immutable, one per character MESH and not per skeleton: two characters of one skeleton have not the same belly.

### What is measured, what is told

- **Told by the file**: the joints that carry a body (fifteen or so for a human, no finger, 24 at most), their weights, their angles. Owner, 2026-12-30: "Noms et limites, tailles calculées".
- **Measured on the meshes**: the length goes to the part that goes on with it (the back before a leg or an arm), else to the middle of its vertices. A foot lies flat. The sizes are those
  that hold most of the vertices, one of 25 left out on each side: a buckle or a lock of hair makes no part larger.
- **Capsule or box**: a capsule, unless the part is flat (its thinnest side under 0.4 of the next one: a shield, an open hand). What is round slides on what it falls on; the contact of two
  boxes jumps from one face to the next, and a foot caught in a heap was struck every few steps.
- **A part whose skin follows its neighbours** (a thigh, the root of a tail) goes from its joint to the next part, as thick as that one.
- **A knee and an elbow** say nothing in `parts`: they fold as their limb does (`LegDescription`, `ArmDescription`), counted from the straight limb.
- **`middle`**: where the limb points in the middle of its cone. An arm in its bind pose is out to the side, the middle of a shoulder is lower and ahead.
- **`isHeld`**: a sword, a shield. A part only when a mesh follows its joint: the same file serves the character who holds nothing.

### The way back to the skeleton

The pelvis takes the place of its body. **Every other joint takes the ORIENTATION of its body alone**: a joint that the physics opens under a violent blow never stretches the mesh. The
joints without a body, the fingers, a vertebra in between, keep the pose they had.

### ⚠️ Traps

- **The bind pose stands on the ground and faces +Z**, as for `SkeletonRig`.
- **A shape is along the axes of its BODY**, +Y its length, from the joint it turns about: `turn` goes from the joint to the body.
- **The skin of a file is not trusted**: an influence beyond the skin, a vertex that is not a number, are left out; a part that no vertex tells the size of is refused by its name.
- `range.rest` is where the angles are 0, not the bind pose: a body starts within its cone only if the clip does. The solver brings it back.

### Against Unreal Engine 5 and Unity

The *Physics Asset* of Unreal is made in its editor from the same measure of the skin, then corrected by hand and stored for one mesh. Unity's *Ragdoll Wizard* asks for its joints by hand
and measures from bone to bone, never on the skin. Here nothing is stored but the file of the skeleton, and a new mesh of the same skeleton has its bodies at once. Below Unreal: one shape
a part, and no editor to look at them. The weights of a human: P. de Leva, *Adjustments to Zatsiorsky-Seluyanov's segment inertia parameters*, J. Biomechanics 29(9), 1996.

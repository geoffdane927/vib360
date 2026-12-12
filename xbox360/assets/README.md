# Generated wireframe asset prototypes

Run from the repository root:

    python xbox360/tools/generate_vector_assets.py --out xbox360/assets/generated

Creates rabbit, frog, worm and super-form TMD models with matching ANM clips. Geometry is original hand-authored line art based on public model sheets and gameplay references; it is not extracted from the game and is not an exact copy of Vibri.

TMD output uses the standard 12-byte header, object table, flat LINE_F2 primitives and signed 16-bit vertices. ANM output follows the frame-offset and object-transform layout used by the community Vib-Ribbon Blender importer. Open the generated files with that importer to inspect them.

Important: the ANM interpretation is based on the community importer and needs validation against a genuine ANM sample. These files are not yet loaded by the Xbox runtime. Successful generation is not proof of XDK build or console compatibility.

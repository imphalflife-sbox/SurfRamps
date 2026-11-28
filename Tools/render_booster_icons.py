"""Render the Surf Booster build-menu icons in Blender (background, transparent PNGs).

    blender -b --factory-startup -P Tools/render_booster_icons.py -- <obj_dir> <texture_dir> <out_dir>

Same scene, camera and FICSIT ramp material as render_icons.py (the large two-sided ramp), plus the
booster chevrons (SurfBooster_Chevrons.obj from "Tools.SurfRampIconMeshes") glowing in each tier's colour.
Writes <out_dir>/IconDesc_SurfBooster_Mk<N>_512.png and _256.png.
"""
import os
import sys

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import render_icons as ri  # noqa: E402

# The chevron colours in game (ASurfBoosterBuildable TierColors), linear.
TIER_COLORS = {
    1: (0.15, 1.0, 0.25),   # green
    2: (0.1, 0.85, 1.0),    # cyan
    3: (1.0, 0.45, 0.05),   # orange
    4: (1.0, 0.15, 0.9),    # magenta
}
GLOW = 1.6  # higher clips to white and loses the tier colour


def chevron_material(color):
    mat = bpy.data.materials.new("Chevron")
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    nodes.clear()
    emit = nodes.new("ShaderNodeEmission")
    emit.inputs["Color"].default_value = (*color, 1.0)
    emit.inputs["Strength"].default_value = GLOW
    out = nodes.new("ShaderNodeOutputMaterial")
    links.new(emit.outputs["Emission"], out.inputs["Surface"])
    return mat


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if len(argv) < 3:
        raise SystemExit(__doc__)
    obj_dir, tex_dir, out_dir = argv[:3]
    os.makedirs(out_dir, exist_ok=True)
    for tier, color in TIER_COLORS.items():
        scene = ri.reset_scene()
        ramp = ri.import_ramp(os.path.join(obj_dir, "SurfRamp_TwoSided_L.obj"), ri.ramp_material(tex_dir))
        ri.import_ramp(os.path.join(obj_dir, "SurfBooster_Chevrons.obj"), chevron_material(color))
        ri.frame_camera(scene, ramp)  # framed on the ramp alone, exactly like the ramp icons
        for px in (512, 256):
            scene.render.resolution_x = scene.render.resolution_y = px
            scene.render.filepath = os.path.join(out_dir, f"IconDesc_SurfBooster_Mk{tier}_{px}.png")
            bpy.ops.render.render(write_still=True)
            print(f"[icons] wrote {scene.render.filepath}")


main()

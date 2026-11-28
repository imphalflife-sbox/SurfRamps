"""Render the SurfRamps build-menu icons in Blender (background, transparent PNGs).

    blender -b --factory-startup -P Tools/render_icons.py -- <obj_dir> <texture_dir> <out_dir> [variant ...]

<obj_dir>: the OBJ files from the "Tools.SurfRampIconMeshes" automation tool (Saved/SurfRampIcons).
<texture_dir>: FModel export of FicsitSet/Textures (TX_Ficsit_Ramp_01_BC.png, TX_Ficsit_Ramp_01_AOMasks.png).
Writes <out_dir>/IconDesc_SurfRamp_<variant>_512.png and _256.png.

The camera sits low beside the start of the ramp with a wide lens, so the near end looms large and the
far, turning end shrinks away (the exaggerated perspective of FG's build icons).
"""
import math
import os
import sys

import bpy
from mathutils import Vector

# The paint colour over the texture's paint mask (AOMasks green). White = the texture as is.
PAINT_TINT = (1.0, 1.0, 1.0, 1.0)
LENS_MM = 70.0
MARGIN = 1.08  # pull back a little past a tight fit
EYE = (-1.1, 0.8, 0.35)      # camera position, in units of the ramp size from its bounds
TARGET = (0.5, 0.5, 0.45)    # look-at point as a fraction of the bounds (x along, y across, z up)


def args():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if len(argv) < 3:
        raise SystemExit(__doc__)
    variants = argv[3:] or ["TwoSided_S", "TwoSided_M", "TwoSided_L", "OneSided_S", "OneSided_M", "OneSided_L"]
    return argv[0], argv[1], argv[2], variants


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.resolution_x = scene.render.resolution_y = 512
    scene.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.55, 0.6, 0.7, 1.0)
    bg.inputs["Strength"].default_value = 0.35
    scene.world = world
    sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    sun.data.energy = 4.5
    sun.data.angle = math.radians(8)
    # Key light from above the camera's side (+Y, the near end): the face toward the camera is lit, the
    # far face and the underside fall into shade, so the shape reads at small sizes.
    sun.rotation_euler = (math.radians(-45), 0, math.radians(-25))
    scene.collection.objects.link(sun)
    fill = bpy.data.objects.new("Fill", bpy.data.lights.new("Fill", "SUN"))
    fill.data.energy = 0.6
    fill.rotation_euler = (math.radians(60), 0, math.radians(20))
    scene.collection.objects.link(fill)
    return scene


def ramp_material(tex_dir):
    mat = bpy.data.materials.new("FicsitRamp")
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    bsdf = nodes["Principled BSDF"]
    bc = nodes.new("ShaderNodeTexImage")
    bc.image = bpy.data.images.load(os.path.join(tex_dir, "TX_Ficsit_Ramp_01_BC.png"))
    masks = nodes.new("ShaderNodeTexImage")
    masks.image = bpy.data.images.load(os.path.join(tex_dir, "TX_Ficsit_Ramp_01_AOMasks.png"))
    masks.image.colorspace_settings.name = "Non-Color"
    sep = nodes.new("ShaderNodeSeparateColor")
    links.new(masks.outputs["Color"], sep.inputs["Color"])
    # paint: mix BC towards BC * tint by the paint mask (green)
    tint = nodes.new("ShaderNodeMix"); tint.data_type = "RGBA"; tint.blend_type = "MULTIPLY"
    tint.inputs["B"].default_value = PAINT_TINT
    links.new(sep.outputs["Green"], tint.inputs["Factor"])
    links.new(bc.outputs["Color"], tint.inputs["A"])
    # ambient occlusion (red)
    ao = nodes.new("ShaderNodeMix"); ao.data_type = "RGBA"; ao.blend_type = "MULTIPLY"
    ao.inputs["Factor"].default_value = 1.0
    links.new(tint.outputs["Result"], ao.inputs["A"])
    links.new(sep.outputs["Red"], ao.inputs["B"])
    links.new(ao.outputs["Result"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.6
    bsdf.inputs["Metallic"].default_value = 0.15
    return mat


def import_ramp(path, mat):
    bpy.ops.wm.obj_import(filepath=path, forward_axis="Y", up_axis="Z")
    obj = bpy.context.selected_objects[0]
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    return obj


def frame_camera(scene, obj):
    world_pts = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
    verts = [obj.matrix_world @ v.co for v in obj.data.vertices]
    lo = Vector((min(p.x for p in world_pts), min(p.y for p in world_pts), min(p.z for p in world_pts)))
    hi = Vector((max(p.x for p in world_pts), max(p.y for p in world_pts), max(p.z for p in world_pts)))
    centre = (lo + hi) / 2
    size = (hi - lo).length
    # Beside the low start, on the outside of the turn (the path turns toward -Y), a bit above it, looking
    # along the ramp: the start looms, the high turning end recedes.
    eye = Vector((lo.x + EYE[0] * size, hi.y + EYE[1] * size, lo.z + EYE[2] * size))
    target = lo + (hi - lo) * Vector(TARGET)
    cam = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    cam.data.lens = LENS_MM
    cam.data.clip_end = size * 20
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.rotation_euler = (target - eye).to_track_quat("-Z", "Y").to_euler()
    centre = target
    bpy.context.view_layer.update()
    flat = [c for v in verts for c in v]
    loc, _ = cam.camera_fit_coords(bpy.context.evaluated_depsgraph_get(), flat)
    loc = Vector(loc)
    fwd = (centre - eye).normalized()
    cam.location = loc - fwd * (loc - centre).length * (MARGIN - 1.0)
    return cam


def main():
    obj_dir, tex_dir, out_dir, variants = args()
    os.makedirs(out_dir, exist_ok=True)
    for name in variants:
        scene = reset_scene()
        obj = import_ramp(os.path.join(obj_dir, f"SurfRamp_{name}.obj"), ramp_material(tex_dir))
        frame_camera(scene, obj)
        for px in (512, 256):
            scene.render.resolution_x = scene.render.resolution_y = px
            scene.render.filepath = os.path.join(out_dir, f"IconDesc_SurfRamp_{name}_{px}.png")
            bpy.ops.render.render(write_still=True)
            print(f"[icons] wrote {scene.render.filepath}")


if __name__ == "__main__":  # also imported by render_booster_icons.py
    main()

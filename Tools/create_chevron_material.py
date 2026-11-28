"""Create /SurfRamps/Materials/M_SurfBoosterChevron (run with the editor closed):

    UnrealEditor-Cmd FactoryGame.uproject -run=pythonscript -script="<path>/Tools/create_chevron_material.py"

Unlit and emissive in the tier colour (vector parameter "Color", set per booster), with a bright band
sliding along UV.X -- the arc distance in the push direction (MakeChevronMesh) -- so the chevrons visibly
flow the way the booster pushes.
"""
import unreal

PATH, NAME = "/SurfRamps/Materials", "M_SurfBoosterChevron"
MEL = unreal.MaterialEditingLibrary

if unreal.EditorAssetLibrary.does_asset_exist(f"{PATH}/{NAME}"):
    unreal.EditorAssetLibrary.delete_asset(f"{PATH}/{NAME}")
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("two_sided", True)


def expr(cls, x, y):
    return MEL.create_material_expression(mat, cls, x, y)


def const(v, x, y):
    e = expr(unreal.MaterialExpressionConstant, x, y)
    e.set_editor_property("r", v)
    return e


color = expr(unreal.MaterialExpressionVectorParameter, -600, -200)
color.set_editor_property("parameter_name", "Color")
color.set_editor_property("default_value", unreal.LinearColor(0.15, 1.0, 0.25, 1.0))

# Stripe = frac(UV.x * 0.5 - Time * 0.75): a band every 2 m sliding forward at 1.5 m/s.
uv = expr(unreal.MaterialExpressionTextureCoordinate, -1200, 100)
mask = expr(unreal.MaterialExpressionComponentMask, -1050, 100)
mask.set_editor_property("r", True); mask.set_editor_property("g", False)
mask.set_editor_property("b", False); mask.set_editor_property("a", False)
MEL.connect_material_expressions(uv, "", mask, "")
scale_u = expr(unreal.MaterialExpressionMultiply, -900, 100)
MEL.connect_material_expressions(mask, "", scale_u, "A")
MEL.connect_material_expressions(const(0.5, -1050, 200), "", scale_u, "B")
time = expr(unreal.MaterialExpressionTime, -1050, 300)
scale_t = expr(unreal.MaterialExpressionMultiply, -900, 300)
MEL.connect_material_expressions(time, "", scale_t, "A")
MEL.connect_material_expressions(const(0.75, -1050, 400), "", scale_t, "B")
sub = expr(unreal.MaterialExpressionSubtract, -750, 200)
MEL.connect_material_expressions(scale_u, "", sub, "A")
MEL.connect_material_expressions(scale_t, "", sub, "B")
stripe = expr(unreal.MaterialExpressionFrac, -600, 200)
MEL.connect_material_expressions(sub, "", stripe, "")

# Brightness = 0.45 + 0.55 * stripe, times an overall glow.
lerp = expr(unreal.MaterialExpressionLinearInterpolate, -450, 200)
MEL.connect_material_expressions(const(0.45, -600, 300), "", lerp, "A")
MEL.connect_material_expressions(const(1.0, -600, 380), "", lerp, "B")
MEL.connect_material_expressions(stripe, "", lerp, "Alpha")
glow = expr(unreal.MaterialExpressionMultiply, -300, 0)
MEL.connect_material_expressions(color, "", glow, "A")
MEL.connect_material_expressions(lerp, "", glow, "B")
out = expr(unreal.MaterialExpressionMultiply, -150, 0)
MEL.connect_material_expressions(glow, "", out, "A")
MEL.connect_material_expressions(const(4.0, -300, 120), "", out, "B")
MEL.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

MEL.recompile_material(mat)
unreal.EditorAssetLibrary.save_loaded_asset(mat)
unreal.log(f"[chevron] created {PATH}/{NAME}")

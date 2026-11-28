"""Import Art/Icons/*.png into /SurfRamps/Icons as UI textures (run inside the editor, editor closed):

    UnrealEditor-Cmd FactoryGame.uproject -run=pythonscript -script="<path>/Tools/import_icons.py"
"""
import os

import unreal

SRC = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Art", "Icons")
DEST = "/SurfRamps/Icons"

tasks = []
for name in sorted(os.listdir(SRC)):
    if not name.lower().endswith(".png"):
        continue
    task = unreal.AssetImportTask()
    task.filename = os.path.join(SRC, name)
    task.destination_path = DEST
    task.destination_name = os.path.splitext(name)[0]
    task.replace_existing = True
    task.automated = True
    task.save = False
    tasks.append(task)

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

for task in tasks:
    for path in task.imported_object_paths:
        tex = unreal.load_asset(path)
        if not isinstance(tex, unreal.Texture2D):
            continue
        # FG's build-menu icons: UI texture group, no mips, UI compression (keeps the alpha edge clean).
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("srgb", True)
        unreal.EditorAssetLibrary.save_loaded_asset(tex)
        unreal.log(f"[icons] imported {path}")

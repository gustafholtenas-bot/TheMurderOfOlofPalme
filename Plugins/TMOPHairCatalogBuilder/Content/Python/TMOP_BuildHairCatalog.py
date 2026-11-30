# -*- coding: utf-8 -*-
"""TMOP / Unreal Engine 5.8 Editor only.

Preview: scans Skeletal Mesh hair by gender/skeleton, prints proposed changes.
Apply: creates/links a textured hair material + the color Material Instances that
TMOPCharacterAppearanceComponent.cpp already references; safely merges hair rows
into the EXISTING /Game/TMOP/Appearance/DT_TMOP_AppearanceAssets.

Runs only from Tools menu / Execute Python Script. No modifications on startup.
"""
import copy
import datetime
import json
import os
import re
import sys
import traceback

import unreal

_THIS_DIR = os.path.dirname(os.path.abspath(__file__))
if _THIS_DIR not in sys.path:
    sys.path.insert(0, _THIS_DIR)
from tmop_hair_core import merge_hair_rows

# USER SETTINGS: set this to the source Texture2D path if you prefer not to
# select a texture in Content Browser before running the Apply command.
HAIR_TEXTURE_PATH = ""

CATALOG = "/Game/TMOP/Appearance/DT_TMOP_AppearanceAssets"
HAIR_ROOT = "/Game/TMOP/Appearance/hair"
PARENT_MATERIAL = "/Game/TMOP/Characters/Appearance/Materials/Hair1986/M_TMOP_Hair_Textured"
MATERIAL_FOLDER = "/Game/TMOP/Characters/Appearance/Materials/Hair1986"
BACKUP_FOLDER = "/Game/TMOP/Appearance/_TMOP_HairCatalogBackups"
MALE_BODY = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
FEMALE_BODY = "/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"

# These exact names are used by the existing C++ HairMaterials map.
# DarkBlond -> Brown, Cendre -> Blond, BlueBlack -> Black,
# SaltAndPepper -> Grey (by the existing color lookup).
COLORS = {
    "Blond": (0.67, 0.49, 0.28),
    "Brown": (0.28, 0.125, 0.055),
    "Dark": (0.085, 0.048, 0.031),
    "Black": (0.022, 0.019, 0.017),
    "Red": (0.48, 0.155, 0.052),
    "Grey": (0.42, 0.41, 0.38),
    "White": (0.82, 0.80, 0.75),
}


def log(msg):
    unreal.log("[TMOP Hair] " + str(msg))


def warn(msg):
    unreal.log_warning("[TMOP Hair] " + str(msg))


def fail(msg):
    raise RuntimeError("[TMOP Hair] " + str(msg))


def ensure_folder(folder):
    if not unreal.EditorAssetLibrary.does_directory_exist(folder):
        if not unreal.EditorAssetLibrary.make_directory(folder):
            fail("Cannot create folder: " + folder)


def load_asset(path):
    return unreal.EditorAssetLibrary.load_asset(path)


def mesh_skeleton(mesh):
    try:
        return mesh.get_skeleton()
    except Exception:
        return mesh.get_editor_property("skeleton")


def body_skeleton(path):
    body = load_asset(path)
    if not isinstance(body, unreal.SkeletalMesh):
        fail("Missing body Skeletal Mesh: " + path)
    skeleton = mesh_skeleton(body)
    if not skeleton:
        fail("Body has no Skeleton: " + path)
    return skeleton.get_path_name()


def detect_folder_gender(object_path):
    normalized = str(object_path).replace("\\", "/").lower()
    segments = normalized.split("/")
    if any(s in ("femalerigged", "female_rigged", "womensrigged", "womenrigged")
           or s.startswith("femalerigged") for s in segments):
        return "Female"
    if any(s in ("malerigged", "male_rigged", "mensrigged", "menrigged")
           or s.startswith("malerigged") for s in segments):
        return "Male"
    return None


def discover_hair_meshes():
    if not unreal.EditorAssetLibrary.does_directory_exist(HAIR_ROOT):
        fail("Hair folder not found: " + HAIR_ROOT)
    expected = {"Male": body_skeleton(MALE_BODY), "Female": body_skeleton(FEMALE_BODY)}
    records, rejected, missing_female, missing_male = [], [], True, True
    assets = unreal.EditorAssetLibrary.list_assets(
        HAIR_ROOT, recursive=True, include_folder=False)
    seen = set()
    for path in assets:
        gender = detect_folder_gender(path)
        if gender is None:
            continue
        asset = load_asset(path)
        if not isinstance(asset, unreal.SkeletalMesh):
            continue
        if asset.get_path_name().casefold() in seen:
            continue
        seen.add(asset.get_path_name().casefold())
        name = str(asset.get_name())
        # Folder says the gender; conflicting names are a configuration error.
        lower = name.casefold()
        if ((gender == "Male" and re.search(r"(?:_|-)female\d*$", lower)) or
            (gender == "Female" and re.search(r"(?:_|-)male\d*$", lower))):
            rejected.append((name, "gender in filename conflicts with its folder"))
            continue
        actual = mesh_skeleton(asset)
        actual_path = actual.get_path_name() if actual else "None"
        if actual_path != expected[gender]:
            rejected.append((name, "wrong Skeleton: %s; expected %s" % (actual_path, expected[gender])))
            continue
        if gender == "Female":
            missing_female = False
        else:
            missing_male = False
        records.append({"path": asset.get_path_name(), "name": name,
                        "gender": gender})
    return records, rejected, missing_female, missing_male


def get_table_rows():
    table = load_asset(CATALOG)
    if not isinstance(table, unreal.DataTable):
        fail("Appearance DataTable not found: " + CATALOG)
    text = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table)
    if not text:
        fail("Failed to export original DataTable; original will NOT be changed")
    rows = json.loads(text)
    if not isinstance(rows, list) or not rows or not all(r.get("Name") for r in rows):
        fail("Unexpected DataTable JSON format; refusing to overwrite")
    if len({str(r["Name"]).casefold() for r in rows}) != len(rows):
        fail("DataTable already has duplicate row names; resolve them first")
    return table, rows, text


def saved_path(relative_name, text):
    root = os.path.join(str(unreal.Paths.project_dir()), "Saved", "TMOP_HairCatalog")
    os.makedirs(root, exist_ok=True)
    path = os.path.join(root, relative_name)
    with open(path, "w", encoding="utf-8") as handle:
        handle.write(text)
    return path


def expected_material_path(color):
    name = "MI_TMOP_Hair_" + color
    return MATERIAL_FOLDER + "/" + name


def required_material_backup_list():
    result = []
    for color in COLORS:
        path = expected_material_path(color)
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            existing = load_asset(path)
            if not isinstance(existing, unreal.MaterialInstanceConstant):
                fail("Hair color asset is not MaterialInstanceConstant: " + path)
            result.append(path)
    return result


def ensure_asset_backup(path, stamp):
    ensure_folder(BACKUP_FOLDER)
    name = path.split("/")[-1]
    dest = BACKUP_FOLDER + "/" + name + "_Backup_" + stamp
    if unreal.EditorAssetLibrary.does_asset_exist(dest):
        fail("Backup path already exists: " + dest)
    if not unreal.EditorAssetLibrary.duplicate_asset(path, dest):
        fail("Could not back up " + path + ". Original untouched")
    if not unreal.EditorAssetLibrary.save_asset(dest):
        fail("Could not save backup " + dest + ". Original untouched")
    return dest


def is_hair_master_compatible(material):
    if not isinstance(material, unreal.Material):
        return False
    names = set()
    for expr in unreal.MaterialEditingLibrary.get_material_expressions(material):
        if hasattr(expr, "get_editor_property"):
            try:
                names.add(str(expr.get_editor_property("parameter_name")))
            except Exception:
                pass
    return {"HairTexture", "HairColor"}.issubset(names)


def texture_from_asset(obj):
    if isinstance(obj, unreal.Texture2D):
        return obj
    if isinstance(obj, (unreal.Material, unreal.MaterialInstance)):
        try:
            textures = [t for t in unreal.MaterialEditingLibrary.get_material_used_textures(obj)
                        if isinstance(t, unreal.Texture2D)]
        except Exception:
            return None
        if len(textures) == 1:
            return textures[0]
    return None


def resolve_texture(parent_exists):
    if HAIR_TEXTURE_PATH.strip():
        picked = texture_from_asset(load_asset(HAIR_TEXTURE_PATH.strip()))
        if picked:
            log("Using texture from HAIR_TEXTURE_PATH: " + picked.get_path_name())
            return picked
        fail("HAIR_TEXTURE_PATH must be Texture2D or a Material with exactly one Texture2D")
    # Selected Texture2D or an existing material with precisely one used texture.
    try:
        selected = list(unreal.EditorUtilityLibrary.get_selected_assets())
    except Exception:
        selected = []
    for item in selected:
        picked = texture_from_asset(item)
        if picked:
            log("Using selected source texture: " + picked.get_path_name())
            return picked
    # The earlier screenshot has hair_texture with a material icon, so also
    # inspect this particular asset if it is a material using one texture.
    common = [HAIR_ROOT + "/malerigged/hair_texture",
              HAIR_ROOT + "/femalerigged/hair_texture"]
    for path in common:
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            picked = texture_from_asset(load_asset(path))
            if picked:
                log("Using hair_texture source: " + picked.get_path_name())
                return picked
    # Do not arbitrarily choose a texture if the author has multiple UV atlases.
    if parent_exists:
        log("No new source texture selected; keeping existing master/MI HairTexture values")
        return None
    fail("Select your hair Texture2D in Content Browser (or a material that uses exactly one texture), then run Apply again. Alternatively set HAIR_TEXTURE_PATH at the top of this script. Nothing has changed.")


def connect(src, output_name, dst, input_name):
    if not unreal.MaterialEditingLibrary.connect_material_expressions(
            src, output_name, dst, input_name):
        fail("Material graph connection failed: %s -> %s" % (output_name, input_name))


def output(src, output_name, prop):
    if not unreal.MaterialEditingLibrary.connect_material_property(src, output_name, prop):
        fail("Material output connection failed: " + str(prop))


def create_master(texture):
    ensure_folder(MATERIAL_FOLDER)
    master = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_TMOP_Hair_Textured", MATERIAL_FOLDER,
        unreal.Material, unreal.MaterialFactoryNew())
    if not isinstance(master, unreal.Material):
        fail("Could not create master material " + PARENT_MATERIAL)
    master.set_editor_property("two_sided", True)
    master.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    lib = unreal.MaterialEditingLibrary
    tex = lib.create_material_expression(master, unreal.MaterialExpressionTextureSampleParameter2D, -620, -170)
    tex.set_editor_property("parameter_name", unreal.Name("HairTexture"))
    tex.set_editor_property("texture", texture)
    col = lib.create_material_expression(master, unreal.MaterialExpressionVectorParameter, -630, 80)
    col.set_editor_property("parameter_name", unreal.Name("HairColor"))
    col.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    multiply = lib.create_material_expression(master, unreal.MaterialExpressionMultiply, -290, -120)
    connect(tex, "RGB", multiply, "A")
    connect(col, "RGB", multiply, "B")
    output(multiply, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Optional alpha masking. UseAlphaMask=1 uses the hair atlas alpha;
    # set to 0 on a MI to render solid geometry if the texture has bad alpha.
    use_alpha = lib.create_material_expression(master, unreal.MaterialExpressionScalarParameter, -620, 330)
    use_alpha.set_editor_property("parameter_name", unreal.Name("UseAlphaMask"))
    use_alpha.set_editor_property("default_value", 1.0)
    one = lib.create_material_expression(master, unreal.MaterialExpressionConstant, -610, 490)
    one.set_editor_property("r", 1.0)
    lerp = lib.create_material_expression(master, unreal.MaterialExpressionLinearInterpolate, -290, 210)
    connect(one, "", lerp, "A")
    connect(tex, "A", lerp, "B")
    connect(use_alpha, "", lerp, "Alpha")
    output(lerp, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    rough = lib.create_material_expression(master, unreal.MaterialExpressionScalarParameter, -290, 490)
    rough.set_editor_property("parameter_name", unreal.Name("HairRoughness"))
    rough.set_editor_property("default_value", 0.65)
    output(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.layout_material_expressions(master)
    errors = list(lib.recompile_material(master))
    if errors:
        fail("Master material compiler errors: " + "; ".join(map(str, errors)))
    if not unreal.EditorAssetLibrary.save_loaded_asset(master, only_if_is_dirty=False):
        fail("Could not save master material")
    return master


def update_color_instances(master, texture):
    ensure_folder(MATERIAL_FOLDER)
    created, updated = [], []
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    lib = unreal.MaterialEditingLibrary
    for color, rgb in COLORS.items():
        name = "MI_TMOP_Hair_" + color
        path = expected_material_path(color)
        exists = unreal.EditorAssetLibrary.does_asset_exist(path)
        if exists:
            mi = load_asset(path)
        else:
            mi = tools.create_asset(name, MATERIAL_FOLDER,
                                    unreal.MaterialInstanceConstant,
                                    unreal.MaterialInstanceConstantFactoryNew())
        if not isinstance(mi, unreal.MaterialInstanceConstant):
            fail("Not a Material Instance Constant: " + path)
        lib.set_material_instance_parent(mi, master)
        if texture:
            if not lib.set_material_instance_texture_parameter_value(mi, "HairTexture", texture):
                fail("Unable to set HairTexture on " + path)
        if not lib.set_material_instance_vector_parameter_value(
                mi, "HairColor", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1)):
            fail("Unable to set HairColor on " + path)
        lib.update_material_instance(mi)
        if not unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False):
            fail("Unable to save MI " + path)
        (updated if exists else created).append(path)
    return created, updated


def validate_copy(table_path, json_path, expected_rows, stamp):
    temp_path = BACKUP_FOLDER + "/DT_TMOP_HairValidation_" + stamp
    if not unreal.EditorAssetLibrary.duplicate_asset(table_path, temp_path):
        fail("Could not duplicate DataTable for validation; original unchanged")
    try:
        temp = load_asset(temp_path)
        if not unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(temp, json_path):
            fail("Validation DataTable JSON import failed; original unchanged")
        names = set(str(n).casefold() for n in
                    unreal.DataTableFunctionLibrary.get_data_table_row_names(temp))
        expected = {str(row["Name"]).casefold() for row in expected_rows}
        if names != expected:
            fail("Validation DataTable lost/duplicated rows; original unchanged")
        after = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(temp))
        expected_by_name = {x["Name"].casefold(): x for x in expected_rows}
        for row in after:
            expected_row = expected_by_name[row["Name"].casefold()]
            if row.get("PartType") != expected_row.get("PartType"):
                fail("PartType changed in validation copy")
            if row.get("Gender") != expected_row.get("Gender"):
                fail("Gender failed to import on " + row["Name"])
    finally:
        if not unreal.EditorAssetLibrary.delete_asset(temp_path):
            warn("Temporary validation asset remains: " + temp_path)


def main(preview_only=True):
    log("*** %s ***" % ("PREVIEW (no writes)" if preview_only else "APPLY"))
    records, rejected, missing_female, missing_male = discover_hair_meshes()
    for name, reason in rejected:
        warn("SKIPPED " + name + ": " + reason)
    if missing_male:
        warn("No compatible male hair found in male rigged folder")
    if missing_female:
        warn("No compatible female hair found yet. You can run again after importing female rigs")
    if not records:
        fail("No compatible Skeletal Mesh hair found; original catalog untouched")
    table, rows, original_json = get_table_rows()
    updated_rows, actions = merge_hair_rows(rows, records)
    for verb, row_name, mesh_name, gender in actions:
        log("%s %s: %s [%s]" % (verb.upper(), row_name, mesh_name, gender))
    log("Compatible meshes: %d; proposed changed rows: %d; skipped: %d" %
        (len(records), len(actions), len(rejected)))
    if preview_only:
        log("PREVIEW OK. To apply, use Tools > TMOP: Build NPC Hair Catalog + Materials")
        return

    parent_exists = unreal.EditorAssetLibrary.does_asset_exist(PARENT_MATERIAL)
    if parent_exists and not is_hair_master_compatible(load_asset(PARENT_MATERIAL)):
        fail("Existing material " + PARENT_MATERIAL + " is not a compatible HairTexture/HairColor master; will not overwrite it")
    texture = resolve_texture(parent_exists)
    # Snapshot affected existing assets BEFORE modifying any data.
    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    original_path = saved_path("Original_" + stamp + ".json", original_json)
    merged_text = json.dumps(updated_rows, ensure_ascii=False, indent=2)
    merged_path = saved_path("Candidate_" + stamp + ".json", merged_text)
    report = ["TMOP Hair Catalog Build", "Date: " + stamp,
              "Catalog: " + CATALOG, "Source backup JSON: " + original_path,
              "New JSON: " + merged_path, "Meshes: %d" % len(records),
              "Rows changed: %d" % len(actions), "SKIPPED:"]
    report.extend("  %s: %s" % e for e in rejected)
    report.extend(["CHANGES:"] + ["  " + " / ".join(x) for x in actions])
    report_path = saved_path("Report_" + stamp + ".txt", "\n".join(report) + "\n")
    backups = []
    backups.append(ensure_asset_backup(CATALOG, stamp))
    for path in required_material_backup_list():
        backups.append(ensure_asset_backup(path, stamp))
    log("Backup DataTable + existing MIs in " + BACKUP_FOLDER)
    log("Report saved: " + report_path)

    # Validate the entire merged DataTable BEFORE modifying the original.
    if actions:
        validate_copy(CATALOG, merged_path, updated_rows, stamp)
        log("Test DataTable import verified; no existing rows lost")

    master = load_asset(PARENT_MATERIAL) if parent_exists else create_master(texture)
    created, updated = update_color_instances(master, texture)
    log("Color Material Instances: %d created, %d updated" % (len(created), len(updated)))

    if actions:
        if not unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, merged_path):
            fail("Could not update original DataTable! Restore from backup " + backups[0])
        after_names = {str(n).casefold() for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(table)}
        expected_names = {str(x["Name"]).casefold() for x in updated_rows}
        if after_names != expected_names:
            fail("Catalog row mismatch after import. Restore from backup: " + backups[0])
        if not unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False):
            fail("Could not save DataTable. Backup: " + backups[0])
    log("DONE. %d hair assets registered; %d row changes." % (len(records), len(actions)))
    log("The existing TMOP C++ selects the seven MI_TMOP_Hair_* variants using HairColorCategory / evidence")
    warn("NOTE: The existing MI_TMOP_Hair_* materials are also used by some BEARDS. Because their parent material was updated, verify beard UVs; backups are available in " + BACKUP_FOLDER)
    if not actions:
        log("No DataTable changes needed; materials were still checked")


try:
    _mode = globals().get("TMOP_ACTION", "apply")
    main(preview_only=(_mode == "preview"))
except Exception as _exc:
    unreal.log_error("[TMOP Hair] FAILED: " + str(_exc))
    unreal.log_error(traceback.format_exc())

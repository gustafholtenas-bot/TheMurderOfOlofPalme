# -*- coding: utf-8 -*-
"""
TMOP / UE 5.8: uppdatera DEN EXISTERANDE DT_TMOP_AppearanceAssets i Unreal.
- Hittar de riktiga kvinnliga jackorna i Content Browser (inkl. lokala imports).
- Registrerar nya Skeletal Mesh-plagg och rättar kön för befintliga rader.
- Bevarar alla övriga datatabell-rader; inga personprofiler rörs.
- Skapar både .uasset- och JSON-backup, validerar import på en testkopia
  INNAN originaltabellen ändras.
Kör i UNREAL EDITOR, inte i vanlig Windows-Python.
"""

import copy
import datetime
import json
import os
import re

import unreal

TABLE_PATH = "/Game/TMOP/Appearance/DT_TMOP_AppearanceAssets"
OUTERWEAR_DIR = "/Game/TMOP/Appearance/Clothing/1986/Meshes/Outerwear"
BACKUP_ASSET_DIR = "/Game/TMOP/Appearance/_TMOP_CatalogBackups"
GENERIC_MATERIAL = (
    "/Game/TMOP/Characters/Appearance/Materials/Clothing1986/"
    "MI_TMOP_Clothing_White.MI_TMOP_Clothing_White"
)

# Exkludera andra plagg i mappen: deras kategori är UpperBody, inte Outerwear.
EXCLUDED_NAMES = {"t-shirt", "t_shirt", "shirtlongskjorta"}

# Namn vars kvinnliga och manliga versioner inte har samma stavning.
MALE_PARTNERS = {
    "polisjacka_female": "police_jacket",
    "trenchcoat_female": "trenchcoat_male",
    "trenchcoat_female2": "trenchcoat_male",
}

# Specialtexturer får aldrig bytas mot ett av de sex generiska tygmaterialen.
PROTECTED_FRAGMENTS = (
    "polis", "police", "abab", "vakt", "security",
    "palsskid", "tunnjackaghandi", "krageupp", "fluffig",
)

def log(msg):
    unreal.log("[TMOP Outerwear Update] " + str(msg))

def fail(msg):
    raise RuntimeError("[TMOP Outerwear Update] " + msg)

def normalized_name(name):
    return str(name).strip().lower()

def is_female(name):
    n = normalized_name(name)
    return bool(re.search(r"(?:_|-)female\d*$", n))

def is_male(name):
    n = normalized_name(name)
    return bool(re.search(r"(?:_|-)male\d*$", n))

def stem(name):
    return re.sub(r"(?:_|-)(female|male)\d*$", "", normalized_name(name))

def partner_for(female_name):
    return MALE_PARTNERS.get(normalized_name(female_name), stem(female_name))

def is_protected(name):
    n = normalized_name(name)
    return any(fragment in n for fragment in PROTECTED_FRAGMENTS)

def classify(name):
    n = normalized_name(name)
    if is_protected(n):
        if "polis" in n or "police" in n:
            return "PreserveCatalog", ["Police", "Uniform", "Jacket", "Winter"], True
        if "abab" in n or "security" in n or "vakt" in n:
            return "PreserveCatalog", ["Security", "Uniform", "Jacket"], True
        if "fluffig" in n or "pals" in n:
            return "PreserveCatalog", ["Coat", "Winter"], True
        return "PreserveCatalog", ["Jacket", "Winter"], True
    if "jeans" in n or "denim" in n:
        return "Denim", ["Jacket", "Jeans", "Denim", "Blue"], False
    if "quilted" in n:
        return "Quilted", ["Jacket", "Quilted", "Winter"], False
    if "puffer" in n:
        return "Synthetic", ["Jacket", "Quilted", "Winter", "Synthetic"], False
    if "leather" in n or "skinn" in n or "läder" in n:
        return "Leather", ["Jacket", "LeatherJacket", "Leather"], False
    if "anorak" in n:
        return "Synthetic", ["Jacket", "Parka", "Winter", "Synthetic"], False
    if "arbetsjacka" in n:
        return "Cotton", ["Jacket", "Cotton"], False
    if "trench" in n:
        return "Cotton", ["Coat", "Long", "Cotton"], False
    if "wintercoat" in n:
        return "Wool", ["Coat", "Winter", "Wool"], False
    if "kavaj" in n:
        return "Wool", ["Jacket", "Formal", "Wool"], False
    return "PreserveCatalog", ["Jacket"], True

def list_skeletal_outerwear():
    names = {}
    listed = unreal.EditorAssetLibrary.list_assets(
        OUTERWEAR_DIR, recursive=False, include_folder=False)
    for object_path in listed:
        asset = unreal.EditorAssetLibrary.load_asset(object_path)
        if not isinstance(asset, unreal.SkeletalMesh):
            continue
        name = str(asset.get_name())
        if normalized_name(name) in EXCLUDED_NAMES:
            continue
        names[normalized_name(name)] = (name, str(asset.get_path_name()))
    return names

def ref_matches(value, object_path):
    # Handles paths like '/Game/.../Mesh.Mesh' and decorated soft-object paths.
    return object_path.casefold() in str(value or "").casefold()

def all_rows_for_mesh(rows, mesh_path):
    return [row for row in rows if ref_matches(row.get("Mesh", ""), mesh_path)]

def set_gender(row, gender):
    old_state = (row.get("Gender"), copy.deepcopy(row.get("CompatibleBodyBuilds")),
                 copy.deepcopy(row.get("Tags")))
    row["Gender"] = gender
    if gender == "Female":
        # Female NPCs use the imported base mesh, regardless of BodyBuild.
        row["CompatibleBodyBuilds"] = []
    tags = row.get("Tags")
    if isinstance(tags, list):
        tags = [t for t in tags if str(t) not in ("Male", "Female")]
        if gender in ("Male", "Female"):
            tags.append(gender)
        row["Tags"] = tags
    return old_state != (
        row.get("Gender"), row.get("CompatibleBodyBuilds"), row.get("Tags"))

def create_outerwear_row(template, name, mesh_path, gender, used_names):
    row = copy.deepcopy(template)
    key = "TMOP_1986_OW_" + re.sub(r"[^A-Z0-9]+", "_", name.upper()).strip("_")
    base_key = key
    i = 2
    while key.casefold() in used_names:
        key = base_key + "_" + str(i)
        i += 1
    used_names.add(key.casefold())

    surface, tags, protected = classify(name)
    row.update({
        "Name": key,
        "CatalogId": key,
        "PartType": "Outerwear",
        "Mesh": mesh_path,
        "StaticMesh": "None",
        "Material": "None" if protected else GENERIC_MATERIAL,
        "SurfaceType": surface,
        "SurfaceMaterialSlotNames": [],
        "Gender": gender,
        "CompatibleBodyBuilds": [],
        "MinimumAge": 0,
        "MaximumAge": 0,
        "EarliestYear": 1970,
        "LatestYear": 1989,
        "Tags": tags + ([gender] if gender in ("Female", "Male") else []),
        # Uniforms should be chosen explicitly, not randomly by a 'Jacket' tag.
        "SelectionWeight": 0.0 if ("polis" in name.lower() or "police" in name.lower()
                                   or "abab" in name.lower()) else 1.0,
        "HiddenBodyRegions": 12,
        "bObscuredFallback": False,
        "DefaultPrimaryColor": {"R": 1.0, "G": 1.0, "B": 1.0, "A": 1.0},
        "DefaultSecondaryColor": {"R": 1.0, "G": 1.0, "B": 1.0, "A": 1.0},
    })
    return row

def export_original(table):
    raw = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table)
    if not raw:
        fail("Det gick inte att exportera ursprungstabellen. Inget har ändrats.")
    rows = json.loads(raw)
    if not isinstance(rows, list) or not rows:
        fail("Ursprungstabellen är tom eller har fel JSON-format.")
    if not all(isinstance(x, dict) and x.get("Name") for x in rows):
        fail("Datatabellens JSON-rader saknar Name; avbryter för säkerhets skull.")
    return rows, raw

def save_json(path, content):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(content)

def verify_rows(table, expected_names):
    actual = set(str(x).casefold()
                 for x in unreal.DataTableFunctionLibrary.get_data_table_row_names(table))
    expected = set(str(x).casefold() for x in expected_names)
    return actual == expected

def run():
    if not unreal.EditorAssetLibrary.does_asset_exist(TABLE_PATH):
        fail("Katalogen hittades inte: " + TABLE_PATH)
    if not unreal.EditorAssetLibrary.does_directory_exist(OUTERWEAR_DIR):
        fail("Klädmappen hittades inte: " + OUTERWEAR_DIR)
    table = unreal.EditorAssetLibrary.load_asset(TABLE_PATH)
    if not isinstance(table, unreal.DataTable):
        fail("Tillgången är inte en DataTable: " + TABLE_PATH)
    if not unreal.EditorAssetLibrary.does_asset_exist(GENERIC_MATERIAL):
        log("VARNING: Neutralt basmaterial saknas. Generiska tyger får behålla "
            "originalmaterial på nya rader.")
        generic_exists = False
    else:
        generic_exists = True

    rows, original_json = export_original(table)
    original_names = {str(r["Name"]).casefold() for r in rows}
    used_names = set(original_names)
    template = next((r for r in rows
                    if str(r.get("PartType", "")).endswith("Outerwear")), None)
    if template is None:
        fail("Hittar ingen befintlig Outerwear-rad att använda som mall.")

    assets = list_skeletal_outerwear()
    female_names = {n for n in assets if is_female(n)}
    if len(female_names) < 2:
        fail("Hittade färre än två kvinnliga jackmeshar i Content Browser; "
             "kontrollera mappen. Ingen tabell har ändrats.")

    male_partners = set()
    for n in female_names:
        male_partners.add(partner_for(n))
    updates, additions, missing = [], [], []
    for n, (name, mesh_path) in sorted(assets.items()):
        explicit_gender = ("Female" if is_female(n)
                           else "Male" if is_male(n) or n in male_partners
                           else "Unknown")
        existing = all_rows_for_mesh(rows, mesh_path)
        if existing:
            # Preserve all custom data on existing rows, aside from
            # their demonstrably female/male mesh compatibility.
            for row in existing:
                changed = False
                if explicit_gender != "Unknown":
                    changed |= set_gender(row, explicit_gender)
                if is_protected(name):
                    if row.get("SurfaceType") != "PreserveCatalog":
                        row["SurfaceType"] = "PreserveCatalog"
                        changed = True
                    # A generic fabric override must not conceal an authored
                    # police/security/special textile's original mesh material.
                    material = str(row.get("Material", ""))
                    if ("/MI_TMOP_Clothing_" in material or
                            "/MI_TMOP_Fabric_" in material):
                        row["Material"] = "None"
                        changed = True
                if changed:
                    updates.append((str(row["Name"]), explicit_gender, name))
            continue

        # Existing unisex rows remain untouched. For NEW meshes in the
        # old largely-male collection, use Male unless a female name says otherwise.
        # This prevents a male-only jacket getting picked for Quinn.
        gender = explicit_gender if explicit_gender != "Unknown" else "Male"
        new_row = create_outerwear_row(template, name, mesh_path, gender, used_names)
        if not generic_exists and new_row["Material"] == GENERIC_MATERIAL:
            new_row["Material"] = "None"
        rows.append(new_row)
        additions.append((new_row["Name"], gender, name))
    # Existing rows referencing female assets get corrected even if asset
    # was not newly imported; the mesh path match above handles that.

    if not additions and not updates:
        log("Allt är redan registrerat. Inga ändringar behövs.")
        return

    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    project_dir = str(unreal.Paths.project_dir())
    backup_root = os.path.join(project_dir, "Saved", "TMOP_AppearanceCatalog_Backup")
    original_path = os.path.join(backup_root, "Original_" + stamp + ".json")
    merged_path = os.path.join(backup_root, "Updated_" + stamp + ".json")
    report_path = os.path.join(backup_root, "Report_" + stamp + ".txt")
    save_json(original_path, original_json)
    save_json(merged_path, json.dumps(rows, indent=2, ensure_ascii=False))
    report = [
        "ORIGINAL: " + TABLE_PATH,
        "Original rows: " + str(len(original_names)),
        "Updated rows: " + str(len(rows)),
        "",
        "NEW:",
    ]
    report += ["  " + str(x) for x in additions]
    report += ["", "MODIFIED:"]
    report += ["  " + str(x) for x in updates]
    save_json(report_path, "\n".join(report) + "\n")

    # Native .uasset backup before any mutation; gives recovery path.
    if not unreal.EditorAssetLibrary.does_directory_exist(BACKUP_ASSET_DIR):
        unreal.EditorAssetLibrary.make_directory(BACKUP_ASSET_DIR)
    backup = BACKUP_ASSET_DIR + "/DT_TMOP_AppearanceAssets_Backup_" + stamp
    test = BACKUP_ASSET_DIR + "/DT_TMOP_AppearanceAssets_Validation_" + stamp
    if not unreal.EditorAssetLibrary.duplicate_asset(TABLE_PATH, backup):
        fail("Kunde inte skapa .uasset-backup. Originalet är oförändrat.")
    if not unreal.EditorAssetLibrary.save_asset(backup):
        fail("Kunde inte spara .uasset-backup. Originalet är oförändrat.")
    if not unreal.EditorAssetLibrary.duplicate_asset(TABLE_PATH, test):
        fail("Kunde inte skapa valideringskopia. Originalet är oförändrat.")

    log("Kontrollerar den färdiga JSON-filen mot en separat datatabell...")
    test_table = unreal.EditorAssetLibrary.load_asset(test)
    if not unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(
            test_table, merged_path):
        fail("Import av nya rader misslyckades på testkopian. "
             "Originalet är orört. Läs Unreal Output Log.")
    expected_names = {r["Name"] for r in rows}
    if not verify_rows(test_table, expected_names):
        fail("Valideringskopian har fel antal rader. Originalet är orört.")
    unreal.EditorAssetLibrary.delete_asset(test)

    log("Valideringen lyckades. Uppdaterar originalkatalogen...")
    if not unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(
            table, merged_path):
        fail("Import av originalkatalogen misslyckades. "
             "Återställ från säkerhetskopian " + backup)
    if not verify_rows(table, expected_names):
        fail("Antal rader stämmer inte efter import. Återställ från " + backup)
    if not unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False):
        fail("Katalogen kunde inte sparas. Backuppen finns i " + backup)

    log("KLART: " + str(len(additions)) + " nya plagg, " +
        str(len(updates)) + " uppdaterade rader.")
    log("Katalogen har nu " + str(len(rows)) + " rader; "
        "samtliga " + str(len(original_names)) + " ursprungliga rader finns kvar.")
    log("BACKUP (Unreal): " + backup)
    log("BACKUP (JSON): " + original_path)
    log("RAPPORT: " + report_path)
    log("Starta Play igen för att tilldela kläderna till NPC:er på nytt.")

if __name__ == "__main__":
    run()

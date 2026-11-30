# -*- coding: utf-8 -*-
"""
READ ONLY: audits the LIVE UE DataTables, never writes to Content.
Output: Saved/TMOP/AppearanceUsageAudit/*.csv and *.txt.

Definitions:
'Explicit' means People.AppearanceProfile.CatalogId (or compatible nested catalog
fields) refers to the row. 'Automatic candidate' means selection weight > 0,
asset geometry exists and it is not a fallback/marked pending; it is NOT proof
that any agent selected it at runtime. 'Review candidate' is not safe to delete
until player UI, C++ defaults and manual scene choices are checked.
"""
import csv
import datetime
import json
import os
from collections import Counter, defaultdict

import unreal

TABLES = {
    "appearance": [
        "/Game/TMOP/Appearance/DT_TMOP_AppearanceAssets",
        "/Game/TMOP/Characters/Appearance/Data/DT_TMOP_AppearanceAssets",
    ],
    "people": [
        "/Game/TMOP/Agents/People/DT_TMOP_People",
        "/Game/TMOP/People/DT_TMOP_People",
    ],
}
# These two folders correspond to the hairstyles supplied by the user.
# All Skeletal Meshes in them are treated as the desired hairstyle inventory;
# they are never automatically added, deleted or changed by this tool.
WANTED_HAIR_FOLDERS = {
    "Male": "/Game/TMOP/Appearance/hair/malerigged",
    "Female": "/Game/TMOP/Appearance/hair/femalerigged",
}

PREFIX = "[TMOP Appearance Audit] "


def log(s):
    unreal.log(PREFIX + str(s))


def warn(s):
    unreal.log_warning(PREFIX + str(s))


def strip_enum(val):
    s = str(val or "")
    return s.rsplit("::", 1)[-1].strip()


def object_path(raw):
    if isinstance(raw, dict):
        raw = raw.get("AssetPathName") or raw.get("ObjectPath") or raw.get("AssetName") or ""
    path = str(raw or "").strip()
    if not path or path.casefold() in ("none", "null", "nullobject"):
        return ""
    if "'" in path:
        bits = path.split("'")
        if len(bits) >= 2 and bits[1].startswith("/Game/"):
            path = bits[1]
    return path


def ref_key(raw):
    return strip_enum(raw).casefold()


def parse_float(value, default=0.0):
    try:
        return float(value)
    except (TypeError, ValueError):
        return default


def export_table(which):
    found = []
    for path in TABLES[which]:
        if not unreal.EditorAssetLibrary.does_asset_exist(path):
            continue
        asset = unreal.EditorAssetLibrary.load_asset(path)
        if not isinstance(asset, unreal.DataTable):
            continue
        payload = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(asset)
        data = json.loads(payload) if payload else []
        if data:
            found.append((path, data))
    if not found:
        raise RuntimeError("Could not read LIVE {} DataTable at any expected path: {}".format(which, TABLES[which]))
    if len(found) > 1:
        # Wrong-table false positives are worse than stopping.
        raise RuntimeError("Multiple live {} tables found. Resolve which one is configured in TMOPPersonRegistryDirector: {}".format(
            which, [x[0] for x in found]))
    return found[0]


def catalog_refs(value, output):
    """Collect saved CatalogId references even in deeply nested appearance structs."""
    if isinstance(value, list):
        for item in value:
            catalog_refs(item, output)
    elif isinstance(value, dict):
        for key, item in value.items():
            if str(key).casefold() == "catalogid" and isinstance(item, str) and item.strip().casefold() != "none":
                output.add(ref_key(item))
            else:
                catalog_refs(item, output)


def exists(path):
    if not path:
        return False
    try:
        return bool(unreal.EditorAssetLibrary.does_asset_exist(path))
    except Exception:
        return False


def collect_wanted_hair():
    result = {}
    for gender, folder in WANTED_HAIR_FOLDERS.items():
        if not unreal.EditorAssetLibrary.does_directory_exist(folder):
            warn("Missing wanted hair folder: " + folder)
            continue
        for path in unreal.EditorAssetLibrary.list_assets(folder, recursive=True, include_folder=False):
            try:
                asset = unreal.EditorAssetLibrary.load_asset(path)
                if not isinstance(asset, unreal.SkeletalMesh):
                    continue
                result[path.casefold()] = (gender, path, str(asset.get_name()))
            except Exception as exc:
                warn("Cannot inspect hair {}: {}".format(path, exc))
    return result


def get_mesh_ref(row):
    part = strip_enum(row.get("PartType"))
    if part == "Hair" and object_path(row.get("Groom")):
        return object_path(row.get("Groom"))
    return object_path(row.get("Mesh")) or object_path(row.get("StaticMesh"))


def material_ref(row):
    return object_path(row.get("Material"))


def report():
    appearance_path, assets = export_table("appearance")
    people_path, people = export_table("people")
    log("Appearance: {} rows ({})".format(len(assets), appearance_path))
    log("People: {} rows ({})".format(len(people), people_path))

    explicit = defaultdict(list)
    for index, person in enumerate(people):
        refs = set()
        # Explicit selections in saved person profiles, not free text evidence.
        catalog_refs(person.get("AppearanceProfile", {}), refs)
        if not refs:
            continue
        label = str(person.get("EntityId") or person.get("FullName") or person.get("Name") or index)
        for cid in refs:
            explicit[cid].append(label)

    wanted = collect_wanted_hair()
    registered_wanted = set()
    detailed = []
    by_category = Counter()
    candidate = []
    for row in assets:
        cid = str(row.get("CatalogId") or row.get("Name") or "").strip()
        name = str(row.get("Name") or cid)
        part = strip_enum(row.get("PartType"))
        gender = strip_enum(row.get("Gender"))
        mesh_path = get_mesh_ref(row)
        mesh_ok = exists(mesh_path)
        weight = parse_float(row.get("SelectionWeight"))
        tags = row.get("Tags") or []
        if isinstance(tags, str):
            tags = [tags]
        blocked = bool(row.get("bObscuredFallback")) or ("PendingAsset" in tags)
        key = ref_key(cid)
        explicit_names = explicit.get(key, [])
        fallback = cid.startswith("UNKNOWN_") or cid.startswith("FACE_STANDARD_") or bool(row.get("bObscuredFallback"))
        desired = wanted.get(mesh_path.casefold()) if mesh_path else None
        if desired:
            registered_wanted.add(mesh_path.casefold())
        gender_mismatch = bool(desired and gender not in (desired[0], "Unknown"))
        is_groom = bool(object_path(row.get("Groom")))
        automatic = bool(weight > 0 and not blocked and mesh_ok)
        # The player editor can offer an asset independently of SelectionWeight.
        # UI eligibility also depends on body/skeleton and is NOT proven here.
        player_maybe = bool(mesh_ok and not blocked)

        if desired and gender_mismatch:
            status = "FIX_WANTED_HAIR_GENDER"
        elif desired:
            status = "KEEP_DESIRED_HAIR"
        elif explicit_names:
            status = "EXPLICIT_PERSON_REFERENCE"
        elif fallback:
            status = "PROTECTED_FALLBACK"
        elif automatic:
            status = "AUTO_SELECTION_CANDIDATE"
        elif player_maybe:
            status = "REVIEW_PLAYER_ONLY_OR_LEGACY"
        else:
            status = "REVIEW_MISSING_OR_INACTIVE"
        by_category[status] += 1
        item = {
            "CatalogId": cid, "RowName": name, "PartType": part, "Gender": gender,
            "MeshOrGroom": mesh_path, "MeshExists": mesh_ok,
            "Material": material_ref(row),
            "MaterialExists": exists(material_ref(row)) if material_ref(row) else "",
            "SelectionWeight": weight, "ExplicitPersonCount": len(explicit_names),
            "ExamplePeople": "; ".join(explicit_names[:8]),
            "AutomaticEligible": automatic, "PotentialPlayerMenuEntry": player_maybe,
            "WantedHairFolder": desired[0] if desired else "",
            "IsGroom": is_groom,
            "GroomAutoSelectionRisk": bool(is_groom and automatic),
            "GenderMismatchForWantedHair": gender_mismatch,
            "Status": status,
        }
        detailed.append(item)
        if status.startswith("REVIEW_") or status == "FIX_WANTED_HAIR_GENDER" or item["GroomAutoSelectionRisk"]:
            candidate.append(item)

    hair_gaps = []
    for key, (gender, path, mesh_name) in sorted(wanted.items()):
        if key not in registered_wanted:
            hair_gaps.append({"ExpectedGender": gender, "MeshName": mesh_name, "AssetPath": path,
                              "Result": "NOT_REGISTERED_IN_APPEARANCE_CATALOG"})

    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    root = os.path.join(str(unreal.Paths.project_saved_dir()), "TMOP", "AppearanceUsageAudit", stamp)
    os.makedirs(root, exist_ok=True)

    def write_csv(name, rows, columns):
        path = os.path.join(root, name)
        with open(path, "w", encoding="utf-8-sig", newline="") as out:
            w = csv.DictWriter(out, fieldnames=columns, extrasaction="ignore")
            w.writeheader()
            w.writerows(rows)
        log(path)
        return path

    columns = list(detailed[0].keys()) if detailed else ["CatalogId"]
    write_csv("01_AllAppearanceRows.csv", detailed, columns)
    write_csv("02_ManualReviewCandidates.csv", candidate, columns)
    write_csv("03_DesiredHairNotRegistered.csv", hair_gaps,
              ["ExpectedGender", "MeshName", "AssetPath", "Result"])
    write_csv("05_AllDesiredHairMeshes.csv",
              [{"ExpectedGender": gender, "MeshName": name, "AssetPath": path,
                "CatalogRegistered": key in registered_wanted}
               for key, (gender, path, name) in sorted(wanted.items())],
              ["ExpectedGender", "MeshName", "AssetPath", "CatalogRegistered"])
    write_csv("04_ExplicitPeopleReferences.csv",
              [{"CatalogId": k, "People": "; ".join(v), "Count": len(v)} for k, v in sorted(explicit.items())],
              ["CatalogId", "People", "Count"])

    lines = [
        "TMOP APPEARANCE USAGE AUDIT (READ ONLY)",
        "Generated: " + stamp,
        "Appearance source: " + appearance_path,
        "People source: " + people_path,
        "Catalog rows: " + str(len(assets)),
        "People: " + str(len(people)),
        "Wanted Skeletal Mesh hair assets found: " + str(len(wanted)),
        "Wanted hair meshes missing catalog rows: " + str(len(hair_gaps)),
        "Groom catalog rows eligible for automatic NPC selection: " +
            str(sum(1 for x in detailed if x["GroomAutoSelectionRisk"])) ,
        "",
        "Row status breakdown:",
    ]
    for k, v in sorted(by_category.items()):
        lines.append("  {}: {}".format(k, v))
    lines += [
        "", "NOTE: 'not referenced by People' is NOT the same as unused.",
        "Rows may be matched by evidence automatically, selected manually in the player",
        "appearance menu, referenced by Blueprints/Config/C++, or used as fallbacks.",
        "The tool never deletes or modifies the DataTables or their assets.",
        "Rows with Review_* are candidates for human inspection, NOT deletion.",
    ]
    with open(os.path.join(root, "00_README_Results.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    for line in lines:
        log(line)


if __name__ == "__main__":
    try:
        report()
    except Exception as exc:
        warn("Audit aborted without changing any assets: {}".format(exc))
        raise

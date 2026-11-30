"""Pure-Python helpers: catalog row generation and naming (no Unreal imports)."""
import copy
import re


def hairstyle_tags(asset_name):
    name = asset_name.lower().replace("_", " ").replace("-", " ")
    tags = ["Hair"]
    for needle, tag in (
        ("long", "Long"), ("medium", "Medium"), ("short", "Short"),
        ("curly", "Curly"), ("curl", "Curly"), ("wavy", "Wavy"),
        ("straight", "Straight"), ("afro", "Afro"), ("buzz", "BuzzCut"),
        ("mullet", "Mullet"), ("ponytail", "Ponytail"),
        ("part", "SidePart"), ("fringe", "Fringe"),
        ("receding", "Receding"), ("punk", "Punk"),
    ):
        if needle in name and tag not in tags:
            tags.append(tag)
    # Important: hairstyle names (e.g. HAIR_LONG_BROWN) do not imply the
    # NPC's hair COLOR. Color is selected separately by HairColorCategory.
    return tags


def make_catalog_id(name, gender):
    safe = re.sub(r"[^A-Z0-9]+", "_", name.upper()).strip("_")
    prefix = "TMOP_HAIR_F_" if gender == "Female" else "TMOP_HAIR_M_"
    return (prefix + safe)[:110]


def object_path_matches(stored, object_path):
    def normalize(value):
        value = str(value or "").lower().replace("\\", "/")
        # UE soft object path exports can be wrapped as SkeletalMesh'/Game/...'
        value = value.strip("'\" ")
        if "'/game/" in value:
            value = "/game/" + value.split("'/game/", 1)[1]
        return value.strip("'\" ")
    return normalize(stored) == normalize(object_path)


def new_hair_row(template, row_key, name, mesh_path, gender):
    row = copy.deepcopy(template)
    row.update({
        "Name": row_key,
        "CatalogId": row_key,
        "PartType": "Hair",
        "Mesh": mesh_path,
        "StaticMesh": "None",
        "Groom": "None",
        "GroomBinding": "None",
        "Material": "None",  # HairMaterials selects a colored MI at runtime.
        "Gender": gender,
        "CompatibleBodyBuilds": [],
        "MinimumAge": 0,
        "MaximumAge": 0,
        "EarliestYear": 1970,
        "LatestYear": 1989,
        "Tags": hairstyle_tags(name),
        "SelectionWeight": 1.0,
        "HiddenBodyRegions": 0,
        "bObscuredFallback": False,
        "SurfaceType": "PreserveCatalog",
        "SurfaceMaterialSlotNames": [],
    })
    return row


def merge_hair_rows(rows, mesh_records):
    """Return (rows, actions). Existing rows unrelated to imported meshes are preserved."""
    rows = copy.deepcopy(rows)
    keys = {str(x.get("Name", "")).casefold() for x in rows}
    template = next((x for x in rows if x.get("PartType") == "Hair"), None)
    if template is None:
        raise ValueError("No Hair row exists in the DataTable to use as a template")
    actions = []
    for record in sorted(mesh_records, key=lambda x: (x["gender"], x["name"].casefold())):
        path, gender, name = record["path"], record["gender"], record["name"]
        existing = [x for x in rows if x.get("PartType") == "Hair"
                    and object_path_matches(x.get("Mesh"), path)]
        if existing:
            for row in existing:
                if row.get("Gender") != gender or row.get("CompatibleBodyBuilds"):
                    row["Gender"] = gender
                    row["CompatibleBodyBuilds"] = []
                    actions.append(("updated", row["Name"], name, gender))
            continue
        candidate = make_catalog_id(name, gender)
        if candidate.casefold() in keys:
            # Name collision with a different mesh: NEVER overwrite it.
            suffix = 2
            while (candidate + "_" + str(suffix)).casefold() in keys:
                suffix += 1
            candidate = candidate + "_" + str(suffix)
        keys.add(candidate.casefold())
        rows.append(new_hair_row(template, candidate, name, path, gender))
        actions.append(("created", candidate, name, gender))
    return rows, actions

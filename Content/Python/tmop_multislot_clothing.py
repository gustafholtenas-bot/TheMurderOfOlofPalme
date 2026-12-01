"""TMOP 2026-11-30 - Multi-material clothing slot audit + safe DataTable JSON proposal.

Unreal 5.8 / Python Editor Script Plugin. Run from Unreal Python console:
  import tmop_multislot_clothing as m
  m.run()

This never modifies the live DataTable, meshes or materials. It first exports the
current DataTable in Unreal, and only generates a proposed reimport JSON + audit.
Rerun with filled-in manual slots using m.run(manual_csv='...csv') if ambiguous.
"""

from pathlib import Path
import csv
import datetime
import json
import re
import unreal

TABLE_PATH = "/Game/TMOP/Characters/Appearance/Data/DT_TMOP_AppearanceAssets"
CLOTHING_TYPES = {"Outerwear", "UpperBody", "Trousers", "Footwear", "Gloves", "Scarf"}
PROTECTED_WORDS = ("police", "polis", "guard", "vakt", "security", "uniform", "abab")
# Confirmed from the user's puffer jacket: T-shirt in slot 0, jacket in slot 1.
# Only applied to this exact source mesh with *exactly* two slots; not generic blazers.
CONFIRMED_SLOT_INDEX = {"puffer_jacket": 1}

# Specific garment vs shirt/lining/trim material heuristics. Generic names such
# as 'Material_0' or 'MI_0' are deliberately not enough to auto-pick a slot.
OUTER_TERMS = (
    "jacket", "jacka", "kavaj", "blazer", "coat", "trench", "puffer",
    "quilt", "parkas", "parka", "anorak", "outer", "overcoat", "shell",
    "yttertyg", "overdel", "leather", "läder", "denim", "wool", "ylle",
    "suit", "kostym", "textile", "cloth",
)
INNER_TERMS = (
    "tshirt", "t-shirt", "t_shirt", "tee", "shirt", "skjorta", "skjort",
    "undershirt", "under_shirt", "inner", "underlayer", "lining", "foder",
    "tröja", "troja", "topp", "top",
)
TRIM_TERMS = (
    "button", "knapp", "zipper", "zip", "dragkedja", "badge", "emblem",
    "patch", "metal", "metall", "buckle", "spänne", "label", "logo",
    "skin", "hud", "face", "eyelash", "hair", "sole", "sula",
    "shoelace", "laces", "lace", "knit_trim", "trim",
)

def _log(message):
    unreal.log("TMOP MultiSlot: " + str(message))

def _text(v):
    return str(v or "")

def _plain_mesh_path(mesh_path):
    p = _text(mesh_path).strip()
    if not p or p.lower() == "none":
        return ""
    # DataTable soft-object paths are usually /Game/.../mesh.mesh
    if "'" in p and p.endswith("'"):
        p = p.split("'", 1)[1][:-1]
    return p

def _mesh_stem(mesh_path):
    return _plain_mesh_path(mesh_path).rsplit("/", 1)[-1].split(".", 1)[0].casefold()

def _as_name(obj, attribute):
    try:
        value = obj.get_editor_property(attribute)
        return _text(value)
    except Exception:
        return ""

def _material_slots(mesh):
    # Skeletal meshes. We deliberately do not infer slot names from JSON.
    raw = mesh.get_editor_property("materials")
    slots = []
    for i, element in enumerate(raw):
        slot = _as_name(element, "material_slot_name")
        imported = _as_name(element, "imported_material_slot_name")
        mat = ""
        try:
            interface = element.get_editor_property("material_interface")
            mat = interface.get_name() if interface else ""
        except Exception:
            pass
        if slot in ("", "None"):
            # Never write an invented material-slot name to the DataTable.
            raise ValueError("Slot %d har inget giltigt material_slot_name" % i)
        slots.append({"index": i, "slot": slot, "imported": imported, "material": mat})
    return slots

def _has_term(s, term):
    # Handle CamelCase and underscores with substring matching; single-letter
    # tokens are never used. Examples: jacket_outside, tshirt_material.
    return term in s

def _score(slot):
    s = " ".join((slot["slot"], slot["imported"], slot["material"])).casefold()
    outer = [x for x in OUTER_TERMS if _has_term(s, x)]
    inner = [x for x in INNER_TERMS if _has_term(s, x)]
    trim  = [x for x in TRIM_TERMS if _has_term(s, x)]
    # 'tshirt' includes 'shirt'; still unambiguously inner.
    if inner or trim:
        return -10, "inner/trim: " + ", ".join((inner+trim)[:4])
    if outer:
        return 10, "outer: " + ", ".join(outer[:4])
    return 0, "generic"

def _suggest(mesh_path, slots, manual_indices=None):
    if len(slots) < 2:
        return [], "SINGLE_SLOT", "only one material slot"
    names = [s["slot"] for s in slots]
    if len(set(names)) != len(names):
        return [], "REVIEW", "duplicate material slot names"
    if manual_indices is not None:
        if (not manual_indices or any(i < 0 or i >= len(slots) for i in manual_indices)
                or len(set(manual_indices)) != len(manual_indices)):
            return [], "ERROR", "invalid manual slot indices: %s" % manual_indices
        return [slots[i]["slot"] for i in manual_indices], "MANUAL", "approved mesh slot indices %s" % manual_indices
    scored = [_score(slot) for slot in slots]
    strong = [i for i, (n, _) in enumerate(scored) if n > 0]
    excluded = [i for i, (n, _) in enumerate(scored) if n < 0]
    neutral = [i for i, (n, _) in enumerate(scored) if n == 0]
    stem = _mesh_stem(mesh_path)
    if len(strong) == 1:
        return [slots[strong[0]]["slot"]], "AUTO", "unique named outer fabric slot"
    if len(strong) > 1 and len(excluded) >= 1 and not neutral:
        return [slots[i]["slot"] for i in strong], "AUTO", "all named outer slots; excluded shirt/trim"
    if not strong and len(slots) == 2 and len(excluded) == 1:
        j = 1 - excluded[0]
        return [slots[j]["slot"]], "AUTO", "other slot explicitly names shirt/lining/trim"
    if stem in CONFIRMED_SLOT_INDEX and len(slots) == 2:
        idx = CONFIRMED_SLOT_INDEX[stem]
        # Never silently override an explicit contradictory name.
        if scored[idx][0] < 0 or scored[1-idx][0] > 0:
            return [], "REVIEW", "confirmed slot order contradicts current slot labels"
        return [slots[idx]["slot"]], "KNOWN", "previously verified slot order for exact puffer mesh"
    return [], "REVIEW", "generic or ambiguous slot names/materials: check mesh in Unreal"

def _export_live_datatable(table, output_path):
    lib = unreal.DataTableFunctionLibrary
    if hasattr(lib, "export_data_table_to_json_file"):
        ok = lib.export_data_table_to_json_file(table, str(output_path))
        if not ok or not output_path.is_file():
            raise RuntimeError("DataTable JSON export failed: " + str(output_path))
    elif hasattr(table, "export_to_json_file"):
        ok = table.export_to_json_file(str(output_path))
        if not ok or not output_path.is_file():
            raise RuntimeError("DataTable JSON export failed")
    elif hasattr(lib, "export_data_table_to_json_string"):
        output_path.write_text(lib.export_data_table_to_json_string(table), encoding="utf-8")
    else:
        raise RuntimeError("Unreal API cannot export this DataTable as JSON")
    raw = output_path.read_bytes()
    for enc in ("utf-8-sig", "utf-16"):
        try:
            return json.loads(raw.decode(enc))
        except (UnicodeError, ValueError):
            pass
    raise RuntimeError("Could not parse live DataTable JSON")

def _load_manual(csv_path):
    if not csv_path:
        return {}
    path = Path(csv_path)
    if not path.is_file():
        raise RuntimeError("Manual choice CSV missing: " + str(path))
    result = {}
    with path.open("r", encoding="utf-8-sig", newline="") as file:
        for row in csv.DictReader(file):
            raw = (row.get("outer_slot_indices") or "").strip()
            if not raw:
                continue
            mesh = (row.get("mesh_path") or "").strip()
            if not mesh:
                raise RuntimeError("Manual CSV row missing mesh_path")
            try:
                indices = [int(x) for x in re.split(r"[,; ]+", raw) if x]
            except ValueError:
                raise RuntimeError("Expected numeric slot indices in manual CSV: " + raw)
            if mesh in result:
                raise RuntimeError("Duplicate manual choices for mesh " + mesh)
            result[mesh] = indices
    return result

def _write_csv(path, records, fields):
    with path.open("w", encoding="utf-8-sig", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fields, extrasaction="ignore")
        w.writeheader()
        w.writerows(records)

def run(manual_csv=None, table_path=TABLE_PATH):
    """Export live table, inspect all unique clothing meshes, create safe proposal."""
    table = unreal.load_asset(table_path)
    if not table:
        raise RuntimeError("AppearanceAssets DataTable missing: " + table_path)
    output_dir = Path(unreal.Paths.project_saved_dir()) / "TMOP_MultiSlot_Clothing"
    output_dir.mkdir(parents=True, exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S_%f")
    snapshot_path = output_dir / ("BACKUP_CurrentAppearanceAssets_%s.json" % stamp)
    rows = _export_live_datatable(table, snapshot_path)
    if not isinstance(rows, list) or not rows:
        raise RuntimeError("Expected DataTable JSON array; no data modified")
    ids = [r.get("Name") for r in rows]
    if any(not x for x in ids) or len(set(ids)) != len(ids):
        raise RuntimeError("Missing or duplicate DataTable row Names. No data modified")
    manual = _load_manual(manual_csv)
    known_meshes = {}
    groups = {}
    for row in rows:
        if row.get("PartType") not in CLOTHING_TYPES:
            continue
        mesh_path = _plain_mesh_path(row.get("Mesh"))
        if not mesh_path:
            continue
        groups.setdefault(mesh_path, []).append(row)
    report = []
    review = []
    updated = []
    audit = []
    for mesh_path, group in sorted(groups.items()):
        mesh = unreal.load_asset(mesh_path)
        mesh_error = ""
        slots = []
        if not mesh:
            mesh_error = "mesh not found"
        else:
            try:
                slots = _material_slots(mesh)
            except Exception as exc:
                mesh_error = "material slots inaccessible: " + str(exc)
        if mesh_error:
            picked, result, why = [], "ERROR", mesh_error
        else:
            picked, result, why = _suggest(mesh_path, slots, manual.get(mesh_path))
        slot_display = " | ".join("%d:%s (original:%s, mat:%s)" %
                 (s["index"],s["slot"],s["imported"],s["material"]) for s in slots)
        eligible = [r for r in group if
             "MI_TMOP_Fabric_" in _text(r.get("Material")) and
             not r.get("bObscuredFallback", False) and
             not any(x in (r.get("CatalogId", "") or "").casefold() for x in PROTECTED_WORDS)]
        to_change = []
        for r in eligible:
            previous = r.get("SurfaceMaterialSlotNames") or []
            if previous:
                missing = [n for n in previous if n not in [s["slot"] for s in slots]]
                if missing:
                    result_for_row = "INVALID_EXISTING_SLOTS"
                else:
                    result_for_row = "ALREADY_CONFIGURED"
            elif len(slots) > 1 and picked:
                r["SurfaceMaterialSlotNames"] = list(picked)
                to_change.append(r.get("Name"))
                updated.append((r.get("Name"), mesh_path, list(picked)))
                result_for_row = "UPDATED"
            elif len(slots) > 1:
                result_for_row = result
            else:
                result_for_row = "NO_CHANGE"
            audit.append({
                "catalog_id":r.get("CatalogId"),"row_name":r.get("Name"),
                "part_type":r.get("PartType"),"mesh_path":mesh_path,
                "slot_count":len(slots),"available_slots":slot_display,
                "prior_or_current_selection":";".join(r.get("SurfaceMaterialSlotNames") or []),
                "status":result_for_row, "reason":why,
            })
        if len(slots)>1 and eligible and not picked and result in ("REVIEW", "ERROR"):
            review.append({"mesh_path":mesh_path,"outer_slot_indices":"",
                "material_slots":slot_display,"catalog_ids":";".join(r.get("CatalogId", "") for r in eligible),
                "reason":why})
        report.append({"mesh_path":mesh_path,"slots":len(slots),
             "slot_descriptions":slot_display,"suggested_outer_slots":";".join(picked),
             "status":result,"reason":why,
             "catalog_rows":len(group),"fabric_rows":len(eligible),"updated_rows":len(to_change)})
    # Export candidate only; the original .uasset and live table remain untouched.
    proposed = output_dir / ("DT_TMOP_AppearanceAssets_MultiSlot_%s.json" % stamp)
    with proposed.open("w",encoding="utf-8-sig") as f:
        json.dump(rows, f, ensure_ascii=False, indent=2)
    # Names and rows must be preserved exactly.
    final = json.loads(proposed.read_text(encoding="utf-8-sig"))
    if len(final)!=len(rows) or [r.get("Name") for r in final] != ids:
        proposed.unlink(missing_ok=True)
        raise RuntimeError("Output validation failed: row order or IDs changed")
    _write_csv(output_dir/("Clothing_MeshSlot_Audit_%s.csv"%stamp),report,
       ["mesh_path","slots","slot_descriptions","suggested_outer_slots","status","reason","catalog_rows","fabric_rows","updated_rows"])
    _write_csv(output_dir/("Clothing_RowChanges_%s.csv"%stamp),audit,
       ["catalog_id","row_name","part_type","mesh_path","slot_count","available_slots","prior_or_current_selection","status","reason"])
    review_file = output_dir / ("ManualSlotChoices_%s.csv" % stamp)
    _write_csv(review_file,review,["mesh_path","outer_slot_indices","material_slots","catalog_ids","reason"])
    summary=("Live DataTable snapshot: %s\nProposed JSON: %s\nClothing meshes checked: %d\n"
             "Rows updated: %d\nAmbiguous multi-slot meshes: %d\n"
             "IMPORTANT: No Unreal asset was modified. Review uncertain meshes before reimport.\n") % (
                 snapshot_path,proposed,len(groups),len(updated),len(review))
    (output_dir/("SUMMARY_%s.txt"%stamp)).write_text(summary,encoding="utf-8")
    _log(summary)
    if review:
        _log("Review ambiguous multi-slot meshes at: %s"%review_file)
        _log("Enter outer_slot_indices (0 or 1 or 0;2), then run m.run(manual_csv=path)")
    return str(proposed)

if __name__ == "__main__":
    run()

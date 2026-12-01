# TMOP / UE 5.8: resolve the REAL slot name for the outer layer of puffer_jacket.
# This script makes a new JSON for DataTable reimport. It does NOT modify the
# DataTable, Skeletal Mesh, or any asset inside Unreal automatically.
from pathlib import Path
import json
import unreal

MESH_PATH = "/Game/TMOP/Appearance/Clothing/1986/Meshes/Outerwear/puffer_jacket.puffer_jacket"
QUILTED = "MI_TMOP_Fabric_Quilted"
TEMPLATE = Path(__file__).with_name("TMOP_AppearanceAssets_Source_323.json")

def _log(s):
    unreal.log("TMOP PUFFER: " + str(s))

def run():
    mesh = unreal.load_asset(MESH_PATH)
    if mesh is None:
        raise RuntimeError("Puffer Skeletal Mesh hittades inte: " + MESH_PATH)
    slots = list(mesh.get_editor_property("materials"))
    if len(slots) != 2:
        raise RuntimeError("Väntade exakt 2 materialslots på puffer_jacket, fick %s. Ingen fil ändrades." % len(slots))
    names = [str(x.get_editor_property("material_slot_name")) for x in slots]
    if not names[0] or not names[1] or names[0] == names[1] or names[1] == "None":
        raise RuntimeError("Materialslot-namnen är ogiltiga/duplicerade: %s. Ingen fil ändrades." % names)
    _log("Slot 0 (T-shirt enligt din mesh): %s" % names[0])
    _log("Slot 1 (täckjacka enligt din mesh): %s" % names[1])
    # Fail closed if slot naming explicitly contradicts the supplied slot order.
    s0, s1 = names[0].lower(), names[1].lower()
    outer_words = ("puffer", "jacket", "jacka", "coat", "outer")
    tee_words = ("shirt", "tshirt", "t_shirt", "tee")
    if any(w in s0 for w in outer_words) and any(w in s1 for w in tee_words):
        raise RuntimeError("Namnen antyder omvänd slotordning. Ingen fil ändrades: %s" % names)

    rows = json.loads(TEMPLATE.read_text(encoding="utf-8-sig"))
    if not isinstance(rows,list) or len(rows) != 323:
        raise RuntimeError("Template har inte 323 rader – ingen fil ändrades")
    seen_ids = set()
    edited = []
    for row in rows:
        cid = row.get("CatalogId",row.get("Name"))
        if cid in seen_ids:
            raise RuntimeError("Dubblerat CatalogId: " + str(cid))
        seen_ids.add(cid)
        if str(row.get("Mesh", "")).casefold() != MESH_PATH.casefold():
            continue
        if QUILTED not in str(row.get("Material", "")):
            # Keep UNKNOWN / obscured entries and bespoke materials intact.
            continue
        if row.get("PartType") != "Outerwear":
            continue
        row["SurfaceMaterialSlotNames"] = [names[1]]
        edited.append(str(cid))
    if len(edited) != 8:
        raise RuntimeError("Förväntade 8 civila puffer-varianter, hittade %d. Ingen fil ändrades. %s" % (len(edited),edited))

    folder = Path(unreal.Paths.project_saved_dir()) / "TMOP_PufferSlotFix"
    folder.mkdir(parents=True, exist_ok=True)
    pretty = json.dumps(rows,ensure_ascii=False,indent=2)
    utf16 = folder / "DT_TMOP_AppearanceAssets_PufferSlots_UTF16.json"
    utf8 = folder / "DT_TMOP_AppearanceAssets_PufferSlots_UTF8.json"
    utf16.write_text(pretty,encoding="utf-16")
    utf8.write_text(pretty,encoding="utf-8-sig")
    report = folder / "PufferSlots_Report.txt"
    report.write_text("Source template: 323 rows\nSlot 0 (T-shirt): %s\nSlot 1 (puffer): %s\nUpdated %d rows: %s\n" %
        (names[0],names[1],len(edited),", ".join(edited)),encoding="utf-8")
    _log("Klar: 8 puffer-varianter uppdaterade. Ingen DataTable har ändrats automatiskt.")
    _log("Reimportera: " + str(utf16))
    _log("Rapport: " + str(report))
    return str(utf16)

if __name__ == "__main__":
    run()

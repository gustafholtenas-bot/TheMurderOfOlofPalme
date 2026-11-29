"""TMOP UE5.8 read-only fabric-material audit.
Run via Unreal Editor > Tools > Execute Python Script; inspect Output Log.
No asset or C++ modifications.
"""
import unreal

ROOT = "/Game/TMOP/Characters/Appearance/Materials/Clothing1986"
FABRICS = ("Cotton", "Denim", "Leather", "Quilted", "Synthetic", "Wool")
PARAMS = ("FabricColor", "FabricNormal", "FabricRoughness")


def log(text):
    unreal.log("TMOP Fabric Audit: " + text)


def warn(text):
    unreal.log_warning("TMOP Fabric Audit: " + text)


def asset_path(obj):
    return obj.get_path_name() if obj else "<none>"


def run():
    master = unreal.load_asset(ROOT + "/M_TMOP_ClothingFabric1986")
    if master:
        log("Master: " + asset_path(master))
    else:
        warn("MISSING MASTER: M_TMOP_ClothingFabric1986")
    for kind in FABRICS:
        mi = unreal.load_asset(ROOT + "/MI_TMOP_Fabric_" + kind)
        if not mi or not isinstance(mi, unreal.MaterialInstanceConstant):
            warn("MISSING INSTANCE: MI_TMOP_Fabric_" + kind)
            continue
        try:
            parent = mi.get_editor_property("parent")
        except Exception:
            parent = None
        log("%s: Parent=%s" % (kind, asset_path(parent)))
        if not parent:
            warn("%s has no parent!" % kind)
        for param in PARAMS:
            try:
                tex = unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(mi, param)
                log("   %s=%s" % (param, asset_path(tex)))
                if tex and tex.get_path_name().startswith("/Engine/"):
                    warn("   %s/%s uses a neutral engine texture. It may look flat." % (kind, param))
            except Exception as error:
                warn("   Could not read %s/%s: %s" % (kind, param, error))
    try:
        selected = unreal.EditorLevelLibrary.get_selected_level_actors()
    except Exception:
        selected = []
    for actor in selected[:4]:
        log("Selected editor actor: " + actor.get_name())
        for component in actor.get_components_by_class(unreal.SkeletalMeshComponent):
            component_name = component.get_name().lower()
            if not any(token in component_name for token in
                       ("outerwear", "trouser", "upperbody", "footwear", "glove", "scarf")):
                continue
            for slot in range(component.get_num_materials()):
                material = component.get_material(slot)
                log("   %s slot %d = %s" %
                    (component.get_name(), slot, asset_path(material)))
    log("Done (read-only). For actual PIE NPC assignments, enable bLogCivilianFabricAssignments on one test agent.")


if __name__ == "__main__":
    run()

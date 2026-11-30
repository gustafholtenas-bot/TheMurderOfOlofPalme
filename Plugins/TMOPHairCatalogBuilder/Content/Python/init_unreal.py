"""Register editor commands. Deliberately does not change content on startup."""
import os
import unreal


def _register_menu():
    base = os.path.join(os.path.dirname(__file__), "TMOP_BuildHairCatalog.py")
    tools = unreal.ToolMenus.get()
    menu = tools.extend_menu("LevelEditor.MainMenu.Tools")
    for suffix, label, fn in [
        ("Preview", "TMOP: Preview NPC Hair Catalog", "preview"),
        ("Apply", "TMOP: Build NPC Hair Catalog + Materials", "apply"),
    ]:
        entry = unreal.ToolMenuEntry(
            name="TMOP_NPC_HairCatalog_" + suffix,
            type=unreal.MultiBlockType.MENU_ENTRY)
        entry.set_label(label)
        entry.set_tool_tip("Scans Skeletal Mesh hair for Manny / Quinn. Apply makes catalog backups before modifying assets.")
        command = 'import runpy; runpy.run_path({!r}, init_globals={{"TMOP_ACTION": {!r}}})'.format(base, fn)
        entry.set_string_command(unreal.ToolMenuStringCommandType.PYTHON, "", command)
        menu.add_menu_entry("TMOP", entry)
    tools.refresh_all_widgets()


try:
    _register_menu()
except Exception as exc:
    unreal.log_warning("[TMOP Hair] Could not add menu entries: " + str(exc))
    unreal.log_warning("[TMOP Hair] Use Tools > Execute Python Script: TMOP_BuildHairCatalog.py")

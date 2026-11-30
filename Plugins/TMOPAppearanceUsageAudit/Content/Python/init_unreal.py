"""Adds a menu item. Never executes the audit automatically on editor startup."""
import os
import unreal

try:
    menus = unreal.ToolMenus.get()
    menu = menus.extend_menu("LevelEditor.MainMenu.Tools")
    entry = unreal.ToolMenuEntry(
        name="TMOP_AppearanceUsageAudit_UE58",
        type=unreal.MultiBlockType.MENU_ENTRY,
    )
    entry.set_label("TMOP: Audit Appearance Asset Usage (Read Only)")
    entry.set_tool_tip("Export explicit uses, auto-selection eligibility and desired hair inventory to CSV. Makes no changes.")
    path = os.path.join(os.path.dirname(__file__), "tmop_audit_appearance_usage.py")
    entry.set_string_command(
        unreal.ToolMenuStringCommandType.PYTHON, "",
        "import runpy; runpy.run_path({!r}, run_name='__main__')".format(path),
    )
    menu.add_menu_entry("TMOP", entry)
    menus.refresh_all_widgets()
except Exception as exc:
    unreal.log_warning("[TMOP Appearance Audit] Menu unavailable: {}. Use Tools > Execute Python Script.".format(exc))

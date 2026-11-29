"""Register an optional menu command. Does NOT modify the catalog on startup."""
import os
import runpy
import unreal


def run_outerwear_update():
    script = os.path.join(os.path.dirname(__file__), "TMOP_UpdateFemaleOuterwear_UE58.py")
    runpy.run_path(script, run_name="__main__")


def _register_menu():
    menus = unreal.ToolMenus.get()
    menu = menus.extend_menu("LevelEditor.MainMenu.Tools")
    entry = unreal.ToolMenuEntry(name="TMOP_UpdateFemaleOuterwear_UE58", type=unreal.MultiBlockType.MENU_ENTRY)
    entry.set_label("TMOP: Update Female Outerwear Catalog")
    entry.set_tool_tip("Manually update DT_TMOP_AppearanceAssets (creates backups first).")
    script = os.path.join(os.path.dirname(__file__), "TMOP_UpdateFemaleOuterwear_UE58.py")
    command = "import runpy; runpy.run_path({!r}, run_name='__main__')".format(script)
    entry.set_string_command(unreal.ToolMenuStringCommandType.PYTHON, "", command)
    menu.add_menu_entry("TMOP", entry)
    menus.refresh_all_widgets()


try:
    _register_menu()
except Exception as exc:
    unreal.log_warning("TMOP Female Outerwear: menu registration unavailable: " + str(exc))
    unreal.log_warning("Use Tools > Execute Python Script and select TMOP_UpdateFemaleOuterwear_UE58.py")

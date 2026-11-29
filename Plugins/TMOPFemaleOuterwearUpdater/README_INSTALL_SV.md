# TMOP Female Outerwear Updater — Unreal Engine 5.8

Detta är **den oförändrade uppdateringslogiken** från `TMOP_UpdateFemaleOuterwear_UE58.py` (paketet 2026-11-28), placerad i en fristående **Editor-Python-pluginmapp**. Pluginen ändrar ingenting automatiskt när projektet öppnas.

## Installation

1. Stäng Unreal Engine och packa upp ZIP-filen i projektets rotmapp så att den färdiga sökvägen är:
   `TheMurderOfOlofPalme/Plugins/TMOPFemaleOuterwearUpdater/TMOPFemaleOuterwearUpdater.uplugin`
2. Starta Unreal 5.8. Aktivera **Python Editor Script Plugin** och **TMOP Female Outerwear Catalog Updater** via **Edit > Plugins** om det behövs. Starta om editorn.
3. Spara projektet, stoppa Play In Editor och stäng DataTable-fliken.
4. Välj **Tools > TMOP: Update Female Outerwear Catalog** (om menyalternativet registrerats).
5. Om menyalternativet inte visas: använd **Tools > Execute Python Script** och välj
   `Plugins/TMOPFemaleOuterwearUpdater/Content/Python/TMOP_UpdateFemaleOuterwear_UE58.py`.
6. Se **Output Log** och filtrera på `[TMOP Outerwear Update]`.

## Vad händer?

- Uppdaterar den *befintliga* `/Game/TMOP/Appearance/DT_TMOP_AppearanceAssets` utifrån riktiga Skeletal Mesh-plagg i Outerwear-mappen.
- Registrerar kvinnliga varianter och bevarar övriga rader/material.
- Tar `.uasset`-backup samt JSON-backup och validerar mot en kopia före ändring.
- Om du importerar nya kvinnliga jackor kan du köra kommandot igen.

**Ingen C++-kompilering behövs.** Detta är en projektplugin för Unreal Editor, inte en runtime-plugin. Den har inte kunnat testas inne i Unreal 5.8 i denna miljö.

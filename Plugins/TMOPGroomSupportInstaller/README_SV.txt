TMOP GROOM SUPPORT – PLUGINMAPP FÖR UE 5.8

OBS! Detta är en Unreal-pluginmapp som innehåller ett INSTALLATIONSSKRIPT,
inte en fristående runtime-plugin. Groom-stödet måste integreras i
Plugins/TMOPEngine eftersom spelarens utseendemenu och NPC-systemet redan
ligger där. Enbart kopiering av pluginmappen aktiverar INTE Groom-stödet.

1. Stäng Unreal och Visual Studio. Säkerhetskopiera projektet.
2. Kopiera mappen Plugins/TMOPGroomSupportInstaller till projektets Plugins.
3. Öppna PowerShell i projektets ROTMAPP (där .uproject finns).
4. Kör kontrollen:
   py Plugins\TMOPGroomSupportInstaller\Scripts\install_groom_support.py . --dry-run
5. Om kontrollen lyckas, kör installationen EN GÅNG:
   py Plugins\TMOPGroomSupportInstaller\Scripts\install_groom_support.py .
6. Generera om Visual Studio-projektet, bygg om TMOPEngine och starta UE 5.8.
7. Kontrollera att Groom / HairStrands är aktiverad.
8. Lägg till Hair-rad HAIR_CHARLOTTE_GROOM i DT_TMOP_AppearanceAssets,
   välj Groom = haircharlotte och ange eventuell GroomBinding.
9. Testa i Appearance-menyn och på en enskild NPC innan massanvändning.

Installatören validerar originaltexter före ändring och sparar backup i
TMOP_GroomBackups. Ändringarna är ännu INTE verifierade genom UE-kompilering.

Önskar du ren kopiera-och-aktivera-installation utan patch av TMOPEngine,
krävs en annan integration i huvudpluginens publika gränssnitt.

# TMOP – NPC-hår, material och hårfärger (UE 5.8)

Editor-plugin som registrerar importerade Skeletal Mesh-frisyrer för män och kvinnor,
bygger ett gemensamt texturerat hårmaterial och ställer in sju färg-Material Instances.
**Saknar C++ och kräver ingen omkompilering.** Pluginen ändrar INGET automatiskt
vid editorstart. Den påverkar inte Groom-systemet.

## 1. Installera

1. Stäng Unreal Editor. Packa upp ZIP-filen i projektroten
   `C:\Users\User\Documents\Unreal Projects\TheMurderOfOlofPalme\`.
2. Aktivera `Python Editor Script Plugin` och
   `TMOP NPC Hair Catalog & Color Materials` i **Edit > Plugins**.
3. Starta om editorn.
4. Spara din nivå och stäng fliken för `DT_TMOP_AppearanceAssets` före körning.

## 2. Förbered hårmesharna

- Manliga Skeletal Mesh-frisyrer: `/Game/TMOP/Appearance/hair/malerigged/`
- Kvinnliga Skeletal Mesh-frisyrer: `/Game/TMOP/Appearance/hair/femalerigged/`
- Män ska använda exakt samma Skeleton-asset som `SKM_Manny_Simple`.
- Kvinnor ska använda exakt samma Skeleton-asset som `SKM_Quinn_Simple`.
- Fel Skeleton, Static Mesh och okönade/okända mappar ignoreras och loggas.
- Frisyrens färgkod i namnet (ex. `LONG_BROWN`) används INTE som låst NPC-hårfärg.

## 3. Ange en källtextur

Markera en **Texture2D** i Content Browser – helst en neutral/gråskalig hårtextur
vars UV-atlas passar dina importerade hårmeshar – före körning.

Alternativt markera ett befintligt **Material** som använder exakt en Texture2D.
Scriptet försöker även läsa den tidigare visade
`/Game/TMOP/Appearance/hair/malerigged/hair_texture`
om det materialet använder exakt en textur.

Om ingen användbar textur hittas gör verktyget inga ändringar och ber dig
välja en Texture2D. Vill du låsa sökvägen kan du redigera `HAIR_TEXTURE_PATH`
i `Content/Python/TMOP_BuildHairCatalog.py`.

Materialet blir ett tvåsidigt *Masked* material. `UseAlphaMask=1` använder
källtexturens alfakanal för hårkort. Om din textur inte har korrekt alpha:
ändra `UseAlphaMask=0` i respektive Material Instance för solida hårmeshar.

## 4. Kör i Unreal

1. **Tools > TMOP: Preview NPC Hair Catalog**. Inga ändringar sker.
2. Läs Output Log och sök på `[TMOP Hair]`.
3. När listan ser rätt ut, välj
   **Tools > TMOP: Build NPC Hair Catalog + Materials**.
4. Kontrollera Output Log och de nya katalograderna.
5. Starta om Play. Testa en manlig och en kvinnlig NPC med olika hårfärg.

Om menyvalen inte visas: **Tools > Execute Python Script** och välj
`Plugins/TMOPHairCatalogBuilder/Content/Python/TMOP_BuildHairCatalog.py`.
Det kör Apply. Preview kan nås från menyn (eller sätt `TMOP_ACTION='preview'`
via Python Console och `runpy.run_path`).

## Vad ändras?

- Lägger till saknade `Hair`-rader i **befintliga**
  `/Game/TMOP/Appearance/DT_TMOP_AppearanceAssets`, eller rättar Gender på
  befintliga hår-rader med exakt samma Skeletal Mesh-sökväg.
- Skapar `M_TMOP_Hair_Textured` med `HairTexture`, `HairColor`, `UseAlphaMask`
  och `HairRoughness`.
- Skapar/uppdaterar exakt dessa redan C++-refererade färginstanser under
  `/Game/TMOP/Characters/Appearance/Materials/Hair1986/`:
  `MI_TMOP_Hair_Blond`, `_Brown`, `_Dark`, `_Black`, `_Red`, `_Grey`, `_White`.
  C++-systemet sköter sedan färgvalet baserat på `HairColorCategory`,
  signalementsdata eller deterministisk fallback.
- Inga nya NPC-profiler skrivs; Groom ändras inte.
- Skannar nya hårmeshar igen om verktyget körs flera gånger. Samma mesh
  får inte dubbla rader.

**Obs: färginstanserna `MI_TMOP_Hair_*` används även av en del skägg i den
nuvarande C++-koden.** De får då också det nya texturerade materialet.
Kontrollera skäggens UV och utseende. Vill du inte påverka skäggen alls bör
vi i nästa steg separera materialmapparna i C++ innan en produktionskörning.

## Säkerhetskopior

Före ändring tar verktyget en `.uasset`-backup av hela DataTable och alla
befintliga Material Instances som ska ändras. Den validerar det föreslagna
JSON-innehållet på en kopia av datatabellen innan originalet skrivs över.

- Asset-backup: `/Game/TMOP/Appearance/_TMOP_HairCatalogBackups/`
- JSON-original, föreslagen JSON och körningsrapport:
  `TheMurderOfOlofPalme/Saved/TMOP_HairCatalog/`

Vid fel, läs `[TMOP Hair]` i Output Log och använd säkerhetskopiorna.

## Prestanda

Använder 1 Parent Material och ett fåtal Material Instances delade mellan
frisyrer. Varje NPC får inte en unik Material Instance i detta verktyg.
Unreal kan fortfarande skapa dynamiska materialinstanser för enskilda aktörer
när det befintliga Appearance-systemet tillämpar materialet.

## Begränsningar

- Körs i Unreal Editor; ej kompilerat eller runtime-testat i UE 5.8 här.
- Förutsätter att katalogen använder FTMOPAppearanceAssetRow från projektet.
- Texturens UV-layout måste passa hårmesharna. Olika UV-atlaser kan kräva
  olika `HairTexture`-override per frisyr i en senare version.
- En ny Texture2D kan inte uppfinnas utifrån ett material utan källtextur.
- Gamla klädesval och särskilda per-person material overrides prioriteras
  av befintlig C++-kod; verktyget försöker inte radera dem.

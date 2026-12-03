# -*- coding: utf-8 -*-
"""Conservative installer: patches TMOP C++ while preserving local changes.

Execute from project root after copying this package into that root:
    py install_headwear_cpp.py

Reads original files, verifies all patch anchors, then makes backups and writes.
No executable modules, extra Unreal plugins, or GitHub push are required.
"""
from pathlib import Path
import datetime, shutil, sys
ROOT = Path(__file__).resolve().parent
BASE = ROOT / 'Plugins/TMOPEngine/Source/TMOPEngine/Private/People'
NPC = BASE / 'TMOPCharacterAppearanceComponent.cpp'
PLAYER = BASE / 'TMOPPlayerAppearanceDirector.cpp'
RESOLVER = BASE / 'TMOPAppearanceResolver.cpp'
HELPER = BASE / 'TMOPHatFlatMorph.h'
MARK='TMOP_HEADWEAR_FIT_20261203'
HAT_MARK='TMOP_HAT_FLAT_V1'
HAT_INCLUDE='#include "People/TMOPHatFlatMorph.h"'

NPC_MORPH_ANCHOR = """    if (!bMetaHuman && !bHybridHeadActive)
        ConfigureHeadAccessoryFit(Agent);
    ApplyBodyRegionMask(Agent);"""
NPC_MORPH_NEW = """    if (!bMetaHuman && !bHybridHeadActive)
        ConfigureHeadAccessoryFit(Agent);

    // TMOP_HAT_FLAT_V1: after all appearance/body morphs. No per-frame work.
    if (!bMetaHuman && !bHybridHeadActive)
    {
        const bool bHatIsWorn =
            TMOPHatFlatMorph::IsWorn(Agent->HeadwearStaticMesh.Get()) ||
            TMOPHatFlatMorph::IsWorn(Agent->HeadwearMesh.Get());
        TMOPHatFlatMorph::Apply(Agent->HairMesh.Get(), bHatIsWorn);
    }
    ApplyBodyRegionMask(Agent);"""
PLAYER_MORPH_ANCHOR = """        UTMOPCharacterAppearanceComponent::ApplyMorphs(Part, Profile.AppearanceProfile, BodyBuild);
    }
    ApplyBodyRegionMask(Body);"""
PLAYER_MORPH_NEW = """        UTMOPCharacterAppearanceComponent::ApplyMorphs(Part, Profile.AppearanceProfile, BodyBuild);
    }

    // TMOP_HAT_FLAT_V1: flatten imported skeletal hair for a visible hat.
    if (!ResolvedAppearance.bUsesBespokeMetaHuman)
    {
        bool bHatIsWorn = TMOPHatFlatMorph::IsWorn(ManagedHeadwearComponent.Get());
        for (USkeletalMeshComponent* Part : ManagedPartComponents)
            if (IsValid(Part) && Part->GetFName() == TEXT("TMOP_Player_Headwear_Legacy"))
                bHatIsWorn |= TMOPHatFlatMorph::IsWorn(Part);
        for (USkeletalMeshComponent* Part : ManagedPartComponents)
            if (IsValid(Part) && Part->GetFName() == TEXT("TMOP_Player_Hair"))
                TMOPHatFlatMorph::Apply(Part, bHatIsWorn);
    }
    ApplyBodyRegionMask(Body);"""

def unique_replace(s,old,new,name):
    n=s.count(old)
    if n!=1: raise RuntimeError(f'{name}: expected one C++ anchor, found {n}: {old[:85]!r}')
    return s.replace(old,new,1)

def region(s,first,start_next):
    a=s.find(first)
    if a<0: raise RuntimeError('Could not locate current headwear method')
    b=s.find(start_next,a+len(first))
    if b<0: raise RuntimeError('Could not locate end of headwear method')
    return a,b,s[a:b]

def apply_npc(s):
    if MARK not in s:
        a,b,part=region(s,
            'bool UTMOPCharacterAppearanceComponent::ApplyHeadwear(',
            'void UTMOPCharacterAppearanceComponent::')
        # Whole source may contain a different next function return type;
        # if this succeeds, the selected method is isolated and safe to edit.
        part=unique_replace(part,
            '    Component->SetStaticMesh(Mesh);\n',
            '    // '+MARK+': clear previous hats\' material overrides before assigning a new hat.\n'
            '    Component->EmptyOverrideMaterials();\n    Component->SetStaticMesh(Mesh);\n',
            'NPC hat material reset')
        part=unique_replace(part,
            '    Component->SetVisibility(true, true);\n',
            '    Component->SetVisibility(true, true);\n'
            '    Component->SetHiddenInGame(false, false);\n',
            'NPC hat show')
        part=unique_replace(part,
            '    if (UMaterialInterface* Material = Part.Material.LoadSynchronous())\n'
            '        for (int32 Index = 0; Index < Component->GetNumMaterials(); ++Index)\n'
            '        {\n            UMaterialInstanceDynamic* Dynamic =',
            '    // Target only the requested fabric slots; preserve badges, linings and emblems.\n'
            '    const TArray<FName> HatSlotNames = Component->GetMaterialSlotNames();\n'
            '    if (UMaterialInterface* Material = Part.Material.LoadSynchronous())\n'
            '        for (int32 Index = 0; Index < Component->GetNumMaterials(); ++Index)\n'
            '        {\n'
            '            if (Part.SurfaceMaterialSlotNames.IsEmpty())\n'
            '            {\n                if (Index != 0) continue;\n            }\n'
            '            else if (!HatSlotNames.IsValidIndex(Index) ||\n'
            '                     !Part.SurfaceMaterialSlotNames.Contains(HatSlotNames[Index]))\n'
            '            {\n                continue;\n            }\n'
            '            UMaterialInstanceDynamic* Dynamic =',
            'NPC hat slots')
        s=s[:a]+part+s[b:]
    if HAT_MARK not in s:
        s=unique_replace(s,
            '#include "People/TMOPGroomSupport.h"',
            '#include "People/TMOPGroomSupport.h"\n'+HAT_INCLUDE,
            'NPC Hat_Flat include')
        s=unique_replace(s,NPC_MORPH_ANCHOR,NPC_MORPH_NEW,'NPC Hat_Flat apply')
    elif HAT_INCLUDE not in s:
        raise RuntimeError('Existing NPC Hat_Flat code lacks TMOPHatFlatMorph.h include')
    return s

def apply_player(s):
    if MARK not in s:
        a,b,part=region(s,
            'bool ATMOPPlayerAppearanceDirector::ApplyResolvedHeadwear(',
            'bool ATMOPPlayerAppearanceDirector::')
        part=unique_replace(part,
            '    Component->SetRelativeTransform(Part.AttachmentTransform * ResolvedAppearance.Face.HeadAccessoryFit.HeadwearOffset);\n',
            '    // '+MARK+': align an imported Blender hat whose mesh bounds remain at world origin.\n'
            '    FTransform HatTransform = Part.AttachmentTransform * ResolvedAppearance.Face.HeadAccessoryFit.HeadwearOffset;\n'
            '    const FVector HatBoundsOrigin = Mesh->GetBounds().Origin;\n'
            '    if (HatBoundsOrigin.Size() > 75.0f)\n'
            '        HatTransform.AddToTranslation(-HatTransform.TransformVector(HatBoundsOrigin));\n'
            '    Component->SetRelativeTransform(HatTransform);\n',
            'Player hat offset')
        part=unique_replace(part,
            '    Component->SetVisibility(true, true);\n',
            '    Component->SetVisibility(true, true);\n'
            '    Component->SetHiddenInGame(false, false);\n',
            'Player hat show')
        part=unique_replace(part,
            '    if (UMaterialInterface* Material = Part.Material.LoadSynchronous())\n'
            '        for (int32 Index = 0; Index < Component->GetNumMaterials(); ++Index)\n'
            '        {\n            // TMOP_APPEARANCE_V2_20261128: keep trims when choosing hat fabric.',
            '    // Honor named material slots; if unspecified recolour only slot zero.\n'
            '    const TArray<FName> HatSlotNames = Component->GetMaterialSlotNames();\n'
            '    if (UMaterialInterface* Material = Part.Material.LoadSynchronous())\n'
            '        for (int32 Index = 0; Index < Component->GetNumMaterials(); ++Index)\n'
            '        {\n'
            '            if (Part.SurfaceMaterialSlotNames.IsEmpty())\n'
            '            {\n                if (Index != 0) continue;\n            }\n'
            '            else if (!HatSlotNames.IsValidIndex(Index) ||\n'
            '                     !Part.SurfaceMaterialSlotNames.Contains(HatSlotNames[Index]))\n'
            '            {\n                continue;\n            }\n'
            '            // TMOP_APPEARANCE_V2_20261128: keep trims when choosing hat fabric.',
            'Player hat slots')
        # Remove the old conditional slot logic: the check above now applies
        # to *both* catalog and explicitly overridden materials.
        start=part.find('            if (Part.bMaterialExplicitlyOverridden)\n')
        stop=part.find('            UMaterialInstanceDynamic* Dynamic =',start)
        if start<0 or stop<0:raise RuntimeError('Player hat material loop structure changed')
        part=part[:start]+part[stop:]
        # Previously a colour-only override set PrimaryColor on slot 0;
        # keep this behavior for imported materials.
        s=s[:a]+part+s[b:]
    if HAT_MARK not in s:
        s=unique_replace(s,
            '#include "People/TMOPGroomSupport.h"',
            '#include "People/TMOPGroomSupport.h"\n'+HAT_INCLUDE,
            'Player Hat_Flat include')
        s=unique_replace(s,PLAYER_MORPH_ANCHOR,PLAYER_MORPH_NEW,'Player Hat_Flat apply')
    elif HAT_INCLUDE not in s:
        raise RuntimeError('Existing Player Hat_Flat code lacks TMOPHatFlatMorph.h include')
    return s

def apply_resolver(s):
    marker='TMOP_HEADWEAR_GENDER_REMAP_20261203'
    if marker in s:
        return s
    old="""    if (bHasExplicitOverride)
    {
        Result.CatalogId = Override.CatalogId;
        Result.Mesh = Override.MeshOverride;"""
    new="""    if (bHasExplicitOverride)
    {
        // TMOP_HEADWEAR_GENDER_REMAP_20261203: older person records can keep
        // their original hat IDs; use the sex-fitted Static Mesh if available.
        FName SelectedCatalogId = Override.CatalogId;
        if (PartType == ETMOPAppearancePartType::Headwear &&
            !SelectedCatalogId.IsNone() && IsValid(AssetCatalog))
        {
            struct FHatGenderPair { const TCHAR* Male; const TCHAR* Female; };
            const FHatGenderPair Variants[] = {
                { TEXT("CAP_DARKBLUE_01"), TEXT("CAP_DARKBLUE_FEMALE_01") },
                { TEXT("KNIT_CAP_BLACK_01"), TEXT("KNIT_CAP_BLACK_FEMALE_01") },
                { TEXT("KNIT_CAP_DARKBLUE_01"), TEXT("KNIT_CAP_DARKBLUE_FEMALE_01") },
                { TEXT("beanie1"), TEXT("KNIT_CAP_BLACK_FEMALE_01") },
                { TEXT("beanie2"), TEXT("BEANIE2_FEMALE_BLACK_01") },
                { TEXT("beret"), TEXT("BERET_FEMALE_BLACK_01") },
                { TEXT("BERET_RED_01"), TEXT("BERET_FEMALE_RED_01") },
                { TEXT("BERET_DARKBLUE_01"), TEXT("BERET_FEMALE_DARKBLUE_01") },
                { TEXT("FUR_HAT_DARKBROWN_01"), TEXT("FUR_HAT_DARKBROWN_FEMALE_01") },
                { TEXT("POLICE_HAT"), TEXT("POLICE_HAT_FEMALE") },
                { TEXT("ABAB_v\\u00E4ktare_basker"), TEXT("ABAB_VAKTARE_BASKER_FEMALE") },
                { TEXT("mossaoronlappar"), TEXT("MOSSA_ORONLAPPAR_FEMALE_BLACK_01") },
                { TEXT("MATCH_MOSSAORONLAPPAR_BROWN"), TEXT("MOSSA_ORONLAPPAR_FEMALE_BROWN_01") },
                { TEXT("toppluvatofs"), TEXT("TOPPLUVA_TOFS_FEMALE_BLACK_01") },
            };
            for (const FHatGenderPair& Pair : Variants)
            {
                const bool bFemaleToMale = Profile.Gender == ETMOPPersonGender::Male &&
                    SelectedCatalogId == FName(Pair.Female);
                const bool bMaleToFemale = Profile.Gender == ETMOPPersonGender::Female &&
                    SelectedCatalogId == FName(Pair.Male);
                if (!bFemaleToMale && !bMaleToFemale) continue;
                const FName AlternativeId(bMaleToFemale ? Pair.Female : Pair.Male);
                const FTMOPAppearanceAssetRow* Alternative =
                    AssetCatalog->FindRow<FTMOPAppearanceAssetRow>(
                        AlternativeId, TEXT("TMOP headwear gender counterpart"), false);
                if (Alternative && Alternative->PartType == ETMOPAppearancePartType::Headwear &&
                    !Alternative->StaticMesh.IsNull() &&
                    Alternative->StaticMesh.LoadSynchronous() != nullptr)
                {
                    Diagnostics.Add(FString::Printf(TEXT(
                        "Headwear gender-fitting: '%s' replaced with '%s'."),
                        *SelectedCatalogId.ToString(), *AlternativeId.ToString()));
                    SelectedCatalogId = AlternativeId;
                }
                break;
            }
        }
        Result.CatalogId = SelectedCatalogId;
        Result.Mesh = Override.MeshOverride;"""
    return unique_replace(s,old,new,'Gender-specific legacy headwear')

def read(path):
    buf=path.read_bytes();bom=buf.startswith(b'\xef\xbb\xbf')
    text=buf.decode('utf-8-sig');eol='\r\n' if '\r\n' in text else '\n'
    return text.replace('\r\n','\n'),bom,eol

def main():
    if not NPC.is_file() or not PLAYER.is_file() or not RESOLVER.is_file() or not HELPER.is_file():
        raise RuntimeError('Packa upp ZIP direkt i projektmappen där TheMurderOfOlofPalme.uproject ligger.')
    plans=[]
    for path,fn in [(NPC,apply_npc),(PLAYER,apply_player),(RESOLVER,apply_resolver)]:
        original,bom,eol=read(path)
        updated=fn(original)
        if 'SnapToTargetNOtIncludingScale' in updated:
            # Fix the previously reported typo if it is *in this file*.
            updated=updated.replace('SnapToTargetNOtIncludingScale','SnapToTargetNotIncludingScale')
        plans.append((path,original,updated,bom,eol))
    updates=[x for x in plans if x[1]!=x[2]]
    if not updates:
        print('Headwear C++-fix already installed. No modifications required.');return
    backup=ROOT/'Saved'/('TMOP_HeadwearCpp_Backup_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
    backup.mkdir(parents=True,exist_ok=True)
    for path,old,new,bom,eol in updates:
        shutil.copy2(path,backup/path.name)
    for path,old,new,bom,eol in updates:
        data=new.replace('\n',eol).encode('utf-8')
        path.write_bytes((b'\xef\xbb\xbf' if bom else b'')+data)
        print('UPDATED',path.relative_to(ROOT))
    print('BACKUP',backup.relative_to(ROOT))
    print('Build TMOPEngine in Visual Studio / Unreal Engine 5.8.')

if __name__=='__main__':
    try: main()
    except Exception as exc:
        print('STOP: source not touched:',exc)
        sys.exit(1)

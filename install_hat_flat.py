# -*- coding: utf-8 -*-
"""One-click, conservative source patch for TMOP Unreal Engine 5.8.

Run from the project root (or simply run this file after extracting its ZIP
into the project root): py install_hat_flat.py

Does NOT alter DataTables, art assets, saved games, or UE project settings.
"""

from pathlib import Path
from datetime import datetime
import shutil
import sys

ROOT = Path(__file__).resolve().parent
P = ROOT / "Plugins/TMOPEngine/Source/TMOPEngine/Private/People"
NPC = P / "TMOPCharacterAppearanceComponent.cpp"
PLAYER = P / "TMOPPlayerAppearanceDirector.cpp"
HELPER = P / "TMOPHatFlatMorph.h"
INCLUDE = '#include "People/TMOPHatFlatMorph.h"'

NPC_ANCHOR = """    if (!bMetaHuman && !bHybridHeadActive)
        ConfigureHeadAccessoryFit(Agent);
    ApplyBodyRegionMask(Agent);"""
NPC_INSERT = """    if (!bMetaHuman && !bHybridHeadActive)
        ConfigureHeadAccessoryFit(Agent);

    // TMOP_HAT_FLAT_V1: the hair mesh morph is applied AFTER all body and face
    // morphs, so normal appearance updates cannot erase it.
    if (!bMetaHuman && !bHybridHeadActive)
    {
        const bool bHatIsWorn =
            TMOPHatFlatMorph::IsWorn(Agent->HeadwearStaticMesh.Get()) ||
            TMOPHatFlatMorph::IsWorn(Agent->HeadwearMesh.Get());
        TMOPHatFlatMorph::Apply(Agent->HairMesh.Get(), bHatIsWorn);
    }
    ApplyBodyRegionMask(Agent);"""

PLAYER_ANCHOR = """        UTMOPCharacterAppearanceComponent::ApplyMorphs(Part, Profile.AppearanceProfile, BodyBuild);
    }
    ApplyBodyRegionMask(Body);"""
PLAYER_INSERT = """        UTMOPCharacterAppearanceComponent::ApplyMorphs(Part, Profile.AppearanceProfile, BodyBuild);
    }

    // TMOP_HAT_FLAT_V1: all actual visible headwear (Static Mesh or legacy
    // Skeletal Mesh) flattens any imported skeletal hair with a Hat_Flat morph.
    // Groom hair is deliberately unaffected.
    if (!ResolvedAppearance.bUsesBespokeMetaHuman)
    {
        bool bHatIsWorn = TMOPHatFlatMorph::IsWorn(ManagedHeadwearComponent.Get());
        for (USkeletalMeshComponent* Part : ManagedPartComponents)
        {
            if (IsValid(Part) &&
                Part->GetFName() == TEXT("TMOP_Player_Headwear_Legacy"))
                bHatIsWorn |= TMOPHatFlatMorph::IsWorn(Part);
        }
        for (USkeletalMeshComponent* Part : ManagedPartComponents)
        {
            if (IsValid(Part) && Part->GetFName() == TEXT("TMOP_Player_Hair"))
                TMOPHatFlatMorph::Apply(Part, bHatIsWorn);
        }
    }
    ApplyBodyRegionMask(Body);"""

def read_file(p):
    raw=p.read_bytes()
    bom=raw.startswith(b'\xef\xbb\xbf')
    source=raw.decode('utf-8-sig')
    eol='\r\n' if '\r\n' in source else '\n'
    normalized=source.replace('\r\n','\n')
    return normalized,bom,eol

def patch(text, anchor, code, name):
    if 'TMOP_HAT_FLAT_V1' in text:
        if INCLUDE not in text: raise RuntimeError(f'{name} has Hat_Flat logic but is missing the header include.')
        return text,False
    if text.count(anchor)!=1:
        raise RuntimeError(f'{name}: expected exact insertion point once, found {text.count(anchor)}. No files updated.')
    if text.count('#include "People/TMOPGroomSupport.h"')!=1:
        raise RuntimeError(f'{name}: cannot find single GroomSupport include. No files updated.')
    text=text.replace('#include "People/TMOPGroomSupport.h"',
                      '#include "People/TMOPGroomSupport.h"\n'+INCLUDE,1)
    text=text.replace(anchor,code,1)
    return text,True

def main():
    if not NPC.is_file() or not PLAYER.is_file() or not HELPER.is_file():
        raise RuntimeError('Copy the ZIP contents into the Unreal project root, alongside TheMurderOfOlofPalme.uproject, then run again. Missing TMOPEngine files.')
    plans=[]
    for path,anchor,code in [(NPC,NPC_ANCHOR,NPC_INSERT),(PLAYER,PLAYER_ANCHOR,PLAYER_INSERT)]:
        original,bom,eol=read_file(path)
        updated,change=patch(original,anchor,code,path.name)
        plans.append((path,updated,change,bom,eol))
    to_update=[p for p in plans if p[2]]
    if not to_update:
        print('Hat_Flat is already installed in both files; nothing changed.')
        return
    backup=ROOT/'Saved'/('TMOP_HatFlat_Backup_'+datetime.now().strftime('%Y%m%d_%H%M%S'))
    backup.mkdir(parents=True,exist_ok=True)
    for path,updated,change,bom,eol in to_update:
        shutil.copy2(path,backup/path.name)
    for path,updated,change,bom,eol in to_update:
        b=updated.replace('\n',eol).encode('utf-8')
        if bom: b=b'\xef\xbb\xbf'+b
        path.write_bytes(b)
        print('UPDATED',path.relative_to(ROOT))
    print('BACKUPS',backup.relative_to(ROOT))
    print('Now close Unreal and compile TMOPEngine in Visual Studio.')

if __name__=='__main__':
    try: main()
    except Exception as exc:
        print('STOPPED WITHOUT PARTIAL INSTALL:',exc)
        sys.exit(1)

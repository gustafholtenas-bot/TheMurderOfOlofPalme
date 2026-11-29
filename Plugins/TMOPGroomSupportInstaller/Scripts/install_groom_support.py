#!/usr/bin/env python3
"""Apply Groom hair support to a local TheMurderOfOlofPalme project.
Safe: validates every replacement before changing any file, creates backups, and
never touches .uasset data tables. Run with Python 3 on a project copy.
"""
from pathlib import Path
from datetime import datetime
import argparse, json, sys, shutil

HELPER = r'''#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "Materials/MaterialInterface.h"
#include "People/TMOPAppearanceAssetTypes.h"

// Same runtime hair selection for historical agents and local player pawns.
namespace FTMOPGroomSupport
{
inline UGroomComponent* Find(AActor* Owner)
{
    if (!IsValid(Owner)) return nullptr;
    TArray<UGroomComponent*> Components;
    Owner->GetComponents<UGroomComponent>(Components);
    for (UGroomComponent* C : Components)
        if (IsValid(C) && C->GetFName() == TEXT("TMOP_AppearanceGroom")) return C;
    for (UGroomComponent* C : Components)
        if (IsValid(C) && C->GetFName() == TEXT("Groom")) return C;
    return nullptr;
}

inline void Clear(AActor* Owner)
{
    if (UGroomComponent* C = Find(Owner))
    {
        C->SetVisibility(false);
        C->SetHiddenInGame(true);
        C->SetBindingAsset(nullptr);
        C->SetGroomAsset(nullptr);
    }
}

inline bool Apply(AActor* Owner, USkeletalMeshComponent* Body,
    const FTMOPResolvedAppearancePart& Hair)
{
    if (!IsValid(Owner) || !IsValid(Body)) return false;
    if (Hair.bIntentionallyEmpty || Hair.Groom.IsNull())
    {
        Clear(Owner);
        return true;
    }
    UGroomAsset* Asset = Hair.Groom.LoadSynchronous();
    if (!IsValid(Asset))
    {
        Clear(Owner);
        UE_LOG(LogTemp, Warning, TEXT("TMOP Groom: Missing Groom asset on '%s'"), *Owner->GetName());
        return false;
    }
    UGroomBindingAsset* Binding = Hair.GroomBinding.LoadSynchronous();
    if (!Hair.GroomBinding.IsNull() && !IsValid(Binding))
    {
        Clear(Owner);
        UE_LOG(LogTemp, Warning, TEXT("TMOP Groom: Missing binding on '%s'"), *Owner->GetName());
        return false;
    }

    UGroomComponent* C = Find(Owner);
    if (!IsValid(C))
    {
        C = NewObject<UGroomComponent>(Owner, TEXT("TMOP_AppearanceGroom"));
        Owner->AddInstanceComponent(C);
        C->SetupAttachment(Body);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->RegisterComponent();
    }
    // Binding: mesh-root attachment, deformation from the saved Binding.
    // No binding: rigid attachment to the animated head bone if present.
    FName Socket = NAME_None;
    if (!IsValid(Binding))
    {
        Socket = Hair.AttachmentSocket;
        if (Socket.IsNone() || !Body->DoesSocketExist(Socket))
            Socket = Body->DoesSocketExist(TEXT("head")) ? FName(TEXT("head")) : NAME_None;
    }
    C->AttachToComponent(Body,
        FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
    C->SetRelativeTransform(Hair.AttachmentTransform);
    C->SetGroomAsset(Asset, Binding, false);
    if (UMaterialInterface* Material = Hair.Material.LoadSynchronous())
        C->SetMaterial(0, Material);
    C->SetVisibility(true);
    C->SetHiddenInGame(false);
    return true;
}
} // namespace FTMOPGroomSupport
'''

BASE = Path('Plugins/TMOPEngine/Source/TMOPEngine')
steps = {}
def mod(path, old, new, count=1):
    steps.setdefault(str(BASE / path), []).append((old,new,count))

def patch_definitions():
    p='Public/People/TMOPAppearanceAssetTypes.h'
    mod(p, 'class USkeletalMesh;\n', 'class USkeletalMesh;\nclass UGroomAsset;\nclass UGroomBindingAsset;\n')
    mod(p, '    /** Socket geometry for hats, glasses and facial hair. Hair uses Mesh instead.', '''    /** Optional strand Groom for the Hair part. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Groom")
    TSoftObjectPtr<UGroomAsset> Groom;

    /** Optional prebuilt Groom binding for the mannequin body. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Groom")
    TSoftObjectPtr<UGroomBindingAsset> GroomBinding;

    /** Socket geometry for hats, glasses and facial hair. Hair uses Mesh instead.''')
    mod(p, '''    TSoftObjectPtr<USkeletalMesh> Mesh;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    TSoftObjectPtr<UStaticMesh> StaticMesh;''', '''    TSoftObjectPtr<USkeletalMesh> Mesh;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    TSoftObjectPtr<UGroomAsset> Groom;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    TSoftObjectPtr<UGroomBindingAsset> GroomBinding;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    TSoftObjectPtr<UStaticMesh> StaticMesh;''')
    p='Public/People/TMOPPersonProfileTypes.h'
    mod(p,'class USkeletalMesh;\n','class USkeletalMesh;\nclass UGroomAsset;\nclass UGroomBindingAsset;\n')
    mod(p,'    /** Direct static-mesh override for rigid headwear attached to a socket. */','''    /** Optional direct Groom override for this person (Hair slot only). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Person|Visual Appearance")
    TSoftObjectPtr<UGroomAsset> GroomOverride;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Person|Visual Appearance")
    TSoftObjectPtr<UGroomBindingAsset> GroomBindingOverride;

    /** Direct static-mesh override for rigid headwear attached to a socket. */''')
    p='Private/People/TMOPAppearanceResolver.cpp'
    mod(p,'? !Asset.Mesh.IsNull()\n        :','? (!Asset.Mesh.IsNull() || !Asset.Groom.IsNull())\n        :')
    mod(p,'    Out.Mesh = Asset.Mesh;\n','    Out.Mesh = Asset.Mesh;\n    Out.Groom = Asset.Groom;\n    Out.GroomBinding = Asset.GroomBinding;\n')
    mod(p,'!Override.MeshOverride.IsNull() || !Override.StaticMeshOverride.IsNull();','!Override.MeshOverride.IsNull() || !Override.StaticMeshOverride.IsNull() ||\n        !Override.GroomOverride.IsNull();',2)
    mod(p,'        Result.Mesh = Override.MeshOverride;\n','        Result.Mesh = Override.MeshOverride;\n        Result.Groom = Override.GroomOverride;\n        Result.GroomBinding = Override.GroomBindingOverride;\n')
    mod(p,'    const bool bNeedsCatalogLookup = Result.Mesh.IsNull() &&\n        Result.StaticMesh.IsNull();','    const bool bNeedsCatalogLookup = Result.Mesh.IsNull() &&\n        Result.StaticMesh.IsNull() && Result.Groom.IsNull();')
    mod(p,'    if (Result.CatalogId.IsNone() && Result.Mesh.IsNull() &&\n        Result.StaticMesh.IsNull())','    if (Result.CatalogId.IsNone() && Result.Mesh.IsNull() &&\n        Result.StaticMesh.IsNull() && Result.Groom.IsNull())')
    p='Private/People/TMOPPlayerAppearanceEditing.cpp'
    mod(p,'        if (bSocket && Row->StaticMesh.LoadSynchronous()) { Out.AddUnique(Row->CatalogId); continue; }','''        if (bSocket && Row->StaticMesh.LoadSynchronous()) { Out.AddUnique(Row->CatalogId); continue; }
        if (Type == ETMOPAppearancePartType::Hair && !Row->Groom.IsNull())
        { Out.AddUnique(Row->CatalogId); continue; }''')
    p='Private/UI/TMOPPlayerAppearancePanel.cpp'
    mod(p,'!Part.MeshOverride.IsNull() || !Part.StaticMeshOverride.IsNull() ||','!Part.MeshOverride.IsNull() || !Part.StaticMeshOverride.IsNull() || !Part.GroomOverride.IsNull() ||')
    p='Private/People/TMOPCharacterAppearanceComponent.cpp'
    mod(p,'#include "People/TMOPCharacterAppearanceComponent.h"','#include "People/TMOPCharacterAppearanceComponent.h"\n#include "People/TMOPGroomSupport.h"')
    mod(p,'        ApplySkeletalHair(Agent, ResolvedAppearance.Hair);','''        if (!ResolvedAppearance.Hair.Groom.IsNull())
        {
            Agent->HairMesh->SetSkeletalMesh(nullptr);
            Agent->HairMesh->SetVisibility(false, true);
            FTMOPGroomSupport::Apply(Agent, Agent->BodyMesh, ResolvedAppearance.Hair);
        }
        else
        {
            FTMOPGroomSupport::Clear(Agent);
            ApplySkeletalHair(Agent, ResolvedAppearance.Hair);
        }''')
    mod(p,'        if (Part.bIntentionallyEmpty || !Choice.MaterialOverride.IsNull()) return;','''        if (Part.bIntentionallyEmpty || !Choice.MaterialOverride.IsNull() ||
            !Part.Groom.IsNull()) return;''')
    p='Private/People/TMOPPlayerAppearanceDirector.cpp'
    mod(p,'#include "People/TMOPPlayerAppearanceDirector.h"','#include "People/TMOPPlayerAppearanceDirector.h"\n#include "People/TMOPGroomSupport.h"')
    mod(p,'        bSuccess &= ApplyResolvedPart(Character, Body, TEXT("TMOP_Player_Hair"),\n            ResolvedAppearance.Hair);','''        bSuccess &= ApplyResolvedPart(Character, Body, TEXT("TMOP_Player_Hair"),
            ResolvedAppearance.Hair);
        bSuccess &= FTMOPGroomSupport::Apply(Character, Body, ResolvedAppearance.Hair);''')
    mod(p,'    ChooseMaterial(ResolvedAppearance.Hair, Profile.AppearanceProfile.Hair, HairKey);','''    if (ResolvedAppearance.Hair.Groom.IsNull())
        ChooseMaterial(ResolvedAppearance.Hair, Profile.AppearanceProfile.Hair, HairKey);''')
    mod(p,'void ATMOPPlayerAppearanceDirector::ClearPlayerAppearance()\n{','void ATMOPPlayerAppearanceDirector::ClearPlayerAppearance()\n{\n    FTMOPGroomSupport::Clear(ResolveTargetCharacter());')
    p='TMOPEngine.Build.cs'
    mod(p,'"AudioMixer", "EngineSettings"','"AudioMixer", "EngineSettings", "HairStrandsCore"')
    # HairStrands plugin dependency managed by the existing TMOPEngine plugin.
    steps['Plugins/TMOPEngine/TMOPEngine.uplugin'] = [('  "Modules": [','  "Plugins": [\n    { "Name": "HairStrands", "Enabled": true }\n  ],\n  "Modules": [',1)]


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('project', help='Path to Unreal project ROOT (folder containing Plugins/TMOPEngine)')
    parser.add_argument('--dry-run',action='store_true',help='Only check whether files match')
    a=parser.parse_args()
    root=Path(a.project).expanduser().resolve()
    patch_definitions()
    planned={}
    errors=[]
    for rel, substitutions in steps.items():
        file=root/rel
        if not file.is_file():
            errors.append(f'MISSING: {rel}');continue
        original=file.read_text(encoding='utf-8-sig')
        content=original
        for old,new,count in substitutions:
            actual=content.count(old)
            if actual!=count:
                errors.append(f'MISMATCH in {rel}: expected {count} matches, found {actual} for {old[:85]!r}')
                break
            content=content.replace(old,new,count)
        else:
            planned[file]=(original,content)
    if errors:
        print('NOTHING CHANGED. The local project differs from the reviewed GitHub version:')
        for e in errors: print(' -',e)
        return 1
    print(f'Validated {len(planned)} existing files.')
    if a.dry_run: print('DRY RUN OK. No changes made.');return 0
    backup=root/'TMOP_GroomBackups'/datetime.now().strftime('%Y%m%d_%H%M%S')
    for file,(before,after) in planned.items():
        target=backup/file.relative_to(root)
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(file,target)
    helper_path=root/BASE/'Private/People/TMOPGroomSupport.h'
    if helper_path.exists():
        target=backup/helper_path.relative_to(root)
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(helper_path,target)
    for file,(_,after) in planned.items():file.write_text(after,encoding='utf-8')
    helper_path.parent.mkdir(parents=True,exist_ok=True)
    helper_path.write_text(HELPER,encoding='utf-8')
    print(f'PATCHED {len(planned)} files + shared Groom helper.')
    print('Backup:', backup)
    print('IMPORTANT: Rebuild C++ in UE5.8. Groom assets and bindings must be assigned to hair rows in DT_TMOP_AppearanceAssets.')
    print('No .uasset or DataTable assets were modified.')
    return 0

if __name__=='__main__':sys.exit(main())

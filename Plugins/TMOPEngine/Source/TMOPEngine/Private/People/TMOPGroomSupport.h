#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "GroomAssetPhysics.h"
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

// The player director creates this part before applying catalogue Groom.
// Do not rely on possession: that can happen after the appearance is applied.
inline bool IsPlayerAppearance(const AActor* Owner)
{
    if (!IsValid(Owner)) return false;
    TArray<USkeletalMeshComponent*> Parts;
    Owner->GetComponents<USkeletalMeshComponent>(Parts);
    for (const USkeletalMeshComponent* Part : Parts)
        if (IsValid(Part) && Part->GetFName() == TEXT("TMOP_Player_Hair"))
            return true;
    return false;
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

    const bool bPlayerGroom = IsPlayerAppearance(Owner);
    UGroomComponent* C = Find(Owner);
    // The preview recognises this tag for catalogue and legacy player hair.
    // Add it to existing components too, not only newly created ones.
    if (bPlayerGroom && IsValid(C))
        C->ComponentTags.AddUnique(FName(TEXT("TMOP_Player_Groom")));
    if (!IsValid(C))
    {
        C = NewObject<UGroomComponent>(Owner, TEXT("TMOP_AppearanceGroom"));
        Owner->AddInstanceComponent(C);
        C->SetupAttachment(Body);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        // Let the animated body update before the Groom component.
        C->AddTickPrerequisiteComponent(Body);
        C->RegisterComponent();
    }
    if (bPlayerGroom)
        C->ComponentTags.AddUnique(FName(TEXT("TMOP_Player_Groom")));
    // Binding: mesh-root attachment, deformation from the saved Binding.
    // No binding: rigid attachment to the animated head bone if present.
    FName Socket = NAME_None;
    if (!IsValid(Binding))
    {
        Socket = Hair.AttachmentSocket;
        if (Socket.IsNone() || !Body->DoesSocketExist(Socket))
            Socket = Body->DoesSocketExist(TEXT("head")) ? FName(TEXT("head")) : NAME_None;
    }
    // Preserve the original working socket/transform behaviour. In particular,
    // do NOT separately rewrite Groom->AttachmentName: it is not LocalBone.
    // Reattaching each appearance refresh can disturb the simulated strands.
    if (C->GetAttachParent() != Body || C->GetAttachSocketName() != Socket)
        C->AttachToComponent(Body,
            FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
    if (!C->GetRelativeTransform().Equals(Hair.AttachmentTransform))
        C->SetRelativeTransform(Hair.AttachmentTransform);

    const bool bAssetChanged = (C->GroomAsset != Asset || C->BindingAsset != Binding);
    bool bSimulationNeedsEnable = false;
    if (bPlayerGroom)
    {
        // These are the settings verified to work when changed manually via F8.
        // Set once when necessary, not every tick, and do not change wind/forces.
        auto& Physics = C->SimulationSettings;
        bSimulationNeedsEnable =
            !Physics.bOverrideSettings ||
            !Physics.SolverSettings.bEnableSimulation ||
            !Physics.SimulationSetup.bLocalSimulation ||
            Physics.SimulationSetup.LocalBone != TEXT("head");

        Physics.bOverrideSettings = true;
        Physics.SimulationSetup.bLocalSimulation = true;
        Physics.SimulationSetup.LocalBone = TEXT("head");
        Physics.SimulationSetup.bResetSimulation = false;
        Physics.SolverSettings.bEnableSimulation = true;
    }

    // Reassigning Groom on every appearance refresh may restart its Niagara
    // simulation and produce visible lag. Only reassign on real asset changes.
    if (bAssetChanged)
        C->SetGroomAsset(Asset, Binding, bPlayerGroom);
    if (bPlayerGroom && (bAssetChanged || bSimulationNeedsEnable))
        C->SetEnableSimulation(true);

    if (UMaterialInterface* Material = Hair.Material.LoadSynchronous())
        C->SetMaterial(0, Material);
    C->SetVisibility(true);
    C->SetHiddenInGame(false);
    return true;
}
} // namespace FTMOPGroomSupport

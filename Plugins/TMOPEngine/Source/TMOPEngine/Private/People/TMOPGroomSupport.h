#pragma once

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

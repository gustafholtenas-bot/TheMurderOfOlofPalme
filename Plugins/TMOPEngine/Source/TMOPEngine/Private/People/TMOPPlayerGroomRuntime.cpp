#include "People/TMOPPlayerGroomRuntime.h"
#include "People/TMOPPlayerGroomSettings.h"
#include "People/TMOPAppearanceAssetTypes.h"
#include "People/TMOPPersonProfileTypes.h"
#include "GroomComponent.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"

namespace
{
    static const FName PlayerGroomName(TEXT("TMOP_Player_Groom"));

    UGroomComponent* FindPlayerGroom(ACharacter* Player)
    {
        if (!IsValid(Player)) return nullptr;
        TArray<UGroomComponent*> Components;
        Player->GetComponents<UGroomComponent>(Components);
        for (UGroomComponent* Component : Components)
            if (IsValid(Component) && Component->GetFName() == PlayerGroomName)
                return Component;
        return nullptr;
    }

    FLinearColor ResolveHairColor(const ETMOPHairColor Color)
    {
        // Maps the saved player's enum onto natural strand colours.
        // The material needs the HairColor vector parameter to respond.
        const UEnum* Enum = StaticEnum<ETMOPHairColor>();
        const FString Name = Enum
            ? Enum->GetNameStringByValue(static_cast<int64>(Color)).ToLower()
            : FString();
        if (Name.Contains(TEXT("white"))) return FLinearColor(0.79f, 0.76f, 0.67f, 1.0f);
        if (Name.Contains(TEXT("grey")) || Name.Contains(TEXT("gray"))) return FLinearColor(0.36f, 0.35f, 0.34f, 1.0f);
        if (Name.Contains(TEXT("red")) || Name.Contains(TEXT("ginger"))) return FLinearColor(0.39f, 0.10f, 0.045f, 1.0f);
        if (Name.Contains(TEXT("blond")))
        {
            if (Name.Contains(TEXT("dark"))) return FLinearColor(0.37f, 0.25f, 0.125f, 1.0f);
            return FLinearColor(0.66f, 0.49f, 0.24f, 1.0f);
        }
        if (Name.Contains(TEXT("brown")))
        {
            if (Name.Contains(TEXT("dark"))) return FLinearColor(0.09f, 0.045f, 0.027f, 1.0f);
            return FLinearColor(0.23f, 0.12f, 0.062f, 1.0f);
        }
        if (Name.Contains(TEXT("black")) || Name.Contains(TEXT("dark")))
            return FLinearColor(0.035f, 0.026f, 0.023f, 1.0f);
        return FLinearColor(0.21f, 0.115f, 0.065f, 1.0f);
    }
}

void FTMOPPlayerGroomRuntime::Clear(ACharacter* Player)
{
    if (UGroomComponent* Existing = FindPlayerGroom(Player))
    {
        Existing->SetVisibility(false);
        Existing->DestroyComponent();
    }
}

bool FTMOPPlayerGroomRuntime::Apply(
    ACharacter* Player, USkeletalMeshComponent* Body,
    const FTMOPPersonProfileRow& Profile,
    const FTMOPResolvedAppearance& Resolved,
    const int32 LocalPlayerIndex)
{
    // Catalogue Groom is exclusively managed by FTMOPGroomSupport, which
    // creates TMOP_AppearanceGroom. The director may call this method twice;
    // both calls must be harmless and must not create TMOP_Player_Groom.
    if (!Resolved.Hair.Groom.IsNull())
    {
        Clear(Player); // clear any stale legacy groom component
        return false;
    }

    const UTMOPPlayerGroomSettings* Settings = GetDefault<UTMOPPlayerGroomSettings>();
    if (!IsValid(Player) || !IsValid(Body) || !Settings ||
        !Settings->bEnablePlayerGroom ||
        (Settings->bOnlyPlayerOne && LocalPlayerIndex != 0) ||
        Resolved.Hair.bIntentionallyEmpty)
    {
        Clear(Player);
        return false;
    }

    TSoftObjectPtr<UGroomAsset> SelectedGroom;
    TSoftObjectPtr<UGroomBindingAsset> SelectedBinding;
    TSoftObjectPtr<UMaterialInterface> SelectedMaterial = Settings->DefaultGroomMaterial;
    FTransform RigidOffset = Settings->DefaultRigidHeadOffset;

    bool bNamedStyleMatched = false;
    for (const FTMOPPlayerGroomStyle& Style : Settings->StyleOverrides)
    {
        if (Style.HairCatalogId.IsNone() || Style.HairCatalogId != Resolved.Hair.CatalogId)
            continue;
        if (Style.Gender != ETMOPPersonGender::Unknown && Style.Gender != Profile.Gender)
            continue;
        bNamedStyleMatched = true;
        SelectedGroom = Style.Groom;
        SelectedBinding = Style.Binding;
        if (!Style.MaterialOverride.IsNull()) SelectedMaterial = Style.MaterialOverride;
        RigidOffset = Style.RigidHeadOffset;
        break;
    }
    if (!bNamedStyleMatched && Settings->bUseGenderDefaultForUnmatchedStyles)
    {
        if (Profile.Gender == ETMOPPersonGender::Male)
        {
            SelectedGroom = Settings->MaleGroom;
            SelectedBinding = Settings->MaleBinding;
        }
        else if (Profile.Gender == ETMOPPersonGender::Female)
        {
            SelectedGroom = Settings->FemaleGroom;
            SelectedBinding = Settings->FemaleBinding;
        }
    }
    if (SelectedGroom.IsNull())
    {
        Clear(Player);
        return false;
    }

    UGroomAsset* GroomAsset = SelectedGroom.LoadSynchronous();
    if (!IsValid(GroomAsset))
    {
        UE_LOG(LogTemp, Warning, TEXT("TMOP Player Groom: could not load '%s' — retaining skeletal hair."),
            *SelectedGroom.ToSoftObjectPath().ToString());
        Clear(Player);
        return false;
    }

    // A missing or incompatible binding must be corrected in the editor; rigid
    // attachment is the documented fallback when no binding is deliberately set.
    UGroomBindingAsset* Binding = nullptr;
    if (!SelectedBinding.IsNull())
    {
        Binding = SelectedBinding.LoadSynchronous();
        if (!IsValid(Binding))
        {
            UE_LOG(LogTemp, Warning, TEXT("TMOP Player Groom: binding '%s' failed to load; keeping skeletal hair."),
                *SelectedBinding.ToSoftObjectPath().ToString());
            Clear(Player);
            return false;
        }
    }

    UGroomComponent* Groom = FindPlayerGroom(Player);
    if (!IsValid(Groom))
    {
        Groom = NewObject<UGroomComponent>(Player, PlayerGroomName);
        if (!Groom) return false;
        Player->AddInstanceComponent(Groom);
        Groom->SetupAttachment(Body);
        Groom->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Groom->SetGenerateOverlapEvents(false);
        Groom->SetCastShadow(true);
        Groom->RegisterComponent();
    }
    const FName Socket = Binding ? NAME_None : Settings->RigidHeadBone;
    if (!Socket.IsNone() && !Body->DoesSocketExist(Socket))
    {
        UE_LOG(LogTemp, Warning, TEXT("TMOP Player Groom: socket '%s' missing on '%s' — retaining skeletal hair."),
            *Socket.ToString(), *Body->GetName());
        Clear(Player);
        return false;
    }

    Groom->AttachToComponent(Body,
        FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
    Groom->SetRelativeTransform(Binding ? FTransform::Identity : RigidOffset);
    Groom->EmptyOverrideMaterials();
    // TMOP UE 5.8: refresh simulation data when a player selects a Groom.
    Groom->SetGroomAsset(GroomAsset, Binding, true);
    Groom->SetEnableSimulation(true);
    Groom->UpdateHairSimulation();
    Groom->SetOwnerNoSee(Body->bOwnerNoSee);
    Groom->SetOnlyOwnerSee(Body->bOnlyOwnerSee);
    Groom->SetHiddenInGame(false);
    Groom->SetVisibility(true);

    UMaterialInterface* Material = SelectedMaterial.LoadSynchronous();
    const FLinearColor HairColor = ResolveHairColor(Profile.HairColorCategory);
    for (int32 Index = 0; Index < Groom->GetNumMaterials(); ++Index)
    {
        UMaterialInterface* Parent = Material ? Material : Groom->GetMaterial(Index);
        if (!IsValid(Parent)) continue;
        UMaterialInstanceDynamic* MID = Groom->CreateDynamicMaterialInstance(Index, Parent);
        if (MID && Settings->bApplyProfileHairColor && !Settings->ColorParameterName.IsNone())
            MID->SetVectorParameterValue(Settings->ColorParameterName, HairColor);
    }

    UE_LOG(LogTemp, Log, TEXT("TMOP Player Groom: player %d uses '%s' (%s)."),
        LocalPlayerIndex + 1, *GroomAsset->GetName(), Binding ? TEXT("skinned binding") : TEXT("rigid head"));
    return true;
}

#pragma once

// TMOP: Shared Hat_Flat skeletal hair morph, for NPCs and local players.
// A hat must have a visible mesh; hidden/empty fallback rows do not flatten hair.
// No per-frame work: called when appearance is (re)applied.

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace TMOPHatFlatMorph
{
    inline bool IsWorn(const UStaticMeshComponent* Hat)
    {
        return IsValid(Hat) && Hat->GetStaticMesh() != nullptr &&
            Hat->IsVisible() && !Hat->bHiddenInGame;
    }

    inline bool IsWorn(const USkeletalMeshComponent* Hat)
    {
        return IsValid(Hat) && Hat->GetSkeletalMeshAsset() != nullptr &&
            Hat->IsVisible() && !Hat->bHiddenInGame;
    }

    inline void Apply(USkeletalMeshComponent* Hair, const bool bHatIsWorn)
    {
        if (!IsValid(Hair)) return;
        USkeletalMesh* HairAsset = Hair->GetSkeletalMeshAsset();
        if (!IsValid(HairAsset)) return; // Groom hair has no Skeletal Mesh morph.

        // Unimported/missing shape keys must not add unsupported morph curves.
        static const FName HatFlatName(TEXT("Hat_Flat"));
        if (HairAsset->FindMorphTarget(HatFlatName) == nullptr) return;

        // The zero value removes the old morph when a hat is removed.
        // Set AFTER generic body/appearance morphs that may clear morph weights.
        Hair->SetMorphTarget(HatFlatName, bHatIsWorn ? 1.0f : 0.0f);
    }
}

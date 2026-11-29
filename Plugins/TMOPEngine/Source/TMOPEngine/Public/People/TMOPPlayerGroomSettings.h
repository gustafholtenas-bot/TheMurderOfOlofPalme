#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "People/TMOPPersonProfileTypes.h"
#include "TMOPPlayerGroomSettings.generated.h"

class UGroomAsset;
class UGroomBindingAsset;
class UMaterialInterface;

/** Optional Groom for a particular hair entry in DT_TMOP_AppearanceAssets. */
USTRUCT(BlueprintType)
struct TMOPENGINE_API FTMOPPlayerGroomStyle
{
    GENERATED_BODY()

    /** The Hair catalog ID from the player's normal appearance menu. */
    UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Groom")
    FName HairCatalogId = NAME_None;

    /** Unknown matches both; Male / Female match their respective player. */
    UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Groom")
    ETMOPPersonGender Gender = ETMOPPersonGender::Unknown;

    UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Groom")
    TSoftObjectPtr<UGroomAsset> Groom;

    /** Recommended: create a binding targeting SKM_Manny_Simple or SKM_Quinn_Simple. */
    UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Groom")
    TSoftObjectPtr<UGroomBindingAsset> Binding;

    /** Must be a Hair-shading material with Use with Hair Strands enabled. */
    UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Groom")
    TSoftObjectPtr<UMaterialInterface> MaterialOverride;

    /** Used only for rigid head-bone attachment without a Binding asset. */
    UPROPERTY(EditAnywhere, Config, BlueprintReadWrite, Category="Groom")
    FTransform RigidHeadOffset = FTransform::Identity;
};

/** Configure once in Edit > Project Settings > Plugins > TMOP Player Groom. */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="TMOP Player Groom"))
class TMOPENGINE_API UTMOPPlayerGroomSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom")
    bool bEnablePlayerGroom = true;

    /** Only P1 uses the expensive strand groom by default. Other players keep mesh hair. */
    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom")
    bool bOnlyPlayerOne = true;

    /** A default for each gender when no named StyleOverrides row matches. */
    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom|Male")
    TSoftObjectPtr<UGroomAsset> MaleGroom;

    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom|Male")
    TSoftObjectPtr<UGroomBindingAsset> MaleBinding;

    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom|Female")
    TSoftObjectPtr<UGroomAsset> FemaleGroom;

    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom|Female")
    TSoftObjectPtr<UGroomBindingAsset> FemaleBinding;

    /** Shared hair-strands material override (optional). */
    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom|Materials")
    TSoftObjectPtr<UMaterialInterface> DefaultGroomMaterial;

    /** Used when HairCatalogId is selected in the existing player hair menu. */
    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom|Styles")
    TArray<FTMOPPlayerGroomStyle> StyleOverrides;

    /** When false, unmatched styles fall back to ordinary skeletal hair. */
    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom|Styles")
    bool bUseGenderDefaultForUnmatchedStyles = true;

    /** Rigid attachment socket when binding is empty; generally 'head'. */
    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom|Attachment")
    FName RigidHeadBone = TEXT("head");

    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom|Attachment")
    FTransform DefaultRigidHeadOffset = FTransform::Identity;

    /** The strand material must expose a Vector Parameter with this name. */
    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom|Materials")
    FName ColorParameterName = TEXT("HairColor");

    UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category="TMOP|Groom|Materials")
    bool bApplyProfileHairColor = true;
};

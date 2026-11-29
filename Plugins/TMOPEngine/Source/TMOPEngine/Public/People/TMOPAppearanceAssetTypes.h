#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "People/TMOPPersonProfileTypes.h"
#include "TMOPAppearanceAssetTypes.generated.h"

class UMaterialInterface;
class USkeletalMesh;
class UGroomAsset;
class UGroomBindingAsset;
class UStaticMesh;

/** Body areas hidden by a garment to prevent skin clipping through cloth. */
UENUM(BlueprintType, meta=(Bitflags))
enum class ETMOPBodyRegion : uint8
{
    Head  = 0,
    Neck  = 1,
    Torso = 2,
    Arms  = 3,
    Hands = 4,
    Hips  = 5,
    Legs  = 6,
    Feet  = 7
};

/** Convert the editor-facing enum value (a bit position) to its stored mask bit. */
constexpr int32 TMOPBodyRegionMask(const ETMOPBodyRegion Region)
{
    return 1 << static_cast<uint8>(Region);
}

UENUM(BlueprintType)
enum class ETMOPAppearancePartType : uint8
{
    Body,
    Face,
    Hair,
    Outerwear,
    UpperBody,
    Trousers,
    Footwear,
    Gloves,
    Headwear,
    FacialHair,
    Scarf,
    Glasses
};

/** Optional surface family for civilian garments. PreserveCatalog disables
 * auto replacement even when an old generic 1986 colour material is used. */
UENUM(BlueprintType)
enum class ETMOPClothingSurfaceType : uint8
{
    Automatic,
    Wool,
    Leather,
    Quilted,
    Cotton,
    Denim,
    Synthetic,
    PreserveCatalog
};

/** Extra fitting stored on the FACE catalog row, in head/socket local space. */
USTRUCT(BlueprintType)
struct TMOPENGINE_API FTMOPHeadAccessoryFit
{
    GENERATED_BODY()

    /** Pivot for skinned hair/beard corrections. This does not modify the skeleton. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Head Fit")
    FName HeadSocket = TEXT("head");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Head Fit")
    FTransform HairOffset = FTransform::Identity;

    /** Additional adjustment in the hat's attachment socket space. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Head Fit")
    FTransform HeadwearOffset = FTransform::Identity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Head Fit")
    FTransform FacialHairOffset = FTransform::Identity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Head Fit")
    FTransform GlassesOffset = FTransform::Identity;
};

/** One selectable body, face or modular clothing asset. */
USTRUCT(BlueprintType)
struct TMOPENGINE_API FTMOPAppearanceAssetRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Identity")
    FName CatalogId = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Identity")
    ETMOPAppearancePartType PartType = ETMOPAppearancePartType::Body;

    /** Skinned geometry, including Hair. Hair must share the body's Skeleton asset. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Asset")
    TSoftObjectPtr<USkeletalMesh> Mesh;

    /** Optional strand Groom for the Hair part. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Groom")
    TSoftObjectPtr<UGroomAsset> Groom;

    /** Optional prebuilt Groom binding for the mannequin body. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Groom")
    TSoftObjectPtr<UGroomBindingAsset> GroomBinding;

    /** Socket geometry for hats, glasses and facial hair. Hair uses Mesh instead.
     *  These rigid accessories retain Mesh as a legacy fallback. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Asset")
    TSoftObjectPtr<UStaticMesh> StaticMesh;

    /** Socket used by a static accessory. Missing sockets safely fall back to head. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Attachment")
    FName AttachmentSocket = TEXT("HeadwearSocket");

    /** Per-asset adjustment after snapping the static mesh to AttachmentSocket. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Attachment")
    FTransform AttachmentTransform = FTransform::Identity;

    /** Edit on a Face row. Applied to every character using that resolved face. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Head Fit",
        meta=(EditCondition="PartType==ETMOPAppearancePartType::Face", EditConditionHides))
    FTMOPHeadAccessoryFit HeadAccessoryFit;


    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Asset")
    TSoftObjectPtr<UMaterialInterface> Material;

    /** Automatic derives the type from description and Tags. An explicitly
     * assigned police/guard material is never replaced automatically. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category="TMOP|Appearance|Surface")
    ETMOPClothingSurfaceType SurfaceType =
        ETMOPClothingSurfaceType::Automatic;

    /** Optional material slot names to receive the cloth material. When
     * empty, automatic fabric uses slot 0 only; existing materials retain
     * their legacy all-slot behaviour. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category="TMOP|Appearance|Surface")
    TArray<FName> SurfaceMaterialSlotNames;

    /** Unknown means unisex. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Compatibility")
    ETMOPPersonGender Gender = ETMOPPersonGender::Unknown;

    /** Empty means every build. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Compatibility")
    TArray<ETMOPBodyBuild> CompatibleBodyBuilds;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Compatibility",
        meta=(ClampMin="0"))
    int32 MinimumAge = 0;

    /** Zero means no maximum. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Compatibility",
        meta=(ClampMin="0"))
    int32 MaximumAge = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Period")
    int32 EarliestYear = 1970;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Period")
    int32 LatestYear = 1989;

    /** Normalized evidence tags, e.g. Coat, Long, Wool, DarkBlue, Winter. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Matching")
    TArray<FName> Tags;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Matching",
        meta=(ClampMin="0"))
    float SelectionWeight = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Fit",
        meta=(Bitmask, BitmaskEnum="/Script/TMOPEngine.ETMOPBodyRegion"))
    int32 HiddenBodyRegions = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Unknown")
    bool bObscuredFallback = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Color")
    FLinearColor DefaultPrimaryColor = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Color")
    FLinearColor DefaultSecondaryColor = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct TMOPENGINE_API FTMOPResolvedAppearancePart
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    ETMOPAppearancePartType PartType = ETMOPAppearancePartType::Body;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FName CatalogId = NAME_None;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    TSoftObjectPtr<USkeletalMesh> Mesh;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    TSoftObjectPtr<UGroomAsset> Groom;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    TSoftObjectPtr<UGroomBindingAsset> GroomBinding;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    TSoftObjectPtr<UStaticMesh> StaticMesh;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FName AttachmentSocket = TEXT("HeadwearSocket");

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTransform AttachmentTransform = FTransform::Identity;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance|Head Fit")
    FTMOPHeadAccessoryFit HeadAccessoryFit;


    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    TSoftObjectPtr<UMaterialInterface> Material;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    ETMOPClothingSurfaceType SurfaceType =
        ETMOPClothingSurfaceType::Automatic;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    TArray<FName> SurfaceMaterialSlotNames;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    bool bMaterialExplicitlyOverridden = false;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FLinearColor PrimaryColor = FLinearColor::White;
    /** Set by the resolver when a player deliberately chooses an RGB colour. */
    bool bOverridePrimaryColor = false; // TMOP_APPEARANCE_V2_20261128

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FLinearColor SecondaryColor = FLinearColor::White;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    bool bSourceWasUnknown = false;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    bool bUsesObscuredFallback = false;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    bool bIntentionallyEmpty = false;

    /** 0 is fully defined; 1 is intentionally anonymous/featureless. */
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    float ObscurityAmount = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    int32 HiddenBodyRegions = 0;
};

/** Deterministic facial proportions; the final head mesh may support any subset. */
USTRUCT(BlueprintType)
struct TMOPENGINE_API FTMOPResolvedFaceMorphs
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance|Face") float FaceWidth = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance|Face") float JawWidth = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance|Face") float JawProjection = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance|Face") float CheekboneProminence = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance|Face") float NoseWidth = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance|Face") float NoseLength = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance|Face") float BrowHeight = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance|Face") float EyeSpacing = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance|Face") float LipThickness = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance|Face") float Age = 0.0f;
};

/** Complete deterministic result consumed by the runtime component. */
USTRUCT(BlueprintType)
struct TMOPENGINE_API FTMOPResolvedAppearance
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    float HeightCentimeters = 171.5f;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    ETMOPPersonGender Gender = ETMOPPersonGender::Unknown;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    ETMOPBodyBuild BodyBuild = ETMOPBodyBuild::Average;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    int32 ResolvedSeed = 1;

    /** Bespoke body/head/hair are supplied by the selected MetaHuman agent class. */
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    bool bUsesBespokeMetaHuman = false;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart Body;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart Face;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart Hair;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart Outerwear;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart UpperBody;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart Trousers;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart Footwear;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart Gloves;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart Headwear;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart FacialHair;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart Scarf;
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearancePart Glasses;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedFaceMorphs FaceMorphs;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    TArray<FString> Diagnostics;
};

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "People/TMOPAppearanceAssetTypes.h"
#include "TMOPCharacterAppearanceComponent.generated.h"

class UChildActorComponent;
class ATMOPHistoricalAgent;
class UDataTable;
class UMaterialInterface;
class USkeletalMesh;
class USkeletalMeshComponent;
class UAnimInstance;
class UStaticMeshComponent;

/** Builds one historical agent from their evidence-backed appearance profile. */
UCLASS(ClassGroup=(TMOP), BlueprintType, Blueprintable,
    meta=(BlueprintSpawnableComponent))
class TMOPENGINE_API UTMOPCharacterAppearanceComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    /** Shared body/garment morph policy for historical agents and local players. */
    static void ApplyMorphs(USkeletalMeshComponent* Body,
        const FTMOPAppearanceProfile& Profile, ETMOPBodyBuild BodyBuild);
    UTMOPCharacterAppearanceComponent();
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** Optional per-agent catalog. Empty uses the registry's central table. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance")
    TObjectPtr<UDataTable> AssetCatalogOverride;

    /** Shared anonymous material used until an obscured catalog asset supplies one. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Unknown")
    TSoftObjectPtr<UMaterialInterface> ObscuredMaterialOverride;

    /** Uses fabric material instances for generic civilian clothing. Existing
     * police, guard and other bespoke material assets are never overwritten. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Fabric")
    bool bEnableAutomaticCivilianFabricMaterials = true;

    /** Catalog rows with no Material use the selected fabric on their garment
     * slot. Set SurfaceType=PreserveCatalog on any bespoke mesh material that
     * must remain unchanged. Old palette MIs are still replaced automatically. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Fabric")
    bool bUseFabricForUnassignedCivilianMaterials = true;

    /** Print which fabric/material/slot each garment receives during spawn.
     * Debug only: can produce extensive logs for a city with 1000 NPCs. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Fabric|Debug")
    bool bLogCivilianFabricAssignments = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Body",
        meta=(ClampMin="100.0", Units="cm"))
    float BodyReferenceHeightCentimeters = 180.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Body")
    bool bAdjustMovementSpeedForHeight = true;

    /** Preferred socket shared by Manny and Quinn for rigid hats. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Headwear")
    FName DefaultHeadwearSocket = TEXT("HeadwearSocket");

    /** Retained for serialized Blueprint compatibility; skeletal hair ignores sockets. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Headwear",
        meta=(DeprecatedProperty, DeprecationMessage="Hair uses skeletal Mesh and Leader Pose; HairSocket is no longer used."))
    FName DefaultHairSocket = TEXT("HairSocket");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Headwear")
    FName DefaultGlassesSocket = TEXT("GlassesSocket");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Headwear")
    FName DefaultFacialHairSocket = TEXT("FacialHairSocket");

    /** Corrects imported accessories whose pivot is still near the character's
     * feet/world origin. Assets already authored around their pivot are untouched. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Headwear")
    bool bAutoCorrectWorldSpaceAccessoryPivots = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Headwear",
        meta=(EditCondition="bAutoCorrectWorldSpaceAccessoryPivots", ClampMin="1.0", Units="cm"))
    float AccessoryPivotCorrectionThresholdCentimeters = 75.0f;

    /** Used while a Skeleton asset has not yet received DefaultHeadwearSocket. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Headwear")
    FName HeadwearFallbackBone = TEXT("head");

    /** Automatically uses Manny for male profiles and Quinn for female profiles.
     *  Unknown/unspecified genders keep the actor's existing body. Explicit
     *  catalog body overrides still take precedence outside pilot mode. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Body")
    bool bAutomaticallySelectMannyOrQuinnByGender = true;

    /** Technical male base body. Defaults to the UE5 Manny Simple asset. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Body",
        meta=(EditCondition="bAutomaticallySelectMannyOrQuinnByGender"))
    TSoftObjectPtr<USkeletalMesh> MaleBaseBodyMesh;

    /** Technical female base body. Defaults to the UE5 Quinn Simple asset. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Body",
        meta=(EditCondition="bAutomaticallySelectMannyOrQuinnByGender"))
    TSoftObjectPtr<USkeletalMesh> FemaleBaseBodyMesh;

    /** Shared fallback used by every People-table dog row. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Animal|Dog")
    TSoftObjectPtr<USkeletalMesh> DefaultDogSkeletalMesh;

    /** Shared dog Animation Blueprint; an individual row can override it. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Animal|Dog")
    TSoftClassPtr<UAnimInstance> DefaultDogAnimInstanceClass;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|MetaHuman")
    bool bPreserveMetaHumanBodyPlacement = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|MetaHuman")
    bool bApplyPerformanceSettingsToAdditionalSkeletalMeshes = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Performance",
        meta=(ClampMin="1000.0", Units="cm"))
    float CullDistanceCentimeters = 15000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Performance")
    bool bEnableAnimationUpdateRateOptimizations = true;

    /** Prio 3A: disabled by setting false for an A/B performance comparison. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Performance")
    bool bDisableUnusedSkeletalPartTicks = true;

    /** Prio 3B: independent switch for distance/action based visual throttling. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Performance")
    bool bEnableDistanceBasedAnimationLOD = true;

    /**
     * First integration step for the modular wardrobe.  While enabled, the
     * component only applies Outerwear and leaves the actor's existing body,
     * face, hair and other clothing untouched.  This makes it possible to
     * validate one rigged jacket on every historical/observed NPC before the
     * complete wardrobe is enabled.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Pilot")
    bool bOuterwearOnlyPilotMode = false;

    /** Force a fallback jacket even when the source profile says None/Hidden.
     *  This is a runtime-only visual test and never changes DT_TMOP_People. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Pilot",
        meta=(EditCondition="bOuterwearOnlyPilotMode"))
    bool bForceOuterwearOnEveryoneInPilotMode = true;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    FTMOPResolvedAppearance ResolvedAppearance;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Appearance")
    bool bHasAppliedAppearance = false;

    UFUNCTION(BlueprintCallable, Category="TMOP|Appearance")
    bool ApplyAppearance();

    /**
     * Prio 3: one animation policy for the body and all modular followers.
     * A zero interval means normal per-frame ticking. The caller can stop
     * nonessential animation work for unobserved, stationary agents; the
     * historical schedule and actor movement are NOT affected.
     */
    void ApplyAnimationTickLOD(float TickIntervalSeconds, bool bAllowAnimationTick);

    UFUNCTION(BlueprintCallable, Category="TMOP|Appearance")
    void ResetAppearance();

    UFUNCTION(BlueprintCallable, Category="TMOP|Appearance")
    bool ValidateAppearance(TArray<FString>& OutWarnings) const;

    /** Material colours are authored in these assets, independently of hairstyle.
     * Keys: Blond, DarkBlond, Cendre, Brown, Dark, Black, BlueBlack,
     * Red, Grey, White, SaltAndPepper, Unknown. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Appearance|Hair")
    TMap<FName, TSoftObjectPtr<UMaterialInterface>> HairMaterials;

private:
    friend class FTMOPSkeletalHairAssemblyTest;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> SocketHairMesh;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> SocketFacialHairMesh;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> SocketGlassesMesh;

    void ClearSocketHair();
    void ClearSocketFaceAccessories();
    FTransform BuildSocketAccessoryTransform(UStaticMesh* Mesh,
        const FTransform& AuthoredTransform, const TCHAR* AccessoryLabel);
    bool ApplySkeletalHair(ATMOPHistoricalAgent* Agent,
        const FTMOPResolvedAppearancePart& Part);
    bool ApplySocketFaceAccessory(ATMOPHistoricalAgent* Agent,
        const FTMOPResolvedAppearancePart& Part,
        TObjectPtr<UStaticMeshComponent>& StaticComponent,
        USkeletalMeshComponent* LegacyComponent, FName DefaultSocket,
        const FTransform& FaceOffset, FName ComponentName,
        const TCHAR* AccessoryLabel);
    void SelectHairMaterials(const FTMOPPersonProfileRow& Profile);

    struct FHeadFitBinding
    {
        TWeakObjectPtr<USkeletalMeshComponent> Component;
        FTransform BaseTransform;
        FTransform Correction;
    };
    TArray<FHeadFitBinding> HeadFitBindings;
    void ConfigureHeadAccessoryFit(ATMOPHistoricalAgent* Agent);
    void UpdateHeadAccessoryFit();
    void ResetHeadAccessoryFit();

    bool ApplyDogAppearance(ATMOPHistoricalAgent* Agent,
        const FTMOPPersonProfileRow& Profile);
    void HideHumanPresentation(ATMOPHistoricalAgent* Agent);
    void ApplyHybridHead(ATMOPHistoricalAgent* Agent);
    void ClearHybridHead();

    UPROPERTY(Transient)
    TObjectPtr<UChildActorComponent> HybridPresentation;

    UPROPERTY(Transient)
    TObjectPtr<USkeletalMeshComponent> HybridSource;

    bool bHybridHeadActive = false;
    uint8 SavedHybridSourceTickPolicy = 0;
    bool bSavedHybridSourceURO = false;

    bool ApplyAutomaticGenderBody(ATMOPHistoricalAgent* Agent,
        ETMOPPersonGender Gender);
    void ApplyBodyAndProportions(ATMOPHistoricalAgent* Agent);
    bool ApplyPart(USkeletalMeshComponent* Component,
        const FTMOPResolvedAppearancePart& Part, bool bPreserveMeshWhenMissing);
    bool ApplyHeadwear(ATMOPHistoricalAgent* Agent,
        const FTMOPResolvedAppearancePart& Part);
    void ApplyCollisionAndPresentation(ATMOPHistoricalAgent* Agent,
        bool bPreserveBespokeBodyPlacement);
    void ApplyPerformanceSettings(ATMOPHistoricalAgent* Agent);
    void ApplyModularMorphs(ATMOPHistoricalAgent* Agent,
        const FTMOPAppearanceProfile& Profile, ETMOPBodyBuild BodyBuild,
        bool bIncludeBespokeHeadParts);
    void ApplyBodyRegionMask(ATMOPHistoricalAgent* Agent);
    void ApplyFaceMorphs(USkeletalMeshComponent* Face,
        const FTMOPResolvedFaceMorphs& Morphs);
    UDataTable* ResolveAssetCatalog() const;
    void CacheBaseBodyTransform(ATMOPHistoricalAgent* Agent);

    bool bBaseBodyTransformCached = false;
    FVector BaseBodyRelativeLocation = FVector::ZeroVector;
    FVector BaseBodyRelativeScale = FVector::OneVector;
};

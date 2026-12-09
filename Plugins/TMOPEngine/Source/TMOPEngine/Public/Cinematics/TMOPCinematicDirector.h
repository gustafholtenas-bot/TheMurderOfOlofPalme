#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "Components/SlateWrapperTypes.h"
#include "TMOPCinematicDirector.generated.h"

class ALight;
class AHUD;
class APostProcessVolume;
class ULightComponent;
class UUserWidget;
class UTMOPClockSubsystem;

/**
 * Opt-in cinematic presentation controller. One instance per simulation level.
 * The historic clock/replay adapter is a Blueprint override until the exact
 * playback API of the installed TMOPEngine version is available.
 */
UCLASS(Blueprintable)
class TMOPENGINE_API ATMOPCinematicDirector : public AActor
{
    GENERATED_BODY()

public:
    ATMOPCinematicDirector();

    // Default OFF so the normal simulation is unchanged.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Cinematic")
    bool bStartInCinematicMode = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Cinematic")
    bool bEnableToggleKey = true;

    // F10 is reserved for the existing HUD toggle.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Cinematic")
    FKey ToggleKey;

    // Optional dedicated volume. If unset, a transient unbound volume is created.
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="TMOP|Lighting")
    TObjectPtr<APostProcessVolume> CinematicVolume;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Lighting")
    float CinematicVolumePriority = 1000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Lighting")
    float FinalGatherQuality = 4.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Lighting")
    float SceneLightingQuality = 2.0f;

    // Only render-exclusive non-static lights are enabled. Tag them or list them.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Lighting")
    FName CinematicLightTag = FName(TEXT("TMOP_CinematicLight"));

    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="TMOP|Lighting")
    TArray<TObjectPtr<ALight>> AdditionalCinematicLights;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|HUD")
    bool bHideHUD = true;

    // Enable only after implementing the replay adapter. Render-only mode
    // otherwise leaves the existing historical clock untouched.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Timeline")
    bool bDriveSimulation = false;

    // Seconds relative to 23:00:00. Keyframe using LINEAR or CONSTANT interpolation.
    UPROPERTY(Interp, EditAnywhere, BlueprintSetter=SetSimulationTimeSeconds,
        Category="TMOP|Timeline", meta=(ClampMin="0.0", ClampMax="2699.0"))
    float SimulationTimeSeconds = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Timeline")
    bool bRestoreTimelineOnExit = true;

    UFUNCTION(BlueprintCallable, Category="TMOP|Cinematic")
    void EnableCinematicMode();

    UFUNCTION(BlueprintCallable, Category="TMOP|Cinematic")
    void DisableCinematicMode();

    UFUNCTION(BlueprintCallable, Category="TMOP|Cinematic")
    void ToggleCinematicMode();

    UFUNCTION(BlueprintPure, Category="TMOP|Cinematic")
    bool IsCinematicModeEnabled() const { return bCinematicActive; }

    UFUNCTION(BlueprintSetter, Category="TMOP|Timeline")
    void SetSimulationTimeSeconds(float InSeconds);

    UFUNCTION(BlueprintCallable, Category="TMOP|Timeline")
    void SetSimulationClockTime(int32 Hour, int32 Minute, float Second);

    // Optional explicit Sequencer Repeater target; safe for repeated evaluations.
    UFUNCTION(BlueprintCallable, Category="TMOP|Timeline")
    bool ApplySequencerTime();

    // Adapter contract: drive the existing authoritative replay to ABSOLUTE
    // seconds since midnight. Return true only when applied successfully.
    // bDiscontinuous is true for a cut, initial seek or reverse/large jump.
    UFUNCTION(BlueprintNativeEvent, Category="TMOP|Timeline")
    bool ApplyHistoricalTime(double AbsoluteSeconds, bool bDiscontinuous);
    virtual bool ApplyHistoricalTime_Implementation(double AbsoluteSeconds, bool bDiscontinuous);

    UFUNCTION(BlueprintImplementableEvent, Category="TMOP|Cinematic")
    void OnCinematicModeChanged(bool bEnabled);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

private:
    void ApplyLighting();
    void RestoreLighting();
    void HideCurrentHUD();
    void RestoreHUD();
    void RestoreMode(bool bRestoreTime, bool bNotifyBlueprint);
    void CaptureLight(ALight* Light);

    UTMOPClockSubsystem* FindClock() const;
    bool bCinematicActive = false;
    bool bOwnsClockPause = false;
    bool bWarnedAdapter = false;
    bool bAppliedTime = false;
    bool bEverAppliedTime = false;
    bool bCreatedVolume = false;
    double LastAppliedAbsolute = 0.0;
    double PreCinematicAbsolute = 0.0;
    bool bCapturedTime = false;

    // Dedicated volume's original settings are restored exactly.
    struct FVolumeSnapshot;
    TSharedPtr<FVolumeSnapshot> VolumeSnapshot;
    TWeakObjectPtr<APostProcessVolume> ActiveVolume;
    TMap<TWeakObjectPtr<ULightComponent>, bool> SavedLightVisibility;
    TMap<TWeakObjectPtr<UUserWidget>, ESlateVisibility> SavedWidgetVisibility;
    TMap<TWeakObjectPtr<AHUD>, bool> SavedHUDVisibility;
};

#include "Cinematics/TMOPCinematicDirector.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/LightComponent.h"
#include "Engine/Light.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Time/TMOPClockSubsystem.h"
#include "Time/TMOPWorldPlaybackComponent.h"

namespace
{
    constexpr double StartSeconds = 23.0 * 3600.0;
    constexpr float LastSecond = 2699.0f; // 23:44:59
    constexpr const TCHAR* PauseReason = TEXT("TMOPCinematicDirector");
}

struct ATMOPCinematicDirector::FVolumeSnapshot
{
    bool bEnabled = false;
    bool bUnbound = false;
    float Priority = 0.0f;
    float BlendWeight = 0.0f;
    FPostProcessSettings Settings;
};

ATMOPCinematicDirector::ATMOPCinematicDirector()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    ToggleKey = EKeys::F7;
}

UTMOPClockSubsystem* ATMOPCinematicDirector::FindClock() const
{
    UGameInstance* GI = GetGameInstance();
    return GI ? GI->GetSubsystem<UTMOPClockSubsystem>() : nullptr;
}

void ATMOPCinematicDirector::BeginPlay()
{
    Super::BeginPlay();
    if (bStartInCinematicMode || FParse::Param(FCommandLine::Get(), TEXT("TMOPCinematic")))
    {
        EnableCinematicMode();
    }
}

void ATMOPCinematicDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    RestoreMode(false, false);
    Super::EndPlay(EndPlayReason);
}

void ATMOPCinematicDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bEnableToggleKey && ToggleKey.IsValid())
    {
        if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
        {
            if (PC->WasInputKeyJustPressed(ToggleKey))
            {
                ToggleCinematicMode();
            }
        }
    }

    if (bCinematicActive && bHideHUD)
    {
        // Catch widgets added asynchronously by the existing game initialization.
        HideCurrentHUD();
    }
}

void ATMOPCinematicDirector::EnableCinematicMode()
{
    if (bCinematicActive || !GetWorld() || !GetWorld()->IsGameWorld())
    {
        return;
    }

    bCinematicActive = true;
    bAppliedTime = false;
    bEverAppliedTime = false;
    bWarnedAdapter = false;

    if (UTMOPClockSubsystem* Clock = FindClock())
    {
        PreCinematicAbsolute = Clock->GetCurrentTimeSecondsExact();
        bCapturedTime = true;
    }

    ApplyLighting();
    if (bHideHUD)
    {
        HideCurrentHUD();
    }

    OnCinematicModeChanged(true);
    // Do not seek here: MRQ warmup must not seek to the property's default.
    // The Sequencer setter/repeater makes the first explicit time request.
}

void ATMOPCinematicDirector::DisableCinematicMode()
{
    RestoreMode(bRestoreTimelineOnExit, true);
}

void ATMOPCinematicDirector::ToggleCinematicMode()
{
    if (bCinematicActive)
    {
        DisableCinematicMode();
    }
    else
    {
        EnableCinematicMode();
    }
}

void ATMOPCinematicDirector::RestoreMode(bool bRestoreTime, bool bNotifyBlueprint)
{
    if (!bCinematicActive)
    {
        return;
    }
    bCinematicActive = false;

    if (bRestoreTime && bCapturedTime && bEverAppliedTime)
    {
        // Use the same adapter as normal playback. No private clock state writes.
        if (!ApplyHistoricalTime(PreCinematicAbsolute, true))
        {
            UE_LOG(LogTemp, Warning, TEXT("TMOP Cinematic: previous historical time could not be restored."));
        }
    }

    if (bOwnsClockPause)
    {
        if (UTMOPClockSubsystem* Clock = FindClock())
        {
            Clock->ReleasePause(this, PauseReason);
        }
    }
    bOwnsClockPause = false;
    bCapturedTime = false;
    bAppliedTime = false;
    bEverAppliedTime = false;
    RestoreLighting();
    RestoreHUD();

    if (bNotifyBlueprint)
    {
        OnCinematicModeChanged(false);
    }
}

void ATMOPCinematicDirector::ApplyLighting()
{
    APostProcessVolume* Volume = CinematicVolume.Get();
    if (!IsValid(Volume))
    {
        FActorSpawnParameters Params;
        Params.ObjectFlags |= RF_Transient;
        Volume = GetWorld()->SpawnActor<APostProcessVolume>(
            APostProcessVolume::StaticClass(), FTransform::Identity, Params);
        bCreatedVolume = IsValid(Volume);
    }
    if (IsValid(Volume))
    {
        ActiveVolume = Volume;
        if (!bCreatedVolume)
        {
            VolumeSnapshot = MakeShared<FVolumeSnapshot>();
            VolumeSnapshot->bEnabled = Volume->bEnabled;
            VolumeSnapshot->bUnbound = Volume->bUnbound;
            VolumeSnapshot->Priority = Volume->Priority;
            VolumeSnapshot->BlendWeight = Volume->BlendWeight;
            VolumeSnapshot->Settings = Volume->Settings;
        }
        Volume->bEnabled = true;
        Volume->bUnbound = true;
        Volume->Priority = CinematicVolumePriority;
        Volume->BlendWeight = 1.0f;

        FPostProcessSettings& Settings = Volume->Settings;
        Settings.bOverride_DynamicGlobalIlluminationMethod = true;
        Settings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
        Settings.bOverride_ReflectionMethod = true;
        Settings.ReflectionMethod = EReflectionMethod::Lumen;
        Settings.bOverride_LumenFinalGatherQuality = true;
        Settings.LumenFinalGatherQuality = FinalGatherQuality;
        Settings.bOverride_LumenSceneLightingQuality = true;
        Settings.LumenSceneLightingQuality = SceneLightingQuality;
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("TMOP Cinematic: failed to create the Lumen post-process volume."));
    }

    for (ALight* Light : AdditionalCinematicLights)
    {
        CaptureLight(Light);
    }
    if (!CinematicLightTag.IsNone())
    {
        for (TActorIterator<ALight> It(GetWorld()); It; ++It)
        {
            if (It->ActorHasTag(CinematicLightTag))
            {
                CaptureLight(*It);
            }
        }
    }
}

void ATMOPCinematicDirector::CaptureLight(ALight* Light)
{
    if (!IsValid(Light)) return;
    ULightComponent* Component = Light->GetLightComponent();
    if (!IsValid(Component)) return;
    if (Component->Mobility == EComponentMobility::Static)
    {
        UE_LOG(LogTemp, Warning, TEXT("TMOP Cinematic: skipping static light %s."), *Light->GetName());
        return;
    }
    TWeakObjectPtr<ULightComponent> Key(Component);
    if (!SavedLightVisibility.Contains(Key))
    {
        SavedLightVisibility.Add(Key, Component->IsVisible());
        Component->SetVisibility(true);
    }
}

void ATMOPCinematicDirector::RestoreLighting()
{
    if (APostProcessVolume* Volume = ActiveVolume.Get())
    {
        if (bCreatedVolume)
        {
            Volume->Destroy();
        }
        else if (VolumeSnapshot.IsValid())
        {
            Volume->Settings = VolumeSnapshot->Settings;
            Volume->Priority = VolumeSnapshot->Priority;
            Volume->BlendWeight = VolumeSnapshot->BlendWeight;
            Volume->bUnbound = VolumeSnapshot->bUnbound;
            Volume->bEnabled = VolumeSnapshot->bEnabled;
        }
    }
    ActiveVolume.Reset();
    VolumeSnapshot.Reset();
    bCreatedVolume = false;

    for (const auto& Entry : SavedLightVisibility)
    {
        if (ULightComponent* Component = Entry.Key.Get())
        {
            Component->SetVisibility(Entry.Value);
        }
    }
    SavedLightVisibility.Reset();
}

void ATMOPCinematicDirector::HideCurrentHUD()
{
    TArray<UUserWidget*> Widgets;
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Widgets, UUserWidget::StaticClass(), true);
    for (UUserWidget* Widget : Widgets)
    {
        if (!IsValid(Widget)) continue;
        const TWeakObjectPtr<UUserWidget> Key(Widget);
        if (!SavedWidgetVisibility.Contains(Key))
        {
            SavedWidgetVisibility.Add(Key, Widget->GetVisibility());
        }
        if (Widget->GetVisibility() != ESlateVisibility::Collapsed)
        {
            Widget->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (APlayerController* PC = It->Get())
        {
            if (AHUD* HUD = PC->GetHUD())
            {
                const TWeakObjectPtr<AHUD> Key(HUD);
                if (!SavedHUDVisibility.Contains(Key))
                {
                    SavedHUDVisibility.Add(Key, HUD->bShowHUD);
                }
                HUD->bShowHUD = false;
            }
        }
    }
}

void ATMOPCinematicDirector::RestoreHUD()
{
    for (const auto& Entry : SavedWidgetVisibility)
    {
        if (UUserWidget* Widget = Entry.Key.Get())
        {
            Widget->SetVisibility(Entry.Value);
        }
    }
    SavedWidgetVisibility.Reset();
    for (const auto& Entry : SavedHUDVisibility)
    {
        if (AHUD* HUD = Entry.Key.Get())
        {
            HUD->bShowHUD = Entry.Value;
        }
    }
    SavedHUDVisibility.Reset();
}

void ATMOPCinematicDirector::SetSimulationTimeSeconds(float InSeconds)
{
    if (!FMath::IsFinite(InSeconds)) return;
    SimulationTimeSeconds = FMath::Clamp(InSeconds, 0.0f, LastSecond);
    if (bCinematicActive && bDriveSimulation)
    {
        ApplySequencerTime();
    }
}

void ATMOPCinematicDirector::SetSimulationClockTime(int32 Hour, int32 Minute, float Second)
{
    const double Absolute = 3600.0 * Hour + 60.0 * Minute + Second;
    SetSimulationTimeSeconds(static_cast<float>(Absolute - StartSeconds));
}

bool ATMOPCinematicDirector::ApplySequencerTime()
{
    if (!bCinematicActive || !bDriveSimulation || !FMath::IsFinite(SimulationTimeSeconds))
    {
        return false;
    }
    UTMOPClockSubsystem* Clock = FindClock();
    if (!Clock)
    {
        return false;
    }
    const double Absolute = StartSeconds + FMath::Clamp(SimulationTimeSeconds, 0.0f, LastSecond);
    if (bAppliedTime && FMath::Abs(Absolute - LastAppliedAbsolute) < 0.0001)
    {
        return true;
    }

    const bool bJump = !bAppliedTime || Absolute < LastAppliedAbsolute ||
        FMath::Abs(Absolute - LastAppliedAbsolute) > 0.5;
    if (!ApplyHistoricalTime(Absolute, bJump))
    {
        if (!bWarnedAdapter)
        {
            UE_LOG(LogTemp, Warning, TEXT("TMOP Cinematic: historical-time adapter is not connected or failed. Clock stays under existing control."));
            bWarnedAdapter = true;
        }
        if (bOwnsClockPause)
        {
            Clock->ReleasePause(this, PauseReason);
            bOwnsClockPause = false;
        }
        bAppliedTime = false;
        return false;
    }

    if (!bOwnsClockPause)
    {
        Clock->RequestPause(this, PauseReason, false);
        bOwnsClockPause = true;
    }
    LastAppliedAbsolute = Absolute;
    bAppliedTime = true;
    bEverAppliedTime = true;
    return true;
}

bool ATMOPCinematicDirector::ApplyHistoricalTime_Implementation(double AbsoluteSeconds, bool bDiscontinuous)
{
    auto* Playback = UTMOPWorldPlaybackComponent::Find(this);
    return Playback && Playback->ApplyCinematicSample(AbsoluteSeconds, bDiscontinuous);
}

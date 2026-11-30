#include "Player/TMOPHUDHotkeyWorldSubsystem.h"

#include "Player/TMOPPlayerCharacter.h"
#include "Player/TMOPControlSettingsSubsystem.h"
#include "EnhancedActionKeyMapping.h" // Required for FEnhancedActionKeyMapping members.
#include "EnhancedPlayerInput.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"

namespace
{
// Runtime switches replace the extra reflected UDeveloperSettings class from
// the previous package. They avoid the UHT/generated.cpp class errors.
TAutoConsoleVariable<int32> CVarHUDEnableF10(
    TEXT("tmop.HUD.EnableF10Toggle"), 1,
    TEXT("1: F10 toggles the standard gameplay HUD; 0: disable shortcut."),
    ECVF_Default);
TAutoConsoleVariable<int32> CVarHUDSkipAssigned(
    TEXT("tmop.HUD.SkipIfF10Assigned"), 1,
    TEXT("1: ignore F10 if mapped in TMOP, legacy or active Enhanced Input."),
    ECVF_Default);
}

bool UTMOPHUDHotkeyWorldSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    if (!Super::ShouldCreateSubsystem(Outer)) return false;
    const UWorld* World = Cast<UWorld>(Outer);
    return World && World->IsGameWorld();
}

TStatId UTMOPHUDHotkeyWorldSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTMOPHUDHotkeyWorldSubsystem, STATGROUP_Tickables);
}

bool UTMOPHUDHotkeyWorldSubsystem::IsF10Assigned(APlayerController* PC) const
{
    // The player's rebindable TMOP control profiles take precedence.
    if (const UWorld* World = GetWorld())
    {
        if (UGameInstance* GI = World->GetGameInstance())
        {
            if (const UTMOPControlSettingsSubsystem* Controls =
                    GI->GetSubsystem<UTMOPControlSettingsSubsystem>())
            {
                if (Controls->IsBindingCaptureActive()) return true;
                for (int32 Slot = 0; Slot < 4; ++Slot)
                {
                    const FTMOPPlayerControlProfile Profile = Controls->GetProfile(Slot);
                    for (const FTMOPControlBinding& Binding : Profile.Bindings)
                    {
                        if (Binding.PrimaryKey == EKeys::F10 ||
                            Binding.SecondaryKey == EKeys::F10) return true;
                    }
                }
            }
        }
    }

    // Old-style action and axis mappings in Project Settings -> Input.
    if (const UInputSettings* Inputs = GetDefault<UInputSettings>())
    {
        for (const FInputActionKeyMapping& Action : Inputs->GetActionMappings())
            if (Action.Key == EKeys::F10) return true;

        for (const FInputAxisKeyMapping& Axis : Inputs->GetAxisMappings())
            if (Axis.Key == EKeys::F10) return true;
    }

    // Currently active Enhanced Input mapping contexts on player one.
    if (IsValid(PC))
    {
        if (const UEnhancedPlayerInput* Enhanced =
                Cast<UEnhancedPlayerInput>(PC->PlayerInput))
        {
            for (const FEnhancedActionKeyMapping& Mapping :
                    Enhanced->GetEnhancedActionMappingsView())
            {
                if (Mapping.Key == EKeys::F10) return true;
            }
        }
    }
    return false;
}

void UTMOPHUDHotkeyWorldSubsystem::SetShortcutHUDHidden(bool bHidden)
{
    UWorld* World = GetWorld();
    if (!World) return;
    for (int32 Slot = 0; Slot < 4; ++Slot)
    {
        APlayerController* PC = UGameplayStatics::GetPlayerController(World, Slot);
        if (!IsValid(PC) || !PC->IsLocalController()) continue;
        if (ATMOPPlayerCharacter* Player = Cast<ATMOPPlayerCharacter>(PC->GetPawn()))
            Player->SetGameplayHUDHidden(TEXT("F10UserToggle"), bHidden);
    }
}

void UTMOPHUDHotkeyWorldSubsystem::Tick(float DeltaTime)
{
    UWorld* World = GetWorld();
    if (!World || !World->IsGameWorld() || CVarHUDEnableF10.GetValueOnGameThread() == 0)
    {
        bF10WasDown = false;
        return;
    }

    APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
    if (!IsValid(PC) || !PC->IsLocalController())
    {
        bF10WasDown = false;
        return;
    }

    const bool bDown = PC->IsInputKeyDown(EKeys::F10);
    const bool bPressed = bDown && !bF10WasDown;
    bF10WasDown = bDown;
    if (!bPressed) return;

    if (CVarHUDSkipAssigned.GetValueOnGameThread() != 0 && IsF10Assigned(PC))
    {
        UE_LOG(LogTemp, Warning, TEXT("TMOP HUD: F10 is already assigned. Shortcut skipped."));
        return;
    }

    ATMOPPlayerCharacter* Player = Cast<ATMOPPlayerCharacter>(PC->GetPawn());
    if (!IsValid(Player)) return;
    if (!bHiddenByF10 && !Player->IsGameplayHUDVisible()) return;

    bHiddenByF10 = !bHiddenByF10;
    SetShortcutHUDHidden(bHiddenByF10);
}

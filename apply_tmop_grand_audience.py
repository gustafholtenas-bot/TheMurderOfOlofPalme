#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Patch TMOP's existing Grand cinema seating/appearance/animation code.

Usage: python apply_tmop_grand_audience.py PATH_TO_UNREAL_PROJECT
The script makes .tmop-pre-grand-patch.bak files and refuses unexpected source versions.
"""
from __future__ import annotations
import argparse
import pathlib
import shutil
import sys

ROOT = pathlib.Path('Plugins/TMOPEngine/Source/TMOPEngine')


def insert_once(text: str, needle: str, replacement: str, label: str) -> str:
    if needle not in text:
        raise ValueError(f'{label}: expected source anchor not found; source may have changed')
    if text.count(needle) != 1:
        raise ValueError(f'{label}: anchor occurs {text.count(needle)} times; refusing ambiguous edit')
    return text.replace(needle, replacement, 1)


def patch_seat_h(text: str) -> str:
    text = insert_once(text,
        '#include "Components/SceneComponent.h"',
        '#include "Components/SceneComponent.h"\n#include "TimerManager.h"', 'seat.h include')
    text = insert_once(text,
        '    UPROPERTY(BlueprintAssignable, Category = "TMOP|Seat|Events")\n    FTMOPCinemaSeatAgentSignature OnAgentSeated;',
        '''    /** Actor placed at the CENTRE of the cinema screen. One target serves all seats. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TMOP|Seat|Grand Audience")
    TObjectPtr<AActor> CinemaScreenTarget = nullptr;

    /** Keep seated spectators in one evaluated pose rather than a looping AnimBP. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TMOP|Seat|Grand Audience")
    bool bFreezeGrandAudiencePose = true;

    /** Aim slightly different spectator gazes towards the screen. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TMOP|Seat|Grand Audience")
    bool bAimGrandAudienceAtScreen = true;

    /** Small torso adjustment; the remaining yaw/pitch goes to SocialLook in AnimBP. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TMOP|Seat|Grand Audience",
        meta = (ClampMin = "0.0", ClampMax = "45.0", Units = "deg"))
    float MaximumCinemaBodyYawDegrees = 18.0f;

    /** Deterministic horizontal variation of the point watched on screen. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TMOP|Seat|Grand Audience",
        meta = (ClampMin = "0.0", Units = "cm"))
    float CinemaScreenFocusSpreadCm = 100.0f;

    /** Allow the sitting pose/head look to evaluate before disabling mesh ticks. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TMOP|Seat|Grand Audience",
        meta = (ClampMin = "0.05", Units = "s"))
    float CinemaFreezeDelaySeconds = 0.35f;

    UPROPERTY(BlueprintAssignable, Category = "TMOP|Seat|Events")
    FTMOPCinemaSeatAgentSignature OnAgentSeated;''', 'seat.h config')
    text = insert_once(text,
        '    void RestoreHistoricalOccupant(ATMOPHistoricalAgent* Agent) { OccupyingAgent = Agent; }',
        '    void RestoreHistoricalOccupant(ATMOPHistoricalAgent* Agent);',
        'seat.h playback restore')
    text = insert_once(text,
        'private:\n    UPROPERTY(Transient)\n    TObjectPtr<ATMOPHistoricalAgent> OccupyingAgent;',
        '''private:
    void FinishCinemaPoseFreeze(TWeakObjectPtr<ATMOPHistoricalAgent> ExpectedAgent);
    void RestoreCinemaAnimation(ATMOPHistoricalAgent* Agent);

    FTimerHandle CinemaFreezeTimer;

    UPROPERTY(Transient)
    TObjectPtr<ATMOPHistoricalAgent> OccupyingAgent;''', 'seat.h private')
    return text


def patch_seat_cpp(text: str) -> str:
    text = insert_once(text,
        '#include "Animation/TMOPAnimationTypes.h"',
        '''#include "Animation/TMOPAnimationTypes.h"
#include "People/TMOPCharacterAppearanceComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "TimerManager.h"''', 'seat.cpp includes')
    text = insert_once(text,
        'UTMOPCinemaSeatComponent::UTMOPCinemaSeatComponent()\n{',
        '''namespace
{
// Only one tag lookup per world, never a repeated city-wide scan per seat.
TWeakObjectPtr<UWorld> CachedGrandWorld;
TWeakObjectPtr<AActor> CachedGrandScreen;
bool bGrandScreenTagSearched = false;

AActor* FindGrandScreenTarget(UWorld* World)
{
    if (!IsValid(World)) return nullptr;
    if (CachedGrandWorld.Get() != World)
    {
        CachedGrandWorld = World;
        CachedGrandScreen.Reset();
        bGrandScreenTagSearched = false;
    }
    if (!bGrandScreenTagSearched)
    {
        TArray<AActor*> Found;
        UGameplayStatics::GetAllActorsWithTag(
            World, FName(TEXT("TMOP_GrandScreen")), Found);
        if (!Found.IsEmpty()) CachedGrandScreen = Found[0];
        bGrandScreenTagSearched = true;
    }
    return CachedGrandScreen.Get();
}
}

UTMOPCinemaSeatComponent::UTMOPCinemaSeatComponent()
{''', 'seat.cpp cached target helper')
    text = insert_once(text,
        'void UTMOPCinemaSeatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)\n{\n',
        '''void UTMOPCinemaSeatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(CinemaFreezeTimer);
    RestoreCinemaAnimation(OccupyingAgent);
''', 'seat.cpp EndPlay')
    text = insert_once(text,
        '''bool UTMOPCinemaSeatComponent::ReleaseSeat(ATMOPHistoricalAgent* Agent)
{
    if (!IsValid(Agent) || OccupyingAgent != Agent) return false;
    OccupyingAgent = nullptr;''',
        '''bool UTMOPCinemaSeatComponent::ReleaseSeat(ATMOPHistoricalAgent* Agent)
{
    if (!IsValid(Agent) || OccupyingAgent != Agent) return false;
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(CinemaFreezeTimer);
    RestoreCinemaAnimation(Agent);
    OccupyingAgent = nullptr;''', 'seat.cpp ReleaseSeat')
    text = insert_once(text,
        '''bool UTMOPCinemaSeatComponent::SeatAgent(ATMOPHistoricalAgent* Agent)
{
    if (!ReserveSeat(Agent)) return false;
    Agent->DetachFromActor''',
        '''bool UTMOPCinemaSeatComponent::SeatAgent(ATMOPHistoricalAgent* Agent)
{
    if (!ReserveSeat(Agent)) return false;
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(CinemaFreezeTimer);
    RestoreCinemaAnimation(Agent);
    Agent->DetachFromActor''', 'seat.cpp SeatAgent start')
    text = insert_once(text,
        '''        AnimationState->SetPostureOverride(ETMOPAnimPosture::Sitting);
    }
    OnAgentSeated.Broadcast(SeatId, Agent);
    return true;
}''',
        '''        AnimationState->SetPostureOverride(ETMOPAnimPosture::Sitting);

        if (bAimGrandAudienceAtScreen && VenueId == FName(TEXT("PLACE_GRAND")))
        {
            AActor* Screen = CinemaScreenTarget.Get();
            // Alternatively put tag TMOP_GrandScreen on the actual screen actor
            // (or a TargetPoint) in the Grand level; no per-chair work required.
            if (!IsValid(Screen))
            {
                Screen = FindGrandScreenTarget(GetWorld());
                if (IsValid(Screen)) CinemaScreenTarget = Screen;
            }
            if (IsValid(Screen))
            {
                // Stable seat-dependent variation (no per-frame randomness).
                const uint32 SeatHash = FCrc::StrCrc32(*SeatId.ToString());
                const float Variation =
                    (static_cast<float>(SeatHash % 2001u) / 1000.0f) - 1.0f;
                const FVector ScreenFocus = Screen->GetActorLocation() +
                    Screen->GetActorRightVector() *
                    (Variation * CinemaScreenFocusSpreadCm);
                const FVector Eye = Agent->GetActorLocation() +
                    FVector(0.0f, 0.0f, Agent->BaseEyeHeight);
                const FVector ToScreen = ScreenFocus - Eye;
                if (!ToScreen.IsNearlyZero())
                {
                    const FRotator DesiredLook = ToScreen.Rotation();
                    FRotator BodyFacing = Agent->GetActorRotation();
                    const float RemainingYaw = FMath::FindDeltaAngleDegrees(
                        BodyFacing.Yaw, DesiredLook.Yaw);
                    BodyFacing.Yaw += FMath::Clamp(RemainingYaw,
                        -MaximumCinemaBodyYawDegrees, MaximumCinemaBodyYawDegrees);
                    Agent->SetActorRotation(BodyFacing);
                    const float HeadYaw = FMath::Clamp(
                        FMath::FindDeltaAngleDegrees(BodyFacing.Yaw, DesiredLook.Yaw),
                        -Agent->MaximumSeatedSocialLookYaw,
                        Agent->MaximumSeatedSocialLookYaw);
                    const float HeadPitch = FMath::Clamp(
                        DesiredLook.Pitch, -Agent->MaximumSocialLookPitch,
                        Agent->MaximumSocialLookPitch);
                    AnimationState->SetCinemaLookOverride(true, HeadYaw, HeadPitch);
                }
            }
        }
    }
    OnAgentSeated.Broadcast(SeatId, Agent);

    // Freeze only after at least a few animation frames have produced the
    // sitting pose and applied the deterministic look-to-screen correction.
    if (bFreezeGrandAudiencePose && VenueId == FName(TEXT("PLACE_GRAND")) &&
        GetWorld() != nullptr)
    {
        GetWorld()->GetTimerManager().SetTimer(CinemaFreezeTimer,
            FTimerDelegate::CreateUObject(this,
                &UTMOPCinemaSeatComponent::FinishCinemaPoseFreeze,
                TWeakObjectPtr<ATMOPHistoricalAgent>(Agent)),
            FMath::Max(0.05f, CinemaFreezeDelaySeconds), false);
    }
    return true;
}''', 'seat.cpp sitting end')
    text = insert_once(text,
        '''bool UTMOPCinemaSeatComponent::StandAgent(ATMOPHistoricalAgent* Agent)
{
    if (!IsValid(Agent) || OccupyingAgent != Agent) return false;
    Agent->DetachFromActor''',
        '''bool UTMOPCinemaSeatComponent::StandAgent(ATMOPHistoricalAgent* Agent)
{
    if (!IsValid(Agent) || OccupyingAgent != Agent) return false;
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(CinemaFreezeTimer);
    RestoreCinemaAnimation(Agent);
    Agent->DetachFromActor''', 'seat.cpp StandAgent start')
    text += '''
// TMOP Grand static-audience optimisation. This never changes the historical
// clock, seat ownership or per-person event schedule.
void UTMOPCinemaSeatComponent::FinishCinemaPoseFreeze(
    TWeakObjectPtr<ATMOPHistoricalAgent> ExpectedAgent)
{
    ATMOPHistoricalAgent* Agent = ExpectedAgent.Get();
    if (!IsValid(Agent) || OccupyingAgent != Agent ||
        Agent->ActivityState != ETMOPAgentActivityState::Seated) return;

    UTMOPAnimationStateComponent* AnimationState =
        Agent->FindComponentByClass<UTMOPAnimationStateComponent>();
    if (!IsValid(AnimationState) || !IsValid(Agent->CharacterAppearance)) return;
    // Playback scrubbing restores seat ownership directly, not via SeatAgent.
    // Rebuild only the HEAD gaze in that case, never the recorded root transform.
    if (!AnimationState->bCinemaLookActive && bAimGrandAudienceAtScreen)
    {
        AActor* Screen = CinemaScreenTarget.Get();
        if (!IsValid(Screen))
        {
            Screen = FindGrandScreenTarget(GetWorld());
            if (IsValid(Screen)) CinemaScreenTarget = Screen;
        }
        if (IsValid(Screen))
        {
            const FVector Eye = Agent->GetActorLocation() +
                FVector(0.0f, 0.0f, Agent->BaseEyeHeight);
            const FVector ToScreen = Screen->GetActorLocation() - Eye;
            if (!ToScreen.IsNearlyZero())
            {
                const FRotator Desired = ToScreen.Rotation();
                const float LookYaw = FMath::Clamp(
                    FMath::FindDeltaAngleDegrees(
                        Agent->GetActorRotation().Yaw, Desired.Yaw),
                    -Agent->MaximumSeatedSocialLookYaw,
                    Agent->MaximumSeatedSocialLookYaw);
                AnimationState->SetCinemaLookOverride(true, LookYaw,
                    FMath::Clamp(Desired.Pitch,
                        -Agent->MaximumSocialLookPitch,
                        Agent->MaximumSocialLookPitch));
            }
        }
    }
    AnimationState->bCinemaPoseFrozen = true;
    Agent->CharacterAppearance->ApplyAnimationTickLOD(0.0f, false);
}

void UTMOPCinemaSeatComponent::RestoreCinemaAnimation(ATMOPHistoricalAgent* Agent)
{
    if (!IsValid(Agent)) return;
    UTMOPAnimationStateComponent* AnimationState =
        Agent->FindComponentByClass<UTMOPAnimationStateComponent>();
    if (!IsValid(AnimationState)) return;
    const bool bWasFrozen = AnimationState->bCinemaPoseFrozen;
    AnimationState->bCinemaPoseFrozen = false;
    AnimationState->SetCinemaLookOverride(false);
    if (bWasFrozen && IsValid(Agent->CharacterAppearance))
        Agent->CharacterAppearance->ApplyAnimationTickLOD(0.0f, true);
}

void UTMOPCinemaSeatComponent::RestoreHistoricalOccupant(
    ATMOPHistoricalAgent* Agent)
{
    // Restore *metadata* for tape playback; do not move the character or
    // overwrite its baked root transform when the timeline is dragged.
    if (OccupyingAgent == Agent) return;
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(CinemaFreezeTimer);
    RestoreCinemaAnimation(OccupyingAgent);
    OccupyingAgent = Agent;
    if (IsValid(Agent) && bFreezeGrandAudiencePose &&
        VenueId == FName(TEXT("PLACE_GRAND")) && GetWorld())
    {
        // Defer until playback has restored all poses and activity states.
        GetWorld()->GetTimerManager().SetTimer(CinemaFreezeTimer,
            FTimerDelegate::CreateUObject(this,
                &UTMOPCinemaSeatComponent::FinishCinemaPoseFreeze,
                TWeakObjectPtr<ATMOPHistoricalAgent>(Agent)),
            FMath::Max(0.05f, CinemaFreezeDelaySeconds), false);
    }
}
'''
    return text


def patch_animation_h(text: str) -> str:
    text = insert_once(text,
        '''    UPROPERTY(BlueprintReadOnly, Category="TMOP|Animation|Social")
    float SocialLookAlpha = 0.0f;''',
        '''    UPROPERTY(BlueprintReadOnly, Category="TMOP|Animation|Social")
    float SocialLookAlpha = 0.0f;

    /** Prevent Grand's LOD manager from re-enabling a frozen spectator pose. */
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Animation|Cinema")
    bool bCinemaPoseFrozen = false;

    /** Static gaze overrides social-look while silently watching the screen. */
    UPROPERTY(BlueprintReadOnly, Category="TMOP|Animation|Cinema")
    bool bCinemaLookActive = false;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Animation|Cinema")
    float CinemaLookYaw = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category="TMOP|Animation|Cinema")
    float CinemaLookPitch = 0.0f;''', 'anim.h gaze fields')
    text = insert_once(text,
        '''    UFUNCTION(BlueprintCallable, Category="TMOP|Animation")
    void SetAutomaticStateDerivation(bool bEnabled);''',
        '''    UFUNCTION(BlueprintCallable, Category="TMOP|Animation")
    void SetAutomaticStateDerivation(bool bEnabled);

    UFUNCTION(BlueprintCallable, Category="TMOP|Animation|Cinema")
    void SetCinemaLookOverride(bool bActive, float Yaw = 0.0f,
        float Pitch = 0.0f);''', 'anim.h look setter')
    return text


def patch_animation_cpp(text: str) -> str:
    text = insert_once(text,
        '''    SocialLookYaw = Agent->SocialLookYaw;
    SocialLookPitch = Agent->SocialLookPitch;
    SocialLookAlpha = Agent->SocialLookAlpha;''',
        '''    // A spectator can gaze at a fixed point without keeping the
    // entire HistoricalAgent social-focus Tick alive each frame.
    const bool bUseCinemaLook = bCinemaLookActive &&
        !Agent->IsDialogueFocused() && !Agent->IsAutomaticSpeechVisible();
    SocialLookYaw = bUseCinemaLook ? CinemaLookYaw : Agent->SocialLookYaw;
    SocialLookPitch = bUseCinemaLook ? CinemaLookPitch : Agent->SocialLookPitch;
    SocialLookAlpha = bUseCinemaLook ? 1.0f : Agent->SocialLookAlpha;''', 'anim.cpp look calculation')
    text += '''
void UTMOPAnimationStateComponent::SetCinemaLookOverride(
    const bool bActive, const float Yaw, const float Pitch)
{
    bCinemaLookActive = bActive;
    CinemaLookYaw = bActive ? Yaw : 0.0f;
    CinemaLookPitch = bActive ? Pitch : 0.0f;
    SocialLookYaw = bActive ? Yaw : 0.0f;
    SocialLookPitch = bActive ? Pitch : 0.0f;
    SocialLookAlpha = bActive ? 1.0f : 0.0f;
}
'''
    return text


def patch_appearance_cpp(text: str) -> str:
    text = insert_once(text,
        '#include "Animation/AnimInstance.h"',
        '#include "Animation/AnimInstance.h"\n#include "Animation/TMOPAnimationStateComponent.h"', 'appearance includes')
    text = insert_once(text,
        '''    const bool bTickActiveMeshes = !bEnableDistanceBasedAnimationLOD ||
        bAllowAnimationTick || bHybridHeadActive;''',
        '''    // Seated Grand patrons have already evaluated their seated pose
    // and screen gaze; do not let the 0.25s LOD pass restart the AnimBP.
    // Dialogue and explicit reactions remain live. Hybrid heads use
    // their existing special policy until their freeze path is benchmarked.
    const UTMOPAnimationStateComponent* CinemaState =
        Agent->FindComponentByClass<UTMOPAnimationStateComponent>();
    // The usual seated animation could itself be a looping montage.
    // Only actual dialogue, speech and explicit reactions override freezing.
    const bool bHasCriticalCinemaAction =
        Agent->IsDialogueFocused() || Agent->IsAutomaticSpeechVisible() ||
        (IsValid(CinemaState) &&
         CinemaState->ActiveReaction != ETMOPAnimReaction::None);
    const bool bFreezeCinemaMesh = IsValid(CinemaState) &&
        CinemaState->bCinemaPoseFrozen &&
        Agent->ActivityState == ETMOPAgentActivityState::Seated &&
        !bHasCriticalCinemaAction && !bHybridHeadActive;
    const bool bTickActiveMeshes = !bFreezeCinemaMesh &&
        (!bEnableDistanceBasedAnimationLOD || bAllowAnimationTick ||
         bHybridHeadActive);''', 'appearance freeze condition')
    return text


def patch_spawner_h(text: str) -> str:
    return insert_once(text,
        '''    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Grand Audience")
    bool bSpawnAutomatically = true;''',
        '''    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Grand Audience")
    bool bSpawnAutomatically = true;

    /** Optional: set once per auditorium, instead of setting every chair. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Grand Audience")
    TObjectPtr<AActor> CinemaScreenTarget = nullptr;''', 'spawner.h screen')


def patch_spawner_cpp(text: str) -> str:
    return insert_once(text,
        '''    if (!IsValid(Seat) || Seat->IsOccupied())
    {
        UE_LOG(LogTemp, Warning, TEXT("TMOP audience skipped unavailable seat '%s'."), *SeatId.ToString());
        return nullptr;
    }

    TSubclassOf<ATMOPHistoricalAgent> SpawnClass''',
        '''    if (!IsValid(Seat) || Seat->IsOccupied())
    {
        UE_LOG(LogTemp, Warning, TEXT("TMOP audience skipped unavailable seat '%s'."), *SeatId.ToString());
        return nullptr;
    }
    // One screen target for every audience member spawned by this director.
    if (IsValid(CinemaScreenTarget))
        Seat->CinemaScreenTarget = CinemaScreenTarget;

    TSubclassOf<ATMOPHistoricalAgent> SpawnClass''', 'spawner.cpp screen')


PATCHES = {
    'Public/Venues/TMOPCinemaSeatComponent.h': patch_seat_h,
    'Private/Venues/TMOPCinemaSeatComponent.cpp': patch_seat_cpp,
    'Public/Animation/TMOPAnimationStateComponent.h': patch_animation_h,
    'Private/Animation/TMOPAnimationStateComponent.cpp': patch_animation_cpp,
    'Private/People/TMOPCharacterAppearanceComponent.cpp': patch_appearance_cpp,
    'Public/Venues/TMOPGrandAudienceTestSpawner.h': patch_spawner_h,
    'Private/Venues/TMOPGrandAudienceTestSpawner.cpp': patch_spawner_cpp,
}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('project', type=pathlib.Path,
                        help='Unreal project folder containing Plugins/TMOPEngine')
    parser.add_argument('--dry-run', action='store_true',
                        help='Validate anchors and preview changes; do not write')
    args = parser.parse_args()
    root = args.project.expanduser().resolve() / ROOT
    staged = {}
    for subpath, transform in PATCHES.items():
        path = root / subpath
        if not path.is_file():
            print(f'MISSING: {path}', file=sys.stderr)
            return 2
        source = path.read_text(encoding='utf-8-sig')
        if 'TMOP Grand static-audience optimisation' in source or 'bCinemaPoseFrozen' in source:
            print(f'ALREADY PATCHED? {path}; refusing to patch twice.', file=sys.stderr)
            return 3
        try:
            updated = transform(source)
        except ValueError as exc:
            print(f'SOURCE VERSION MISMATCH: {exc}', file=sys.stderr)
            return 4
        staged[path] = (source, updated)
    print(f'Validated {len(staged)} source files.')
    if args.dry_run:
        print('Dry-run only: nothing changed.')
        return 0
    for path, (old, new) in staged.items():
        backup = path.with_name(path.name + '.tmop-pre-grand-patch.bak')
        if backup.exists():
            print(f'BACKUP EXISTS: {backup}; refusing overwrite.', file=sys.stderr)
            return 5
    for path, (old, new) in staged.items():
        backup = path.with_name(path.name + '.tmop-pre-grand-patch.bak')
        shutil.copy2(path, backup)
        path.write_text(new, encoding='utf-8', newline='\n')
        print(f'UPDATED: {path.relative_to(args.project.expanduser().resolve())}')
    print('Done. Compile C++ in Visual Studio / Unreal Build Tool; editor asset assignment still needed for cinema screen target.')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

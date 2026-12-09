#include "Optimization/TMOPGrandAudienceFreezeSubsystem.h"

#include "Agents/TMOPHistoricalAgent.h"
#include "Animation/TMOPAnimationStateComponent.h"
#include "Animation/TMOPAnimationTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Crc.h"
#include "UObject/UObjectIterator.h"
#include "Venues/TMOPCinemaSeatComponent.h"

namespace
{
// Allows a meaningful before/after benchmark *without recompiling*.
static TAutoConsoleVariable<int32> CVarGrandAudienceFreeze(
    TEXT("tmop.GrandAudienceFreeze"), 1,
    TEXT("1: freeze seated Grand audience animation, 0: original animation."),
    ECVF_Default);

static TAutoConsoleVariable<int32> CVarGrandAudienceLook(
    TEXT("tmop.GrandAudienceScreenLook"), 1,
    TEXT("1: aim Grand audience toward tagged screen point, 0: no screen look."),
    ECVF_Default);

constexpr float RefreshIntervalSeconds = 0.20f;
constexpr float PoseWarmupSeconds = 0.55f;
constexpr double SeatCacheRefreshSeconds = 3.0;
constexpr double ScreenSearchSeconds = 3.0;
const FName GrandVenueId(TEXT("PLACE_GRAND"));
const FName ScreenTag(TEXT("TMOP_GrandScreen"));
}

bool UTMOPGrandAudienceFreezeSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    const UWorld* World = Cast<UWorld>(Outer);
    return Super::ShouldCreateSubsystem(Outer) && IsValid(World) &&
        (World->WorldType == EWorldType::Game ||
         World->WorldType == EWorldType::PIE);
}

TStatId UTMOPGrandAudienceFreezeSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(
        UTMOPGrandAudienceFreezeSubsystem, STATGROUP_Tickables);
}

void UTMOPGrandAudienceFreezeSubsystem::Deinitialize()
{
    for (TPair<TWeakObjectPtr<ATMOPHistoricalAgent>, FSpectator>& Entry :
         ActiveSpectators)
    {
        RestoreSpectator(Entry.Value);
    }
    ActiveSpectators.Reset();
    GrandSeats.Reset();
    CachedCinemaScreen.Reset();
    Super::Deinitialize();
}

void UTMOPGrandAudienceFreezeSubsystem::RefreshSeatCache()
{
    GrandSeats.Reset();
    UWorld* World = GetWorld();
    if (!IsValid(World)) return;

    // A one-time/periodic scan, rather than one world scan per spectator.
    // Covers seats placed in Blueprint Actors as well as native seat actors.
    for (TObjectIterator<UTMOPCinemaSeatComponent> It; It; ++It)
    {
        UTMOPCinemaSeatComponent* Seat = *It;
        if (IsValid(Seat) && Seat->IsRegistered() &&
            Seat->GetWorld() == World && Seat->VenueId == GrandVenueId)
        {
            GrandSeats.Add(Seat);
        }
    }
}

AActor* UTMOPGrandAudienceFreezeSubsystem::FindCinemaScreen()
{
    if (CachedCinemaScreen.IsValid()) return CachedCinemaScreen.Get();
    UWorld* World = GetWorld();
    if (!IsValid(World) || World->GetTimeSeconds() < NextScreenSearchSeconds)
        return nullptr;

    NextScreenSearchSeconds = World->GetTimeSeconds() + ScreenSearchSeconds;
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        AActor* Actor = *It;
        if (IsValid(Actor) && Actor->ActorHasTag(ScreenTag))
        {
            CachedCinemaScreen = Actor;
            return Actor;
        }
    }
    return nullptr;
}

void UTMOPGrandAudienceFreezeSubsystem::SetFrozen(
    FSpectator& Spectator, const bool bFrozen)
{
    ATMOPHistoricalAgent* Agent = Spectator.Agent.Get();
    if (!IsValid(Agent)) return;
    if (Spectator.bFrozen == bFrozen) return;

    if (bFrozen)
    {
        Spectator.Meshes.Reset();
        TArray<USkeletalMeshComponent*> Meshes;
        Agent->GetComponents<USkeletalMeshComponent>(Meshes);
        for (USkeletalMeshComponent* Mesh : Meshes)
        {
            if (!IsValid(Mesh) || Mesh->GetSkeletalMeshAsset() == nullptr)
                continue;
            FPausedMesh Saved;
            Saved.Mesh = Mesh;
            Saved.SourceAsset = Mesh->GetSkeletalMeshAsset();
            Saved.bWasPaused = Mesh->bPauseAnims;
            Spectator.Meshes.Add(Saved);
            // bPauseAnims is independent of SetComponentTickEnabled. The
            // existing TMOPAnimationLODSubsystem can continue its regular
            // visibility checks without restarting the seated loop graph.
            Mesh->bPauseAnims = true;
        }
    }
    else
    {
        for (const FPausedMesh& Saved : Spectator.Meshes)
        {
            if (USkeletalMeshComponent* Mesh = Saved.Mesh.Get())
                Mesh->bPauseAnims = Saved.bWasPaused;
        }
        Spectator.Meshes.Reset();
    }
    Spectator.bFrozen = bFrozen;
}

void UTMOPGrandAudienceFreezeSubsystem::RestoreSpectator(FSpectator& Spectator)
{
    SetFrozen(Spectator, false);
    ATMOPHistoricalAgent* Agent = Spectator.Agent.Get();
    if (!IsValid(Agent)) return;

    if (UTMOPAnimationStateComponent* Anim =
        Agent->FindComponentByClass<UTMOPAnimationStateComponent>())
    {
        // StandAgent() has already restored normal automatic derivation.
        // Do not undo that decision when a spectator leaves their seat.
        if (Agent->ActivityState == ETMOPAgentActivityState::Seated)
            Anim->SetAutomaticStateDerivation(
                Spectator.bSavedAutomaticDerivation);
        Anim->SocialLookYaw = Agent->SocialLookYaw;
        Anim->SocialLookPitch = Agent->SocialLookPitch;
        Anim->SocialLookAlpha = Agent->SocialLookAlpha;
    }
}

void UTMOPGrandAudienceFreezeSubsystem::ApplyScreenLook(FSpectator& Spectator)
{
    ATMOPHistoricalAgent* Agent = Spectator.Agent.Get();
    UTMOPCinemaSeatComponent* Seat = Spectator.Seat.Get();
    if (!IsValid(Agent) || !IsValid(Seat)) return;
    UTMOPAnimationStateComponent* Anim =
        Agent->FindComponentByClass<UTMOPAnimationStateComponent>();
    if (!IsValid(Anim)) return;
    AActor* Screen = FindCinemaScreen();
    if (!IsValid(Screen)) return;

    // Stable variation of the watched point across the actual movie screen.
    // The target point's Right vector should run along the screen's width.
    const uint32 Hash = FCrc::StrCrc32(*Seat->SeatId.ToString());
    const float Horizontal =
        (static_cast<float>(Hash % 2001u) / 1000.0f - 1.0f) * 90.0f;
    const float Vertical =
        (static_cast<float>((Hash / 2001u) % 1001u) / 500.0f - 1.0f) * 18.0f;
    const FVector Target = Screen->GetActorLocation() +
        Screen->GetActorRightVector() * Horizontal +
        Screen->GetActorUpVector() * Vertical;

    FVector Eye = Agent->GetActorLocation() +
        FVector(0.0f, 0.0f, Agent->BaseEyeHeight);
    if (IsValid(Agent->BodyMesh) &&
        Agent->BodyMesh->DoesSocketExist(FName(TEXT("head"))))
    {
        Eye = Agent->BodyMesh->GetSocketLocation(FName(TEXT("head")));
    }
    const FVector Direction = Target - Eye;
    if (Direction.IsNearlyZero()) return;

    const FRotator Desired = Direction.Rotation();
    const float RelativeYaw = FMath::FindDeltaAngleDegrees(
        Agent->GetActorRotation().Yaw, Desired.Yaw);
    const float RelativePitch = FMath::FindDeltaAngleDegrees(
        Agent->GetActorRotation().Pitch, Desired.Pitch);

    // Keep the entire seated actor on the authored chair transform. An AnimBP
    // head/neck (or upper-spine) ModifyBone chain consumes these SocialLook
    // values. No additional per-frame look-at evaluations are needed.
    Anim->SetPostureOverride(ETMOPAnimPosture::Sitting);
    Anim->SocialLookYaw = FMath::Clamp(
        RelativeYaw, -Agent->MaximumSeatedSocialLookYaw,
        Agent->MaximumSeatedSocialLookYaw);
    Anim->SocialLookPitch = FMath::Clamp(
        RelativePitch, -Agent->MaximumSocialLookPitch,
        Agent->MaximumSocialLookPitch);
    Anim->SocialLookAlpha = 1.0f;
    Spectator.bLookApplied = true;
}

void UTMOPGrandAudienceFreezeSubsystem::UpdateSpectator(
    FSpectator& Spectator, const double NowSeconds)
{
    ATMOPHistoricalAgent* Agent = Spectator.Agent.Get();
    if (!IsValid(Agent)) return;
    UTMOPAnimationStateComponent* Anim =
        Agent->FindComponentByClass<UTMOPAnimationStateComponent>();
    if (!IsValid(Anim)) return;

    // If clothing or hair was replaced after seating, let the new meshes
    // evaluate the seated pose before freezing again.
    if (Spectator.bFrozen)
    {
        bool bAppearanceChanged = false;
        for (const FPausedMesh& Saved : Spectator.Meshes)
        {
            USkeletalMeshComponent* Mesh = Saved.Mesh.Get();
            if (IsValid(Mesh) &&
                Mesh->GetSkeletalMeshAsset() != Saved.SourceAsset.Get())
            {
                bAppearanceChanged = true;
                break;
            }
        }
        if (bAppearanceChanged)
        {
            SetFrozen(Spectator, false);
            Spectator.ReadyToFreezeAt = NowSeconds + PoseWarmupSeconds;
            Spectator.bLookApplied = false;
        }
    }

    const bool bCritical = Agent->IsDialogueFocused() ||
        Agent->IsAutomaticSpeechVisible() ||
        (IsValid(Anim) && Anim->ActiveReaction != ETMOPAnimReaction::None);

    if (bCritical)
    {
        // Dialogue/reactions take priority. Preserve the existing head look.
        SetFrozen(Spectator, false);
        if (IsValid(Anim)) Anim->SetAutomaticStateDerivation(true);
        Spectator.bLookApplied = false;
        Spectator.ReadyToFreezeAt = NowSeconds + PoseWarmupSeconds;
        return;
    }

    const bool bScreenLookEnabled =
        CVarGrandAudienceLook.GetValueOnGameThread() != 0;
    if (!bScreenLookEnabled && Spectator.bLookApplied)
    {
        SetFrozen(Spectator, false);
        Anim->SetAutomaticStateDerivation(true);
        Anim->SocialLookYaw = Agent->SocialLookYaw;
        Anim->SocialLookPitch = Agent->SocialLookPitch;
        Anim->SocialLookAlpha = Agent->SocialLookAlpha;
        Spectator.bLookApplied = false;
        Spectator.ReadyToFreezeAt = NowSeconds + PoseWarmupSeconds;
    }
    else if (bScreenLookEnabled && !Spectator.bLookApplied)
    {
        // A TargetPoint may be loaded after the first audience frame. If
        // that happens, unfreeze long enough to evaluate the new head pose.
        if (Spectator.bFrozen && IsValid(FindCinemaScreen()))
        {
            SetFrozen(Spectator, false);
            Spectator.ReadyToFreezeAt = NowSeconds + PoseWarmupSeconds;
        }
        ApplyScreenLook(Spectator);
    }

    if (CVarGrandAudienceFreeze.GetValueOnGameThread() == 0)
    {
        SetFrozen(Spectator, false);
        return;
    }

    if (!Spectator.bFrozen && NowSeconds >= Spectator.ReadyToFreezeAt)
        SetFrozen(Spectator, true);
}

void UTMOPGrandAudienceFreezeSubsystem::Tick(float DeltaSeconds)
{
    TickAccumulatedSeconds += FMath::Max(0.0f, DeltaSeconds);
    if (TickAccumulatedSeconds < RefreshIntervalSeconds) return;
    TickAccumulatedSeconds = 0.0f;

    UWorld* World = GetWorld();
    if (!IsValid(World)) return;
    const double Now = World->GetTimeSeconds();
    if (GrandSeats.IsEmpty() || Now >= NextSeatRefreshSeconds)
    {
        RefreshSeatCache();
        NextSeatRefreshSeconds = Now + SeatCacheRefreshSeconds;
    }

    TSet<TWeakObjectPtr<ATMOPHistoricalAgent>> CurrentlySeated;
    for (const TWeakObjectPtr<UTMOPCinemaSeatComponent>& WeakSeat : GrandSeats)
    {
        UTMOPCinemaSeatComponent* Seat = WeakSeat.Get();
        if (!IsValid(Seat)) continue;
        ATMOPHistoricalAgent* Agent = Seat->GetOccupyingAgent();
        if (!IsValid(Agent) || Agent->IsActorBeingDestroyed() ||
            Agent->ActivityState != ETMOPAgentActivityState::Seated)
            continue;

        const TWeakObjectPtr<ATMOPHistoricalAgent> AgentKey(Agent);
        CurrentlySeated.Add(AgentKey);
        FSpectator* State = ActiveSpectators.Find(AgentKey);
        if (State && State->Seat.Get() != Seat)
        {
            RestoreSpectator(*State);
            ActiveSpectators.Remove(AgentKey);
            State = nullptr;
        }
        if (!State)
        {
            FSpectator NewState;
            NewState.Agent = Agent;
            NewState.Seat = Seat;
            NewState.ReadyToFreezeAt = Now + PoseWarmupSeconds;
            if (UTMOPAnimationStateComponent* Anim =
                Agent->FindComponentByClass<UTMOPAnimationStateComponent>())
            {
                NewState.bSavedAutomaticDerivation =
                    Anim->bDerivePostureAndMovementFromAgent;
            }
            ActiveSpectators.Add(AgentKey, MoveTemp(NewState));
            State = ActiveSpectators.Find(AgentKey);
        }
        if (State) UpdateSpectator(*State, Now);
    }

    for (auto It = ActiveSpectators.CreateIterator(); It; ++It)
    {
        if (!CurrentlySeated.Contains(It.Key()))
        {
            RestoreSpectator(It.Value());
            It.RemoveCurrent();
        }
    }
}

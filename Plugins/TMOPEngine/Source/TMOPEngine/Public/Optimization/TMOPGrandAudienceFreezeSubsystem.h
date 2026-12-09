#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TMOPGrandAudienceFreezeSubsystem.generated.h"

class AActor;
class ATMOPHistoricalAgent;
class UTMOPCinemaSeatComponent;
class USkeletalMeshComponent;
class USkeletalMesh;

/**
 * Automatically reduces animation work for spectators who occupy Grand cinema
 * seats.  No Blueprint hookup is required: the WorldSubsystem discovers the
 * existing UTMOPCinemaSeatComponent instances in Game / PIE worlds.
 *
 * The historical NPC actor, timetable and seat ownership are left intact.
 * Only their *visual* skeletal animation is paused.  Playback seeks, dialogue
 * and stand-up transitions are restored by reconciling seat state periodically.
 */
UCLASS()
class TMOPENGINE_API UTMOPGrandAudienceFreezeSubsystem final
    : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Tick(float DeltaSeconds) override;
    virtual TStatId GetStatId() const override;
    virtual void Deinitialize() override;

private:
    struct FPausedMesh
    {
        TWeakObjectPtr<USkeletalMeshComponent> Mesh;
        TWeakObjectPtr<USkeletalMesh> SourceAsset;
        bool bWasPaused = false;
    };

    struct FSpectator
    {
        TWeakObjectPtr<ATMOPHistoricalAgent> Agent;
        TWeakObjectPtr<UTMOPCinemaSeatComponent> Seat;
        TArray<FPausedMesh> Meshes;
        double ReadyToFreezeAt = 0.0;
        bool bFrozen = false;
        bool bLookApplied = false;
        bool bSavedAutomaticDerivation = false;
    };

    void RefreshSeatCache();
    void UpdateSpectator(FSpectator& Spectator, double NowSeconds);
    void SetFrozen(FSpectator& Spectator, bool bFrozen);
    void RestoreSpectator(FSpectator& Spectator);
    void ApplyScreenLook(FSpectator& Spectator);
    AActor* FindCinemaScreen();

    TArray<TWeakObjectPtr<UTMOPCinemaSeatComponent>> GrandSeats;
    TMap<TWeakObjectPtr<ATMOPHistoricalAgent>, FSpectator> ActiveSpectators;
    TWeakObjectPtr<AActor> CachedCinemaScreen;
    double NextSeatRefreshSeconds = 0.0;
    double NextScreenSearchSeconds = 0.0;
    float TickAccumulatedSeconds = 0.0f;
};

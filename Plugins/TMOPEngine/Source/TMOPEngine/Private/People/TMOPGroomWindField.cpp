#include "People/TMOPGroomWindField.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GroomComponent.h"
#include "GroomAssetPhysics.h"

ATMOPGroomWindField::ATMOPGroomWindField()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    PrimaryActorTick.TickInterval = 0.10f;
}

void ATMOPGroomWindField::BeginPlay()
{
    Super::BeginPlay();
    RandomStream.Initialize(RandomSeed);
    RunningSeconds = 0.0f;
    bGustActive = false;
    bWarnedAboutOverride = false;
    SetActorTickInterval(FMath::Clamp(WindUpdateIntervalSeconds, 0.05f, 1.0f));
    NextGustSeconds = RandomStream.FRandRange(3.0f,
        FMath::Max(3.1f, AverageGustGapSeconds));
}

void ATMOPGroomWindField::StartGust()
{
    bGustActive = true;
    GustStartSeconds = RunningSeconds;
    GustDurationSeconds = FMath::Max(0.5f, AverageGustDurationSeconds) *
        RandomStream.FRandRange(0.65f, 1.35f);
    GustAmplitude = FMath::Max(0.0f, GustAdditionalSpeedCmPerSec) *
        RandomStream.FRandRange(0.55f, 1.0f);
}

void ATMOPGroomWindField::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    RunningSeconds += FMath::Max(0.0f, DeltaSeconds);

    // Disabling the actor produces zero wind without touching the simulation.
    if (!bEnableWind)
    {
        CurrentAirVelocity = FVector::ZeroVector;
        UpdatePlayerGrooms(CurrentAirVelocity);
        return;
    }

    if (bGustActive && RunningSeconds >= GustStartSeconds + GustDurationSeconds)
    {
        bGustActive = false;
        NextGustSeconds = RunningSeconds + FMath::Max(3.0f,
            AverageGustGapSeconds * RandomStream.FRandRange(0.6f, 1.4f));
    }
    if (!bGustActive && RunningSeconds >= NextGustSeconds)
        StartGust();

    // A rounded sinusoidal pulse has zero slope at both ends (no wind jumps).
    float GustEnvelope = 0.0f;
    if (bGustActive)
    {
        const float Phase = FMath::Clamp(
            (RunningSeconds - GustStartSeconds) / GustDurationSeconds,
            0.0f, 1.0f);
        const float Pulse = FMath::Sin(PI * Phase);
        GustEnvelope = Pulse * Pulse;
    }

    const float SlowNoise = FMath::PerlinNoise1D(RunningSeconds * 0.065f);
    const float Background = FMath::Max(0.0f, BaseAirSpeedCmPerSec) *
        FMath::Clamp(1.0f + SlowNoise * 0.16f, 0.7f, 1.3f);
    const float WindSpeed = Background + GustAmplitude * GustEnvelope;

    const float DirectionNoise = FMath::PerlinNoise1D(61.0f + RunningSeconds * 0.043f);
    const float Yaw = DirectionNoise * DirectionDriftDegrees;
    const FVector BaseDirection = WindDirection.GetSafeNormal();
    const FVector Direction = FRotator(0.0f, Yaw, 0.0f).RotateVector(BaseDirection);
    CurrentAirVelocity = Direction * WindSpeed;
    UpdatePlayerGrooms(CurrentAirVelocity);
}

void ATMOPGroomWindField::UpdatePlayerGrooms(const FVector& AirVelocity)
{
    UWorld* World = GetWorld();
    if (!IsValid(World)) return;

    // Scope strictly to locally controlled players. Does not touch historical NPCs.
    for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();
        if (!IsValid(PC) || !PC->IsLocalController()) continue;
        APawn* Pawn = PC->GetPawn();
        if (!IsValid(Pawn)) continue;

        TArray<UGroomComponent*> Grooms;
        Pawn->GetComponents<UGroomComponent>(Grooms);
        for (UGroomComponent* Groom : Grooms)
        {
            if (!IsValid(Groom) || Groom->GetFName() != TEXT("TMOP_AppearanceGroom") ||
                !IsValid(Groom->GroomAsset) || !Groom->IsVisible())
                continue;

            // This should already be true in the working player Groom fix.
            // Never enable an override here, which could overwrite/reset physics.
            if (!Groom->SimulationSettings.bOverrideSettings)
            {
                if (!bWarnedAboutOverride)
                {
                    UE_LOG(LogTemp, Warning, TEXT(
                        "TMOP Groom Wind: %s has Override Settings disabled. "
                        "Enable it in the existing Groom setup before using wind."),
                        *Pawn->GetName());
                    bWarnedAboutOverride = true;
                }
                continue;
            }

            // This is the *only* Groom property changed by this actor.
            // No SetGroomAsset, SetEnableSimulation, SetRelativeTransform,
            // AttachToComponent, or UpdateHairSimulation calls.
            Groom->SimulationSettings.ExternalForces.AirVelocity = AirVelocity;
        }
    }
}

void ATMOPGroomWindField::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Leaving a streamed level should not leave its last gust on a player.
    CurrentAirVelocity = FVector::ZeroVector;
    UpdatePlayerGrooms(CurrentAirVelocity);
    Super::EndPlay(EndPlayReason);
}

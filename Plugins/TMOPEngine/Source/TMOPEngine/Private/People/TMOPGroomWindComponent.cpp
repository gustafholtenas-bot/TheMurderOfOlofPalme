#include "People/TMOPGroomWindComponent.h"
#include "People/TMOPGroomWindSettings.h"
#include "GroomComponent.h"
#include "GroomAssetPhysics.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

UTMOPGroomWindComponent::UTMOPGroomWindComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.20f;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UTMOPGroomWindComponent::SetTargetGroom(UGroomComponent* InTarget)
{
    if (TargetGroom == InTarget) return;
    TargetGroom = InTarget;
    const UTMOPGroomWindSettings* Settings = GetDefault<UTMOPGroomWindSettings>();
    PrimaryComponentTick.TickInterval = Settings
        ? FMath::Clamp(Settings->UpdateIntervalSeconds, 0.05f, 1.0f) : 0.20f;
    SetComponentTickEnabled(IsValid(TargetGroom));
    if (IsValid(TargetGroom))
    {
        // Deterministic per-character variation, without changing hair offsets.
        InitialPhase = static_cast<float>(GetTypeHash(GetOwner()->GetFName()) % 1000) * 0.006283185f;
        WindTime = 0.0f;
    }
}

void UTMOPGroomWindComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!IsValid(TargetGroom) || !IsValid(TargetGroom->GroomAsset)) return;
    const APawn* Pawn = Cast<APawn>(GetOwner());
    const APlayerController* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
    if (!Controller || !Controller->IsLocalController()) return;

    const UTMOPGroomWindSettings* Settings = GetDefault<UTMOPGroomWindSettings>();
    if (!Settings) return;
    WindTime += FMath::Max(0.f, DeltaTime);

    FVector Velocity = FVector::ZeroVector;
    if (Settings->bEnableGroomWind)
    {
        const float Period = FMath::Max(5.f, Settings->AverageGustPeriodSeconds);
        const float T = WindTime + InitialPhase * 10.f;
        // Smooth, irregular gusts: a narrow pulse superimposed on slow noise.
        const float Pulse = FMath::Pow(FMath::Clamp(
            0.5f + 0.5f * FMath::Sin(2.f * PI * T / Period +
                0.55f * FMath::Sin(2.f * PI * T / (Period * 2.31f))), 0.f, 1.f), 7.f);
        const float SlowVariation = 0.5f + 0.5f * FMath::PerlinNoise1D(T * 0.07f);
        const float Speed = FMath::Max(0.f, Settings->BaseAirSpeedCmPerSec) *
            (0.75f + 0.5f * SlowVariation) +
            FMath::Max(0.f, Settings->MaxGustAdditionalSpeedCmPerSec) * Pulse;
        const FVector Direction = Settings->WorldWindDirection.GetSafeNormal();
        const float SideSway = 0.10f * FMath::Sin(T * 0.31f);
        Velocity = (Direction + FVector(-Direction.Y, Direction.X, 0.f) * SideSway).GetSafeNormal() * Speed;
    }

    // Runtime wind is an optional, low-cost experimental force update.
    // CRITICAL: Do NOT call UpdateHairSimulation() every 0.2 seconds. That
    // refreshes the Niagara hair components repeatedly and can cause visible
    // lag/jerks relative to the animated head. The Groom's own solver tick is
    // responsible for advancing simulation. If this engine build does not
    // propagate live AirVelocity edits, initial background wind still works;
    // gust refresh needs a separate validated Niagara interface implementation.
    TargetGroom->SimulationSettings.ExternalForces.AirVelocity = Velocity;
}

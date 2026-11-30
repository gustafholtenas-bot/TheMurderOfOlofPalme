#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TMOPGroomWindField.generated.h"

/**
 * Optional, level-placed wind controller for locally controlled player Grooms.
 * ONLY writes SimulationSettings.ExternalForces.AirVelocity.
 * Never attaches, changes a Groom asset, resets physics or updates Niagara.
 */
UCLASS(Blueprintable, BlueprintType)
class TMOPENGINE_API ATMOPGroomWindField : public AActor
{
    GENERATED_BODY()

public:
    ATMOPGroomWindField();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Groom Wind")
    bool bEnableWind = true;

    /** World-space direction. E.g. (1,0,0) blows in +X. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Groom Wind")
    FVector WindDirection = FVector(1.0, 0.25, 0.0);

    /** Calm background air movement, cm/s. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Groom Wind", meta=(ClampMin="0.0", UIMin="0.0", UIMax="180.0"))
    float BaseAirSpeedCmPerSec = 18.0f;

    /** Additional air speed at the peak of a gust, cm/s. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Groom Wind", meta=(ClampMin="0.0", UIMin="0.0", UIMax="250.0"))
    float GustAdditionalSpeedCmPerSec = 85.0f;

    /** Average delay between gusts; actual delay is randomized. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Groom Wind", meta=(ClampMin="3.0", UIMin="8.0", UIMax="90.0"))
    float AverageGustGapSeconds = 26.0f;

    /** Average duration of a single gust. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Groom Wind", meta=(ClampMin="0.5", UIMin="1.0", UIMax="15.0"))
    float AverageGustDurationSeconds = 5.0f;

    /** Slow wind-direction drift, in degrees. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Groom Wind", meta=(ClampMin="0.0", UIMin="0.0", UIMax="45.0"))
    float DirectionDriftDegrees = 8.0f;

    /** Only wind values are updated; Niagara simulation is never restarted. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Groom Wind", meta=(ClampMin="0.05", ClampMax="1.0"))
    float WindUpdateIntervalSeconds = 0.10f;

    /** Repeatable gust sequence. Different seed creates different weather. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TMOP|Groom Wind")
    int32 RandomSeed = 1986;

    /** Inspect in PIE to see what the wind controller is currently sending. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="TMOP|Groom Wind|Debug")
    FVector CurrentAirVelocity = FVector::ZeroVector;

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    FRandomStream RandomStream;
    float RunningSeconds = 0.0f;
    float NextGustSeconds = 0.0f;
    float GustStartSeconds = 0.0f;
    float GustDurationSeconds = 0.0f;
    float GustAmplitude = 0.0f;
    bool bGustActive = false;
    bool bWarnedAboutOverride = false;

    void StartGust();
    void UpdatePlayerGrooms(const FVector& AirVelocity);
};

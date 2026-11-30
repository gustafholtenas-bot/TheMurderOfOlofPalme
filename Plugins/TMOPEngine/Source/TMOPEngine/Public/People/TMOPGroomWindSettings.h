#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "TMOPGroomWindSettings.generated.h"

/** Global controls for occasional gentle wind gusts affecting local-player Groom hair. */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="TMOP Groom Wind"))
class TMOPENGINE_API UTMOPGroomWindSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

    UPROPERTY(EditAnywhere, Config, Category="Wind")
    bool bEnableGroomWind = true;

    UPROPERTY(EditAnywhere, Config, Category="Wind", meta=(ClampMin="0.0", UIMin="0.0", UIMax="200.0"))
    float BaseAirSpeedCmPerSec = 18.0f;

    UPROPERTY(EditAnywhere, Config, Category="Wind", meta=(ClampMin="0.0", UIMin="0.0", UIMax="300.0"))
    float MaxGustAdditionalSpeedCmPerSec = 85.0f;

    UPROPERTY(EditAnywhere, Config, Category="Wind", meta=(ClampMin="5.0", UIMin="10.0", UIMax="90.0"))
    float AverageGustPeriodSeconds = 32.0f;

    UPROPERTY(EditAnywhere, Config, Category="Wind")
    FVector WorldWindDirection = FVector(1.0, 0.25, 0.0);

    /** How often to send a new wind vector to the Groom solver. */
    UPROPERTY(EditAnywhere, Config, Category="Wind", meta=(ClampMin="0.05", ClampMax="1.0"))
    float UpdateIntervalSeconds = 0.20f;
};

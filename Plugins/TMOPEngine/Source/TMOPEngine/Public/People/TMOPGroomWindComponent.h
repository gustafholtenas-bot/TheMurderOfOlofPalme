#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TMOPGroomWindComponent.generated.h"

class UGroomComponent;

/** Lightweight wind driver for a single locally controlled player's Groom. */
UCLASS(ClassGroup=(TMOP), meta=(BlueprintSpawnableComponent))
class TMOPENGINE_API UTMOPGroomWindComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UTMOPGroomWindComponent();
    void SetTargetGroom(UGroomComponent* InTarget);
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;
private:
    UPROPERTY(Transient)
    TObjectPtr<UGroomComponent> TargetGroom = nullptr;
    float WindTime = 0.0f;
    float InitialPhase = 0.0f;
};

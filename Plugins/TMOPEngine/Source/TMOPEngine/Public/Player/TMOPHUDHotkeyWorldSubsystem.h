#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TMOPHUDHotkeyWorldSubsystem.generated.h"

/** F10 HUD toggle. Only one reflected class; no separate DeveloperSettings type. */
UCLASS()
class TMOPENGINE_API UTMOPHUDHotkeyWorldSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

private:
    bool bF10WasDown = false;
    bool bHiddenByF10 = false;

    bool IsF10Assigned(class APlayerController* PC) const;
    void SetShortcutHUDHidden(bool bHidden);
};

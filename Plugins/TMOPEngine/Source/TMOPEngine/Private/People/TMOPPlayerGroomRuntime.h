#pragma once

class ACharacter;
class USkeletalMeshComponent;
struct FTMOPPersonProfileRow;
struct FTMOPResolvedAppearance;

/** Runtime-only: invoked from PlayerAppearanceDirector, never from NPC AppearanceComponent. */
struct FTMOPPlayerGroomRuntime
{
    /** Returns true only when an actual Groom component has been installed. */
    static bool Apply(ACharacter* Player, USkeletalMeshComponent* Body,
        const FTMOPPersonProfileRow& Profile,
        const FTMOPResolvedAppearance& Resolved,
        int32 LocalPlayerIndex);
    static void Clear(ACharacter* Player);
};

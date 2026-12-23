#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ArcLandingProtection.generated.h"

class AFGCharacterPlayer;

// A single use of the launcher. Its lifetime follows the passenger, not the pad.
UCLASS(Transient)
class UArcLandingProtection final : public UActorComponent
{
    GENERATED_BODY()
public:
    static void Arm(AFGCharacterPlayer* Player);
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UFUNCTION() void MovementChanged(ACharacter* Character, EMovementMode PreviousMode, uint8 PreviousCustomMode);
    UFUNCTION() void OnDeath(AActor* Actor);
    void CheckFlight();
};

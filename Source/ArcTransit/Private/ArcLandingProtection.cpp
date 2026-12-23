#include "ArcLandingProtection.h"
#include "ArcCommon.h"
#include "FGCharacterPlayer.h"
#include "FGCharacterMovementComponent.h"
#include "FGHealthComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UArcLandingProtection::Arm(AFGCharacterPlayer* Player)
{
    auto* Health=Player->GetHealthComponent();
    const auto FallType=Player->GetFallDamageDamageType();
    if(!Health||!FallType||Health->IsDead()){
        UE_LOG(LogArcTransit,Warning,TEXT("No fall damage type or live health component for this flight"));
        return;
    }
    if(Player->FindComponentByClass<UArcLandingProtection>())return;
    auto* Guard=NewObject<UArcLandingProtection>(Player,NAME_None,RF_Transient);
    Guard->RegisterComponent();
    FDamageModifier Modifier;
    Modifier.AppliedBy=Guard;
    Modifier.DamageType=FallType;
    Modifier.DamageModifierType=DMT_Multiplicative;
    Modifier.DamageModifier=0.f;
    Health->AddDamageModifier(Modifier);
    Player->MovementModeChangedDelegate.AddDynamic(Guard,&UArcLandingProtection::MovementChanged);
    Health->DeathDelegate.AddDynamic(Guard,&UArcLandingProtection::OnDeath);
    // LaunchCharacter queues its impulse. Disarm if movement never accepted it.
    FTimerHandle Check;
    Player->GetWorldTimerManager().SetTimer(Check,Guard,&UArcLandingProtection::CheckFlight,.2f,false);
}

void UArcLandingProtection::MovementChanged(ACharacter*,EMovementMode,uint8)
{
    // Ground movement resumes after Landed has processed the fall damage.
    CheckFlight();
}

void UArcLandingProtection::CheckFlight()
{
    auto* Player=Cast<AFGCharacterPlayer>(GetOwner());
    auto* Move=Player?Cast<UFGCharacterMovementComponent>(Player->GetCharacterMovement()):nullptr;
    if(!Move||Player->IsDrivingVehicle()||Move->IsMovingOnGround()||Move->IsSwimming()||
       Move->MovementMode==MOVE_None||Move->IsClimbingOnLadder()||Move->IsOnZipline()||Move->IsInHyperPipe())
        DestroyComponent();
}

void UArcLandingProtection::OnDeath(AActor*)
{
    DestroyComponent();
}

void UArcLandingProtection::EndPlay(const EEndPlayReason::Type Reason)
{
    if(auto* Player=Cast<AFGCharacterPlayer>(GetOwner())){
        Player->MovementModeChangedDelegate.RemoveDynamic(this,&UArcLandingProtection::MovementChanged);
        if(auto* Health=Player->GetHealthComponent()){
            Health->DeathDelegate.RemoveDynamic(this,&UArcLandingProtection::OnDeath);
            Health->RemoveDamageModifiersAppliedFromObject(this);
        }
    }
    Super::EndPlay(Reason);
}

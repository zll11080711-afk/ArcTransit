#pragma once
#include "CoreMinimal.h"
#include "Buildables/FGBuildableFactory.h"
#include "Hologram/FGFactoryHologram.h"
#include "ArcPad.generated.h"
class UFGPowerConnectionComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class SArcDestination;
class AFGCharacterPlayer;
class UPointLightComponent;
class UAudioComponent;
class UArcControl;

// Transition timestamps let observers animate without continuous transform RPCs.
USTRUCT()
struct FArcPadMotion
{
    GENERATED_BODY()
    UPROPERTY() uint32 Sequence=0;
    UPROPERTY() bool bOn=false;
    UPROPERTY() uint8 Step=0;
    UPROPERTY() double Began=0.;
    UPROPERTY() float Seconds=0.f;
    UPROPERTY() float Heading=0.f;
    UPROPERTY() float Angle=38.f;
};

UCLASS(NotBlueprintable)
class ARCTRANSIT_API AArcHologram final : public AFGFactoryHologram
{
    GENERATED_BODY()
protected:
    virtual USceneComponent* SetupComponent(USceneComponent* Parent,UActorComponent* Source,const FName& InName,const FName& Joint) override;
};

UCLASS(NotBlueprintable)
class ARCTRANSIT_API AArcPad final : public AFGBuildableFactory
{
    GENERATED_BODY()
public:
    AArcPad();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out)const override;
    virtual void PreRegisterAllComponents() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual bool CanProduce_Implementation() const override{return true;}
    virtual bool IsUseable_Implementation() const override{return false;}
    void Prepare();
    void Cancel();
    // The map passes its selection explicitly. Retain the original direct-launch behaviour.
    bool Choose(const FVector& Point, bool bProtectLanding=false);
    bool Picking() const{return Phase==EStage::Pick;}
    bool Slewing() const{return Phase==EStage::Slew;}
    bool Energized() const;
    FVector Entrance() const{return GetActorTransform().TransformPosition(FVector(0,0,65));}
    TSharedPtr<SArcDestination> Panel;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
    UPROPERTY() TObjectPtr<UFGPowerConnectionComponent> Socket;
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> SocketBase;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Coils;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Lamp;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Corona;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Sparks;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> PulseLight;
    TWeakObjectPtr<AFGCharacterPlayer> Pilot;
    TWeakObjectPtr<APlayerController> Controller;
    enum class EStage:uint8 {Ready,Pick,Slew,Restore};
    EStage Phase=EStage::Ready;
    FTimerHandle Clock;
    FVector Impulse{};
    FRotator CameraAtEntry{};
    double Start=0,Span=0,Rotation=0,Elevation=38,YawNow=0,PitchNow=38;
    bool NeedsExit=false,bWasPowered=false,bHasInput=false,bHasLook=false;
    friend class UArcControl;
    UPROPERTY(ReplicatedUsing=OnRep_Motion) FArcPadMotion Motion;
    // The durable property covers join-in-progress. A brief start event also
    // reaches observers while a newly opened building channel is throttled.
    UFUNCTION() void OnRep_Motion();
    UFUNCTION(NetMulticast,Unreliable) void MulticastCue(const FArcPadMotion& Cue);
    FArcPadMotion Display;
    void Observe(const FArcPadMotion& Cue);
    uint32 Ride=0;
    double RequestAt=-10.;
    bool bProtectOnLaunch=false,bSubmitted=false;
    bool OwnsRide(APlayerController* PC,uint32 Ticket)const;
    bool ValidRider(APlayerController* PC,AFGCharacterPlayer* P)const;
    void Board(APlayerController* PC);
    bool Accept(APlayerController* PC,AFGCharacterPlayer* P,uint32 Ticket);
    void Charge(const FVector& Speed,double Started);
    void ReleaseLocal();
    void Publish();
    void Animate(EStage Step,double Elapsed,double Duration,double Heading,double Slope,bool On);
    double ServerTime()const;
    void Update();
    void SetPeriod(float Rate);
    void Pose(double Heading,double Slope);
    void Glow(double Wave,bool Enabled);
    void Disengage();
    void Home();
    void Depart();
    void Tone(bool Launch);
    TWeakObjectPtr<UAudioComponent> ChargeSound;
    void EndChargeSound();
    void ArcEffect(double Level);
};


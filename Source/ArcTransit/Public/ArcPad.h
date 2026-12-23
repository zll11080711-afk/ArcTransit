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
    bool bProtectOnLaunch=false;
    void Update();
    void SetPeriod(float Rate);
    void Pose(double Heading,double Slope);
    void Glow(double Wave,bool Enabled);
    void Disengage();
    void Home();
    void Depart();
    void Tone(bool Launch);
    void ArcEffect(double Level);
};


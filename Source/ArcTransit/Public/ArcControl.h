#pragma once
#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "Module/GameInstanceModule.h"
#include "ArcControl.generated.h"
class AArcPad;
class AFGCharacterPlayer;

// Only the owning controller can ask for a ride. No pawn, speed, time or
// damage modifier can be supplied by a client.
UCLASS()
class ARCTRANSIT_API UArcControl final : public UFGRemoteCallObject
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) bool bReady=true;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out)const override;
    UFUNCTION(Server,Reliable) void ServerBoard(AArcPad* Pad);
    UFUNCTION(Server,Reliable) void ServerChoose(AArcPad* Pad,uint32 Ticket,FVector2D Target,bool bSafe);
    UFUNCTION(Server,Reliable) void ServerCancel(AArcPad* Pad,uint32 Ticket);
    UFUNCTION(Client,Reliable) void ClientGrant(AArcPad* Pad,uint32 Ticket,AFGCharacterPlayer* Rider);
    UFUNCTION(Client,Reliable) void ClientCharge(AArcPad* Pad,uint32 Ticket,FVector Speed,double Started);
    UFUNCTION(Client,Reliable) void ClientRelease(AArcPad* Pad,uint32 Ticket,AFGCharacterPlayer* Rider,FVector Speed);
};

UCLASS()
class ARCTRANSIT_API UArcInstance final : public UGameInstanceModule
{
    GENERATED_BODY()
public:
    UArcInstance();
};

#include "ArcControl.h"
#include "ArcPad.h"
#include "FGPlayerController.h"
#include "FGCharacterPlayer.h"
#include "Net/UnrealNetwork.h"

UArcInstance::UArcInstance()
{
    bRootModule=true;
    RemoteCallObjects.Add(UArcControl::StaticClass());
}
void UArcControl::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UArcControl,bReady);
}

namespace {
bool Usable(AArcPad* Pad,AFGPlayerController* PC){
    return IsValid(PC)&&IsValid(Pad)&&Pad->HasActorBegunPlay()&&!Pad->IsActorBeingDestroyed()&&
        Pad->GetWorld()==PC->GetWorld()&&Pad->HasAuthority()&&!Pad->GetIsDismantled();
}
}
void UArcControl::ServerBoard_Implementation(AArcPad* Pad){
    auto* PC=GetOwnerPlayerController();
    if(Usable(Pad,PC))Pad->Board(PC);
}
void UArcControl::ServerChoose_Implementation(AArcPad* Pad,uint32 Ticket,FVector2D Target,bool bSafe){
    auto* PC=GetOwnerPlayerController();
    if(Usable(Pad,PC)&&Pad->OwnsRide(PC,Ticket)&&Pad->Picking()){
        if(!Pad->Choose(FVector(Target,0.),bSafe))Pad->Cancel();
    }
}
void UArcControl::ServerCancel_Implementation(AArcPad* Pad,uint32 Ticket){
    auto* PC=GetOwnerPlayerController();
    if(Usable(Pad,PC)&&Pad->OwnsRide(PC,Ticket))Pad->Cancel();
}
void UArcControl::ClientGrant_Implementation(AArcPad* Pad,uint32 Ticket,AFGCharacterPlayer* Rider){
    auto* PC=GetOwnerPlayerController();
    if(!IsValid(Pad)||!IsValid(PC)||!IsValid(Rider)||PC->GetPawn()!=Rider||
       !Pad->Accept(PC,Rider,Ticket)){
        if(IsValid(Pad))ServerCancel(Pad,Ticket);
    }
}
void UArcControl::ClientCharge_Implementation(AArcPad* Pad,uint32 Ticket,FVector Speed,double Started){
    if(IsValid(Pad)&&Pad->OwnsRide(GetOwnerPlayerController(),Ticket)&&Pad->Picking())
        Pad->Charge(Speed,Started);
}
void UArcControl::ClientRelease_Implementation(AArcPad* Pad,uint32 Ticket,AFGCharacterPlayer* Rider,FVector Speed){
    // LaunchCharacter queues the same single impulse for owner prediction and
    // authoritative movement. Simulated proxies only consume normal movement.
    auto* PC=GetOwnerPlayerController();
    if(!IsValid(PC)||!IsValid(Pad)||Pad->HasAuthority()||Ticket!=Pad->Ride)return;
    Pad->ReleaseLocal();
    if(IsValid(Rider)&&PC->GetPawn()==Rider&&!Speed.IsNearlyZero()&&!Speed.ContainsNaN()){
        Rider->LaunchCharacter(Speed,true,true);
        Pad->Tone(true);
    }
}

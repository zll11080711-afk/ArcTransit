#include "ArcPad.h"
#include "ArcControl.h"
#include "FGPlayerController.h"
#include "FGMapFunctionLibrary.h"
#include "FGMinimapCaptureActor.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "ArcCommon.h"
#include "ArcDestination.h"
#include "ArcLandingProtection.h"
#include "ArcTrip.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "FGCharacterPlayer.h"
#include "FGHealthComponent.h"
#include "FGPowerConnectionComponent.h"
#include "FGPowerInfoComponent.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "UObject/UnrealType.h"
#include "FGGameUserSettings.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace {
UStaticMesh* Model(FName N){
    return ATX::Asset<UStaticMesh>(TEXT("SM_")+N.GetPlainNameString());
}
double Ease(double X){X=FMath::Clamp(X,0.,1.);return X*X*(3.-2.*X);}
}
USceneComponent* AArcHologram::SetupComponent(USceneComponent* Parent,UActorComponent* Source,const FName& InName,const FName& Joint)
{
    auto* Src=Cast<UStaticMeshComponent>(Source);
    if(Src&&InName.ToString().StartsWith(TEXT("AT_"))){
        auto* Mesh=Model(InName);if(!Mesh)return nullptr;
        auto* M=NewObject<UStaticMeshComponent>(this,InName,RF_Transient);
        M->SetupAttachment(Parent?Parent:GetRootComponent(),Joint);
        M->SetMobility(EComponentMobility::Movable);
        M->SetGenerateOverlapEvents(false);M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetCastShadow(false);M->SetStaticMesh(Mesh);
        M->SetRelativeTransform(Src->GetRelativeTransform());
        if(mValidPlacementMaterial)for(int i=0;i<M->GetNumMaterials();++i)M->SetMaterial(i,mValidPlacementMaterial);
        M->SetRenderCustomDepth(true);
        M->SetCustomDepthStencilValue(GetStencilForHologramMaterialState(GetHologramMaterialState()));
        M->RegisterComponent();return M;
    }
    if(Src&&!Src->GetStaticMesh())return nullptr;
    return Super::SetupComponent(Parent,Source,InName,Joint);
}
AArcPad::AArcPad(){
    if(!GetRootComponent())SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("BaseOrigin")));
    mHologramClass=AArcHologram::StaticClass();
    mFactoryTickFunction.bCanEverTick=true;
    mDisplayName=ATX::PadName();
    mDescription=ATX::T(TEXT("接通电源，站到脚印上，点击地图选择落点。高抛飞行，头顶请留空。开启降落保护可免除本次着陆的坠落伤害。"),
        TEXT("Power the pad, step onto the footprints and click the map to launch in a high arc. Keep the sky clear. Landing protection prevents fall damage on this trip."));
    if(auto* V=FindFProperty<FFloatProperty>(GetClass(),TEXT("mPowerConsumption")))V->SetPropertyValue_InContainer(this,20.f);
    mClearanceData.Reset();
    auto& Space=mClearanceData.AddDefaulted_GetRef();
    Space.ClearanceBox=FBox(FVector(-397,-397,-280),FVector(397,397,280));
    Space.RelativeTransform=FTransform(FVector(0,0,280));
    Socket=CreateDefaultSubobject<UFGPowerConnectionComponent>(TEXT("PowerConnection"));
    Socket->SetupAttachment(GetRootComponent());Socket->SetRelativeLocation({0,376,70});
    if(auto* V=FindFProperty<FIntProperty>(Socket->GetClass(),TEXT("mMaxNumConnectionLinks")))V->SetPropertyValue_InContainer(Socket,1);
    SocketBase=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Grid"));
    SocketBase->SetupAttachment(GetRootComponent());SocketBase->SetMobility(EComponentMobility::Static);
    SocketBase->SetRelativeLocationAndRotation(FVector(0,345,70),FRotator(0,90,0));
    SocketBase->SetRelativeScale3D(FVector(.43));SocketBase->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    const TCHAR* Names[]={TEXT("Base"),TEXT("Table"),TEXT("Cage"),TEXT("Sleeve"),TEXT("Rod"),TEXT("Sleeve"),TEXT("Rod"),
        TEXT("Light"),TEXT("Light"),TEXT("Light"),TEXT("Light"),TEXT("Light")};
    for(int i=0;i<12;i++){
        auto* Part=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("AT_%s_%d"),Names[i],i));
        Part->SetupAttachment(GetRootComponent());
        Part->SetMobility(i==0?EComponentMobility::Static:EComponentMobility::Movable);
        Part->SetGenerateOverlapEvents(false);
        if(i<3)Part->SetCollisionProfileName(TEXT("BlockAll"));
        else Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if(i==2)Part->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
        if(i>=7)Part->SetCastShadow(false);
        Parts.Add(Part);
    }
    Pose(0,38);
}
void AArcPad::Prepare(){
    for(auto& K:Parts)if(K&&!K->GetStaticMesh())K->SetStaticMesh(Model(K->GetFName()));
    if(SocketBase&&!SocketBase->GetStaticMesh())
        SocketBase->SetStaticMesh(ATX::Asset<UStaticMesh>(TEXT("SM_PowerPoleWall_MK1"),TEXT("/Game/FactoryGame/Buildable/Factory/PowerPoleWall/Mesh/")));
}
void AArcPad::PreRegisterAllComponents(){
    if(!IsTemplate()&&!IsRunningCommandlet()&&Parts.Num())Prepare();
    Super::PreRegisterAllComponents();
}
void AArcPad::BeginPlay(){
    if(GetPowerInfo())Socket->SetPowerInfo(GetPowerInfo());
    Super::BeginPlay();
    if(GetPowerInfo()&&Socket->GetPowerInfo()!=GetPowerInfo())Socket->SetPowerInfo(GetPowerInfo());
    Publish();
    if(FApp::CanEverRender()){
        for(int i=7;i<12;i++)if(Parts[i]->GetStaticMesh())Coils.Add(Parts[i]->CreateDynamicMaterialInstance(0));
        if(Parts[1]->GetStaticMesh())Lamp=Parts[1]->CreateDynamicMaterialInstance(1);
    }
    if(Parts[2])Parts[2]->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    Pose(0,38); bWasPowered=Energized();Glow(-1,bWasPowered);
    SetPeriod(.055f);
}
void AArcPad::EndPlay(const EEndPlayReason::Type Why){
    EndChargeSound();
    if(GetWorld())GetWorldTimerManager().ClearTimer(Clock);
    Disengage();
    Super::EndPlay(Why);
}
void AArcPad::SetPeriod(float Rate){
    GetWorldTimerManager().SetTimer(Clock,this,&AArcPad::Update,Rate,true);
}
void AArcPad::Pose(double Heading,double Slope){
    YawNow=Heading;PitchNow=Slope;
    const FQuat Yaw=FRotator(0,Heading,0).Quaternion(), Arm=FRotator(Slope,Heading,0).Quaternion();
    const FVector Pin(0,0,178);
    Parts[1]->SetRelativeRotation(Yaw);
    Parts[2]->SetRelativeLocationAndRotation(Pin,Arm);
    for(int k=0;k<2;k++){
        const double Side=k?155.:-155.;
        const FVector A=Yaw.RotateVector(FVector(153,Side,86)), B=Pin+Arm.RotateVector(FVector(214,Side,0));
        const FRotator R=(B-A).Rotation();
        Parts[3+k*2]->SetRelativeLocationAndRotation(A,R);
        Parts[4+k*2]->SetRelativeLocationAndRotation(B,R);
    }
    for(int k=0;k<5;k++)Parts[7+k]->SetRelativeLocationAndRotation(Pin+Arm.RotateVector(FVector(81+62.7*k,0,0)),Arm);
}
void AArcPad::ArcEffect(double Amount){
    if(!FApp::CanEverRender())return;
    if(!Corona&&Amount>.001){
        auto* ArcMesh=ATX::Asset<UStaticMesh>(TEXT("SM_AT_Corona"));
        if(!ArcMesh)return;
        Corona=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Corona->SetupAttachment(Parts[2]);Corona->SetStaticMesh(ArcMesh);
        Corona->SetMobility(EComponentMobility::Movable);
        Corona->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Corona->SetCastShadow(false);Corona->SetCanEverAffectNavigation(false);
        Corona->SetGenerateOverlapEvents(false);
        Corona->RegisterComponent();
        Sparks=Corona->CreateDynamicMaterialInstance(0);
        PulseLight=NewObject<UPointLightComponent>(this,NAME_None,RF_Transient);
        PulseLight->SetupAttachment(Parts[2]);PulseLight->SetMobility(EComponentMobility::Movable);
        PulseLight->SetRelativeLocation({177,0,0});PulseLight->SetIntensity(0.f);
        PulseLight->SetLightColor(FLinearColor(.176f,.415f,1.f));PulseLight->SetCastShadows(false);
        PulseLight->SetAttenuationRadius(447.f);PulseLight->RegisterComponent();
    }
    if(!Corona)return;
    const bool Show=Amount>.001;
    Corona->SetVisibility(Show);
    if(Show){
        // Electrical traces wander inside the coils. The frame stays rigid.
        Corona->SetRelativeRotation(FRotator(0.,0.,FMath::FRandRange(-180.f,180.f)));
        if(Sparks)Sparks->SetScalarParameterValue(TEXT("Pulse"),float(Amount)*FMath::FRandRange(65.f,130.f));
    }
    if(PulseLight)PulseLight->SetIntensity(Show?float(Amount)*18000.f:0.f);
}
void AArcPad::Glow(double Wave,bool Enabled){
    ArcEffect(Enabled&&Wave>=0?Ease(Wave*2.25)*Ease((1.36-Wave)*2.7):0.);
    if(Lamp){
        Lamp->SetScalarParameterValue(TEXT("Pulse"),Enabled?2.6f:.32f);
        Lamp->SetVectorParameterValue(TEXT("Tint"),Enabled?FLinearColor::White:FLinearColor(.48f,.1f,.08f));
    }
    for(int k=0;k<Coils.Num();k++)if(auto* D=Coils[k].Get()){
        float Pulse=Enabled?1.1f:.01f;
        if(Enabled&&Wave>=0)Pulse+=42.f*FMath::Max(0.,1.-FMath::Abs(Wave*6.-k-1.)*.66);
        D->SetScalarParameterValue(TEXT("Pulse"),Pulse);
    }
}
namespace {
UArcControl* Calls(APlayerController* PC){
    auto* FG=Cast<AFGPlayerController>(PC);
    return FG?FG->GetRemoteCallObjectOfClass<UArcControl>():nullptr;
}
}

void AArcPad::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AArcPad,Motion);
}
bool AArcPad::Energized() const {
    return !GetIsDismantled()&&(HasAuthority()?(HasPower()&&!IsProductionPaused()):Motion.bOn);
}
double AArcPad::ServerTime()const{
    auto* W=GetWorld();
    const auto* GS=W->GetGameState();
    return GS?GS->GetServerWorldTimeSeconds():W->GetTimeSeconds();
}
void AArcPad::Publish(){
    if(!HasAuthority()||GetNetMode()==NM_Standalone)return;
    FlushNetDormancy();
    ++Motion.Sequence;Motion.bOn=Energized();Motion.Step=uint8(Phase);
    Motion.Began=Start;Motion.Seconds=float(Span);
    Motion.Heading=float(Rotation);Motion.Angle=float(Elevation);
    ForceNetUpdate();
    if(Phase==EStage::Slew||Phase==EStage::Restore)MulticastCue(Motion);
}
void AArcPad::Observe(const FArcPadMotion& Cue){
    if(HasAuthority()||int32(Cue.Sequence-Display.Sequence)<=0)return;
    Display=Cue;
    if(Phase==EStage::Ready&&HasActorBegunPlay()){
        const bool Active=Display.Step==uint8(EStage::Slew)||Display.Step==uint8(EStage::Restore);
        SetPeriod(Active?.016f:.055f);
        if(!Active){Pose(0,38);Glow(-1,Energized());}
    }
}
void AArcPad::OnRep_Motion(){Observe(Motion);}
void AArcPad::MulticastCue_Implementation(const FArcPadMotion& Cue){Observe(Cue);}
bool AArcPad::OwnsRide(APlayerController* PC,uint32 Ticket)const{
    return PC&&Ticket&&Ticket==Ride&&Controller.Get()==PC&&(Picking()||Slewing());
}
bool AArcPad::ValidRider(APlayerController* PC,AFGCharacterPlayer* P)const{
    if(!IsValid(PC)||!IsValid(P)||PC->GetPawn()!=P||P->GetController()!=PC||
       P->IsDrivingVehicle()||(P->GetHealthComponent()&&P->GetHealthComponent()->IsDead()))return false;
    auto* Move=P->GetCharacterMovement();
    if(!Move||!Move->IsMovingOnGround())return false;
    const auto Here=P->GetActorLocation(),Foot=Entrance();
    const double H=P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    return FVector::DistSquared2D(Here,Foot)<=82.*82.&&FMath::Abs(Here.Z-Foot.Z-H-2.2)<42.;
}
void AArcPad::Board(APlayerController* PC){
    auto* P=PC?Cast<AFGCharacterPlayer>(PC->GetPawn()):nullptr;
    if(!HasAuthority()||Phase!=EStage::Ready||!Energized()||!ValidRider(PC,P))return;
    if(++Ride==0)++Ride;
    if(PC->IsLocalController()){
        if(!Accept(PC,P,Ride))return;
    }else{
        auto* Remote=Calls(PC);
        if(!Remote)return;
        Pilot=P;Controller=PC;Phase=EStage::Pick;
        Start=ServerTime();SetPeriod(.028f);
        P->GetCharacterMovement()->StopMovementImmediately();
        Remote->ClientGrant(this,Ride,P);
    }
    Publish();
}
bool AArcPad::Accept(APlayerController* PC,AFGCharacterPlayer* P,uint32 Ticket){
    if(Phase!=EStage::Ready||!PC->IsLocalController()||PC->bShowMouseCursor||
       PC->IsMoveInputIgnored()||!ValidRider(PC,P))return false;
    NeedsExit=true;Pilot=P;Controller=PC;Phase=EStage::Pick;
    Ride=Ticket;bSubmitted=false;
    P->GetCharacterMovement()->StopMovementImmediately();
    PC->SetIgnoreMoveInput(true);bHasInput=true;
    Panel=SNew(SArcDestination,this,P);
    if(!Panel->Open()){ReleaseLocal();return false;}
    Start=ServerTime();SetPeriod(.028f);
    return true;
}
void AArcPad::Disengage(){
    if(Panel){Panel->Close();Panel.Reset();}
    if(auto* PC=Controller.Get()){
        if(bHasLook)PC->SetIgnoreLookInput(false);
        if(bHasInput)PC->SetIgnoreMoveInput(false);
    }
    bSubmitted=bHasLook=bHasInput=false;
    Controller.Reset();Pilot.Reset();
}
void AArcPad::ReleaseLocal(){
    EndChargeSound();Disengage();NeedsExit=true;
    Phase=EStage::Ready;SetPeriod(.055f);
}
void AArcPad::Home(){
    Rotation=YawNow;Elevation=PitchNow;
    Span=.52+FMath::Abs(Rotation)/148.;
    Start=ServerTime();Phase=EStage::Restore;Publish();
}
void AArcPad::Cancel(){
    if(!Picking()&&!Slewing())return;
    auto* PC=Controller.Get();
    if(!HasAuthority()){
        if(auto* Remote=Calls(PC))Remote->ServerCancel(this,Ride);
        ReleaseLocal();return;
    }
    if(PC&&!PC->IsLocalController()){
        if(auto* Remote=Calls(PC))Remote->ClientRelease(this,Ride,nullptr,FVector::ZeroVector);
    }else if(PC)NeedsExit=true;
    EndChargeSound();Disengage();
    if(Phase==EStage::Slew)Home();
    else {Phase=EStage::Ready;SetPeriod(.055f);Glow(-1,Energized());Publish();}
}
bool AArcPad::Choose(const FVector& Point,bool bProtectLanding){
    auto* P=Pilot.Get();auto* PC=Controller.Get();
    if(!Picking()||bSubmitted||!ValidRider(PC,P)||!Energized()||Point.ContainsNaN()||
       FMath::Abs(Point.X)>1000000.||FMath::Abs(Point.Y)>1000000.)return false;
    if(auto* Capture=UFGMapFunctionLibrary::GetMinimapCaptureActor(GetWorld())){
        const auto UV=UFGMapFunctionLibrary::GetNormalizedPosition(Capture,Point);
        if(UV.ContainsNaN()||UV.X<0.||UV.Y<0.||UV.X>1.||UV.Y>1.)return false;
    }
    const auto Trip=ATX::Estimate(P,Point-Entrance());
    if(Trip.Duration<=0||Trip.Velocity.ContainsNaN())return false;
    if(!HasAuthority()){
        auto* Remote=Calls(PC);
        if(!Remote)return false;
        bSubmitted=true;
        Remote->ServerChoose(this,Ride,FVector2D(Point.X,Point.Y),bProtectLanding);
        return true;
    }
    bProtectOnLaunch=bProtectLanding;
    Charge(Trip.Velocity,ServerTime());
    if(!PC->IsLocalController()){
        if(auto* Remote=Calls(PC))Remote->ClientCharge(this,Ride,Impulse,Start);
        else {Cancel();return false;}
    }
    UE_LOG(LogArcTransit,Log,TEXT("Destination selected %.1fm predicted %.2fs heading %.1f pitch %.1f"),FVector::Dist2D(Point,Entrance())/100.,Trip.Duration,Rotation,Elevation);
    return true;
}
void AArcPad::Charge(const FVector& Speed,double Started){
    Impulse=Speed;
    Rotation=FRotator::NormalizeAxis(Impulse.Rotation().Yaw-GetActorRotation().Yaw);
    Elevation=FMath::Clamp(Impulse.Rotation().Pitch,28.,65.);
    Span=.94+FMath::Abs(Rotation)/124.;
    Start=Started;Phase=EStage::Slew;SetPeriod(.016f);
    if(auto* PC=Controller.Get();PC&&PC->IsLocalController()){
        CameraAtEntry=PC->GetControlRotation();
        if(Panel){Panel->Close();Panel.Reset();}
        PC->SetIgnoreLookInput(true);bHasLook=true;
        Tone(false);
    }
    Publish();
}
void AArcPad::Depart(){
    auto* P=Pilot.Get();auto* PC=Controller.Get();
    if(!HasAuthority()||!ValidRider(PC,P)||!Energized()){Cancel();return;}
    const bool Local=PC->IsLocalController();
    if(!Local){
        auto* Remote=Calls(PC);
        if(!Remote){Cancel();return;}
        Remote->ClientRelease(this,Ride,P,Impulse);
    }
    Disengage();
    P->LaunchCharacter(Impulse,true,true);
    if(bProtectOnLaunch)UArcLandingProtection::Arm(P);
    if(Local){Tone(true);NeedsExit=true;}
    Home();
    UE_LOG(LogArcTransit,Log,TEXT("Released to character movement %s"),*Impulse.ToCompactString());
}
void AArcPad::Animate(EStage Step,double Elapsed,double Duration,double Heading,double Slope,bool On){
    if(Step==EStage::Restore){
        const double E=1-Ease((Elapsed-.22)/Duration);
        Pose(Heading*E,38+(Slope-38)*E);Glow(Elapsed*3.+.86,On);
    }else if(Step==EStage::Slew){
        const double V=Elapsed/Duration;
        Pose(Heading*Ease(V/.85),38+(Slope-38)*Ease((V-.07)/.8));
        Glow(FMath::Max(0.,(V-.43)/.62),On);
    }
}
void AArcPad::Update(){
    const bool On=Energized();
    if(On!=bWasPowered){Glow(-1,On);bWasPowered=On;Publish();}
    const double Now=ServerTime();
    if(Phase==EStage::Restore){
        Animate(Phase,Now-Start,Span,Rotation,Elevation,On);
        if(Now-Start>=Span+.22){Phase=EStage::Ready;SetPeriod(.055f);Publish();}
        return;
    }
    if(Phase==EStage::Ready){
        if(!HasAuthority()){
            if(Display.Step&&Display.Seconds>.01f&&(Display.Step==uint8(EStage::Slew)||Display.Step==uint8(EStage::Restore))){
                Animate(EStage(Display.Step),Now-Display.Began,Display.Seconds,Display.Heading,Display.Angle,On);
                return;
            }
            if(YawNow!=0.||PitchNow!=38.){Pose(0,38);Glow(-1,On);}
            if(Display.Step)return;
        }
        auto* PC=GetWorld()->GetFirstPlayerController();
        if(!PC||!PC->IsLocalController())return;
        auto* P=Cast<AFGCharacterPlayer>(PC->GetPawn());
        if(!P||FVector::DistSquared(P->GetActorLocation(),Entrance())>260.*260.||
           FVector::DistSquared2D(P->GetActorLocation(),Entrance())>110.*110.){NeedsExit=false;return;}
        if(!On||NeedsExit||PC->bShowMouseCursor||PC->IsMoveInputIgnored()||!ValidRider(PC,P))return;
        if(HasAuthority())Board(PC);
        else if(Now-RequestAt>.65){
            if(auto* Remote=Calls(PC)){RequestAt=Now;Remote->ServerBoard(this);}
        }
        return;
    }
    auto* PC=Controller.Get();auto* P=Pilot.Get();
    if(!On||!ValidRider(PC,P)){Cancel();return;}
    const bool Local=PC->IsLocalController();
    if(Picking()){
        if((Local&&(!PC->bShowMouseCursor||!Panel))||(!Local&&Now-Start>180.)){Cancel();return;}
    }else{
        if(Local&&(PC->bShowMouseCursor||PC->WasInputKeyJustPressed(EKeys::Escape))){Cancel();return;}
        Animate(Phase,Now-Start,Span,Rotation,Elevation,On);
    }
    const FVector Here=P->GetActorLocation();
    const FVector Seat=Entrance()+FVector(0,0,P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.2);
    if(FVector::DistSquared2D(Here,Seat)>1.)
        P->SetActorLocation(FMath::VInterpConstantTo(Here,Seat,Picking()?.028f:.016f,392.f),true);
    if(Picking())return;
    const double V=(Now-Start)/Span;
    if(Local){
        FRotator Aim=CameraAtEntry;
        Aim.Yaw+=FRotator::NormalizeAxis(Impulse.Rotation().Yaw-CameraAtEntry.Yaw)*Ease(V/.85);
        Aim.Pitch+=FRotator::NormalizeAxis(Elevation-CameraAtEntry.Pitch)*Ease(V/.9);
        PC->SetControlRotation(Aim);
    }
    if(V>=1.&&HasAuthority())Depart();
    else if(!HasAuthority()&&Now-Start>Span+10.)Cancel();
}
namespace {
constexpr int32 PadRate=24000;
const TArray<uint8>& PadRecording(bool Launch){
    static TArray<uint8> Data[2];
    static bool Read[2]={false,false};
    const int I=Launch?1:0;
    if(!Read[I]){
        Read[I]=true;
        const auto Path=FPaths::ProjectDir()/TEXT("Mods/ArcTransit/Resources/Audio")/(Launch?TEXT("launch.s16le"):TEXT("charge.s16le"));
        if(!FFileHelper::LoadFileToArray(Data[I],*Path)||Data[I].Num()<2048||Data[I].Num()%2||Data[I].Num()>PadRate*8){
            Data[I].Reset();
            UE_LOG(LogTemp,Warning,TEXT("ArcTransit unavailable sound %s"),*Path);
        }
    }
    return Data[I];
}
float PadGain(){
    float Level=1.f;
    if(const auto* S=UFGGameUserSettings::GetFGGameUserSettings();S&&S->HasInitialized()){
        for(const auto* Key:{TEXT("RTPC.Menu_Volume_Master"),TEXT("RTPC.Menu_Volume_SoundEffects")}){
            const auto V=S->GetOptionValue(Key,FVariant(1.f));
            if(V.GetType()==EVariantTypes::Float)Level*=FMath::Clamp(V.GetValue<float>(),0.f,1.f);
        }
    }
    return Level;
}
}
void AArcPad::EndChargeSound(){
    if(auto* A=ChargeSound.Get())A->FadeOut(.045f,0.f);
    ChargeSound.Reset();
}
void AArcPad::Tone(bool Launch){
    EndChargeSound();
    UWorld* W=GetWorld();
    if(!W||!FApp::CanEverRender()||!W->AllowAudioPlayback()||!W->GetAudioDeviceRaw())return;
    const float Gain=PadGain()*(Launch?.56f:.42f);
    if(Gain<.001f)return;
    const auto& PCM=PadRecording(Launch);
    if(PCM.IsEmpty())return;
    const float Seconds=float(PCM.Num())/(2*PadRate);
    // The winding ends when the servo reaches its chosen heading.
    const float Duration=Launch?Seconds:FMath::Clamp(float(Span),.90f,2.50f);
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(PadRate);Wave->NumChannels=1;Wave->Duration=Seconds;Wave->bLooping=false;
    Wave->QueueAudio(PCM.GetData(),PCM.Num());
    if(auto* A=UGameplayStatics::SpawnSound2D(this,Wave,Gain,Seconds/Duration)){
        if(!Launch)ChargeSound=A;
        FTimerHandle Timer;
        W->GetTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(A,[A](){A->FadeOut(.04f,0.f);}),Duration-.035f,false);
    }
}


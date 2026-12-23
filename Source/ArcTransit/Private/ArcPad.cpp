#include "ArcPad.h"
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
    if(GetNetMode()!=NM_Standalone)return;
    if(FApp::CanEverRender()){
        for(int i=7;i<12;i++)if(Parts[i]->GetStaticMesh())Coils.Add(Parts[i]->CreateDynamicMaterialInstance(0));
        if(Parts[1]->GetStaticMesh())Lamp=Parts[1]->CreateDynamicMaterialInstance(1);
    }
    if(Parts[2])Parts[2]->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    Pose(0,38); bWasPowered=Energized();Glow(-1,bWasPowered);
    SetPeriod(.055f);
}
void AArcPad::EndPlay(const EEndPlayReason::Type Why){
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
bool AArcPad::Energized() const {return !GetIsDismantled()&&HasPower()&&!IsProductionPaused();}
void AArcPad::Disengage(){
    if(Panel){Panel->Close();Panel.Reset();}
    if(auto* PC=Controller.Get()){
        if(bHasLook)PC->SetIgnoreLookInput(false);
        if(bHasInput)PC->SetIgnoreMoveInput(false);
    }
    bHasLook=bHasInput=false;
    Controller.Reset();Pilot.Reset();
}
void AArcPad::Home(){
    Rotation=YawNow;Elevation=PitchNow;
    Span=.52+FMath::Abs(Rotation)/148.;
    Start=GetWorld()->GetTimeSeconds();Phase=EStage::Restore;
}
void AArcPad::Cancel(){
    Disengage();NeedsExit=true;
    if(Phase==EStage::Slew)Home();
    else {Phase=EStage::Ready;SetPeriod(.055f);Glow(-1,Energized());}
}
bool AArcPad::Choose(const FVector& Point, bool bProtectLanding){
    if(Phase!=EStage::Pick||!Pilot.IsValid()||!Controller.IsValid()||!Energized()||Point.ContainsNaN())return false;
    const auto Trip=ATX::Estimate(Pilot.Get(),Point-Entrance());
    if(Trip.Duration<=0)return false;
    Impulse=Trip.Velocity;
    bProtectOnLaunch=bProtectLanding;
    Rotation=FRotator::NormalizeAxis(Impulse.Rotation().Yaw-GetActorRotation().Yaw);
    Elevation=FMath::Clamp(Impulse.Rotation().Pitch,28.,65.);
    Span=.94+FMath::Abs(Rotation)/124.;
    CameraAtEntry=Controller->GetControlRotation();
    if(Panel){Panel->Close();Panel.Reset();}
    Controller->SetIgnoreLookInput(true);bHasLook=true;
    Start=GetWorld()->GetTimeSeconds();Phase=EStage::Slew;
    SetPeriod(.016f);Tone(false);
    UE_LOG(LogArcTransit,Log,TEXT("Destination selected %.1fm predicted %.2fs heading %.1f pitch %.1f"),FVector::Dist2D(Point,Entrance())/100.,Trip.Duration,Rotation,Elevation);
    return true;
}
void AArcPad::Depart(){
    auto* P=Pilot.Get();
    Disengage();
    P->LaunchCharacter(Impulse,true,true);
    if(bProtectOnLaunch)UArcLandingProtection::Arm(P);
    Tone(true);NeedsExit=true;Home();
    UE_LOG(LogArcTransit,Log,TEXT("Released to character movement %s"),*Impulse.ToCompactString());
}
void AArcPad::Update(){
    bool On=Energized();
    if(On!=bWasPowered){Glow(-1,On);bWasPowered=On;}
    auto* W=GetWorld();
    const double Now=W->GetTimeSeconds();
    if(Phase==EStage::Restore){
        const double V=FMath::Clamp((Now-Start-.22)/Span,0.,1.);
        const double E=1-Ease(V);
        Pose(Rotation*E,38+(Elevation-38)*E);Glow((Now-Start)*3.+.86,On);
        if(V>=1){Phase=EStage::Ready;SetPeriod(.055f);}
        return;
    }
    auto* PC=W->GetFirstPlayerController();
    auto* P=PC?Cast<AFGCharacterPlayer>(PC->GetPawn()):nullptr;
    auto* Move=P?P->GetCharacterMovement():nullptr;
    if(!P||!Move||!PC->IsLocalController()||P->IsDrivingVehicle()||(P->GetHealthComponent()&&P->GetHealthComponent()->IsDead())){
        if(Phase!=EStage::Ready)Cancel();
        return;
    }
    const FVector Here=P->GetActorLocation(),Foot=Entrance();
    const double R2=FVector::DistSquared2D(Here,Foot);
    if(Phase==EStage::Ready&&R2>110.*110.){NeedsExit=false;return;}
    const double H=P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Seat=Foot+FVector(0,0,H+2.2);
    bool Near=R2<=82.*82.&&FMath::Abs(Here.Z-Seat.Z)<42;
    if(Phase==EStage::Ready){
        if(!Near||NeedsExit||!Move->IsMovingOnGround()||PC->bShowMouseCursor||PC->IsMoveInputIgnored())return;
        NeedsExit=true;if(!On)return;
        Pilot=P;Controller=PC;Phase=EStage::Pick;
        Move->StopMovementImmediately();
        PC->SetIgnoreMoveInput(true); bHasInput=true;
        Panel=SNew(SArcDestination,this,P);
        if(!Panel->Open()){Cancel();return;}
        Start=Now;SetPeriod(.028f);
        return;
    }
    if(!On||!Near||Pilot.Get()!=P||Controller.Get()!=PC||!Move->IsMovingOnGround()){Cancel();return;}
    if(Phase==EStage::Pick){
        if(!PC->bShowMouseCursor||!Panel){Cancel();return;}
        if(R2>1.)P->SetActorLocation(FMath::VInterpConstantTo(Here,Seat,.028f,392.f),true);
        return;
    }
    if(PC->bShowMouseCursor||PC->WasInputKeyJustPressed(EKeys::Escape)){Cancel();return;}
    const double V=(Now-Start)/Span;
    const double E=Ease(V/.85);
    Pose(Rotation*E,38+(Elevation-38)*Ease((V-.07)/.8)); Glow(FMath::Max(0.,(V-.43)/.62),On);
    if(R2>1.)P->SetActorLocation(FMath::VInterpConstantTo(Here,Seat,.016f,392.f),true);
    FRotator Aim=CameraAtEntry;
    Aim.Yaw+=FRotator::NormalizeAxis(Impulse.Rotation().Yaw-CameraAtEntry.Yaw)*E;
    Aim.Pitch+=FRotator::NormalizeAxis(Elevation-CameraAtEntry.Pitch)*Ease(V/.9);
    PC->SetControlRotation(Aim);
    if(V>=1.)Depart();
}
void AArcPad::Tone(bool Launch){
    if(!FApp::CanEverRender()||!GetWorld()->GetAudioDeviceRaw())return;
    const double Dur=Launch?.67:Span;
    constexpr int Rate=24000;
    TArray<int16> Audio; Audio.SetNumUninitialized(FMath::RoundToInt(Dur*Rate));
    FRandomStream Noise(FMath::Rand());
    double Phi=0;
    for(int i=0;i<Audio.Num();++i){
        const double Time=double(i)/Rate,V=Time/Dur;
        const double Freq=Launch?48+119*FMath::Exp(-19*V):105+178*V*V;
        Phi+=2*UE_PI*Freq/Rate;
        const double Env=Launch?FMath::Min(1.,100*V)*FMath::Exp(-6*V):FMath::Sin(UE_PI*V)*.41;
        const double A=FMath::Sin(Phi)+.4*FMath::Sin(2.005*Phi)+.25*FMath::Sin(5.007*Phi);
        Audio[i]=int16(Env*8000*(A+Noise.FRandRange(-1,1)*(Launch?.86:.059)));
    }
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);Wave->NumChannels=1;Wave->Duration=Dur;Wave->bLooping=false;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Audio.GetData()),Audio.Num()*2);
    if(auto* A=UGameplayStatics::SpawnSound2D(this,Wave,.4f))A->FadeOut(Dur,0.f);
}


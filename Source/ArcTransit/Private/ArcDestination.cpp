#include "ArcDestination.h"
#include "ArcPad.h"
#include "ArcCommon.h"
#include "ArcTrip.h"
#include "FGMapManager.h"
#include "FGMapFunctionLibrary.h"
#include "FGMinimapCaptureActor.h"
#include "FGMapMarker.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "GameFramework/PlayerController.h"

namespace {
using V=FVector2D;
using C=FLinearColor;
struct FLayout{
    double S;V Start;
    explicit FLayout(const FGeometry& G){
        V Size=G.GetLocalSize();
        S=FMath::Max(.01,FMath::Min(Size.X/1090.,Size.Y/810.));
        Start=(Size-V(1024,746)*S)*.5;
    }
    V Local(V Q) const {return Start+Q*S;}
    V Map(V P) const {return ((P-Start)/S-V(12,60))/674.;}
    V XY(V U)const{return Local(V(12,60)+674.*U);}
};
bool Inside(V Q){return Q.X>=0&&Q.Y>=0&&Q.X<=1&&Q.Y<=1;}
const FBox2D ProtectionRow(V(713,545),V(997,593));
bool OnProtection(V MapPosition){
    return ProtectionRow.IsInsideOrOn(V(12,60)+674.*MapPosition);
}
C ATColor(int R,int G,int B,float A=1.f){C X=C::FromSRGBColor(FColor(R,G,B));X.A=A;return X;}
}
void SArcDestination::Construct(const FArguments&,AArcPad* InPad,AFGCharacterPlayer* InPerson){
    Pad=InPad;Person=InPerson;
    GConfig->GetBool(TEXT("ArcTransit"),TEXT("LandingProtection"),bProtectLanding,GGameUserSettingsIni);
    PC=Cast<APlayerController>(InPerson->GetController());
    auto* W=InPad->GetWorld();
    View=W->GetGameViewport();Capture=UFGMapFunctionLibrary::GetMinimapCaptureActor(W);
    if(!Capture.IsValid())return;
    Origin=UFGMapFunctionLibrary::GetNormalizedPosition(Capture.Get(),InPad->GetActorLocation());
    for(int k=0;k<4;k++){
        auto* Tex=ATX::Asset<UTexture2D>(FString::Printf(TEXT("Map_%d-%d"),k%2,k/2),TEXT("/Game/FactoryGame/Interface/UI/Assets/MapTest/SlicedMap/"));
        if(!Tex)continue;
        Textures.Emplace(Tex);
        Tiles[k].SetResourceObject(Tex);Tiles[k].ImageSize=FVector2D(4096,4096);
        Tiles[k].DrawAs=ESlateBrushDrawType::Image;
    }
    if(auto* MM=AFGMapManager::Get(W)){
        TArray<FMapMarker> List;MM->GetMapMarkers(List);
        for(const auto& It:List){
            V Q=UFGMapFunctionLibrary::GetNormalizedPosition(Capture.Get(),It.Location);
            if(Inside(Q))Pins.Add({Q,It.Name,It.Color});
        }
    }
    SetCursor(EMouseCursor::Crosshairs);
}
bool SArcDestination::Open(){
    if(!PC.IsValid()||!View.IsValid()||!Capture.IsValid()||Textures.Num()!=4||!FSlateApplication::IsInitialized())return false;
    auto Self=SharedThis(this);
    View->AddViewportWidgetContent(Self,9010);
    WasCursor=PC->bShowMouseCursor; PC->bShowMouseCursor=true;
    FInputModeUIOnly Mode;Mode.SetWidgetToFocus(Self);
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    PC->SetInputMode(Mode);
    return true;
}
void SArcDestination::Close(){
    const auto Self=SharedThis(this);
    if(View.IsValid())View->RemoveViewportWidgetContent(Self);
    if(PC.IsValid()){
        PC->bShowMouseCursor=WasCursor;
        if(WasCursor)PC->SetInputMode(FInputModeGameAndUI());
        else PC->SetInputMode(FInputModeGameOnly());
    }
}
FVector SArcDestination::World(V UV)const{return Capture.IsValid()?UFGMapFunctionLibrary::GetWorldPosition(Capture.Get(),UV):FVector::ZeroVector;}
V SArcDestination::MapPoint(const FGeometry& G,V Screen)const{return FLayout(G).Map(G.AbsoluteToLocal(Screen));}
V SArcDestination::ScreenPoint(const FGeometry& G,V UV)const{return G.LocalToAbsolute(FLayout(G).XY(AtUV(UV)));}
void SArcDestination::ClampCenter(){
    double Half=.5/Zoom;
    Center.X=FMath::Clamp(Center.X,Half,1.-Half);
    Center.Y=FMath::Clamp(Center.Y,Half,1.-Half);
}
FReply SArcDestination::OnKeyDown(const FGeometry&,const FKeyEvent& E){
    if((E.GetKey()==EKeys::Escape||E.GetKey()==EKeys::M)&&Pad.IsValid()){Pad->Cancel();return FReply::Handled().ReleaseMouseCapture();}
    return FReply::Handled();
}
FReply SArcDestination::OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E){
    const auto Q=MapPoint(G,E.GetScreenSpacePosition());
    if(E.GetEffectingButton()==EKeys::RightMouseButton||(Q.X>1.425&&Q.X<1.5&&Q.Y<-.019&&Q.Y>-.09)){
        if(Pad.IsValid())Pad->Cancel();return FReply::Handled().ReleaseMouseCapture();
    }
    if(OnProtection(Q)&&E.GetEffectingButton()==EKeys::LeftMouseButton){
        Hover=Q;bPressProtection=true;
        Invalidate(EInvalidateWidgetReason::Paint);
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    if(Inside(Q)&&E.GetEffectingButton()==EKeys::LeftMouseButton){
        Start=Hover=Q;Before=Center;bDown=true;bDrag=false;
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    return FReply::Handled();
}
FReply SArcDestination::OnMouseMove(const FGeometry& G,const FPointerEvent& E){
    Hover=MapPoint(G,E.GetScreenSpacePosition());
    if(bDown){
        if(V::Distance(Hover,Start)>.007)bDrag=true;
        if(bDrag){Center=Before-(Hover-Start)/Zoom;ClampCenter();}
    }
    Invalidate(EInvalidateWidgetReason::Paint);return FReply::Handled();
}
FReply SArcDestination::OnMouseButtonUp(const FGeometry& G,const FPointerEvent& E){
    if(E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Handled();
    Hover=MapPoint(G,E.GetScreenSpacePosition());
    if(bPressProtection){
        bPressProtection=false;
        if(OnProtection(Hover)){
            bProtectLanding=!bProtectLanding;
            GConfig->SetBool(TEXT("ArcTransit"),TEXT("LandingProtection"),bProtectLanding,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
        }
        Invalidate(EInvalidateWidgetReason::Paint);
        return FReply::Handled().ReleaseMouseCapture();
    }
    const bool Click=bDown&&!bDrag&&Inside(Hover)&&V::Distance(Hover,Start)<.007;
    bDown=bDrag=false;
    if(Click&&Pad.IsValid()&&Capture.IsValid())Pad->Choose(World(ToUV(Hover)),bProtectLanding);
    return FReply::Handled().ReleaseMouseCapture();
}
FReply SArcDestination::OnMouseWheel(const FGeometry& G,const FPointerEvent& E){
    Hover=MapPoint(G,E.GetScreenSpacePosition());
    if(!bDown&&Inside(Hover)){
        V Keep=ToUV(Hover);
        Zoom=FMath::Clamp(Zoom*FMath::Pow(1.4,double(E.GetWheelDelta())),1.,32.);
        Center+=Keep-ToUV(Hover);ClampCenter();
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    return FReply::Handled();
}
int32 SArcDestination::OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const {
    using ATX::L;
    const FLayout Layout(G);
    const auto A=ESlateDrawEffect::None;
    const C White=ATColor(248,248,246),Faint=ATColor(173,183,186),Amber=ATColor(252,164,56),Back=ATColor(30,33,35),Ink=ATColor(20,23,26),Cyan=ATColor(112,226,235);
    auto Geom=[&](V Q,V D){return G.ToPaintGeometry(FVector2f(D*Layout.S),FSlateLayoutTransform(FVector2f(Layout.Local(Q))));};
    const FSlateBrush* Fill=FCoreStyle::Get().GetBrush("WhiteBrush");
    auto Box=[&](double X,double Y,double W,double H,C Color){FSlateDrawElement::MakeBox(Out,Layer,Geom({X,Y},{W,H}),Fill,A,Color);};
    auto Text=[&](double X,double Y,const FString& Str,int Size,C Tone,bool Bold=false){
        auto F=FCoreStyle::GetDefaultFontStyle(Bold?"Bold":"Regular",FMath::Max(8,FMath::RoundToInt(Layout.S*Size)));
        FSlateDrawElement::MakeText(Out,Layer,Geom({X,Y},{740,65}),Str,F,A,Tone);
    };
    auto Line=[&](V P,V Q,C Tint,double Width=1.4){
        TArray<FVector2f> Points={FVector2f(Layout.Local(P)),FVector2f(Layout.Local(Q))};
        FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),MoveTemp(Points),A,Tint,true,float(Layout.S*Width));
    };
    auto Circle=[&](V P,double R,C Tint,double Width=1.4){
        TArray<FVector2f> Points;
        for(int i=0;i<=36;++i){double Theta=i*PI/18.;Points.Add(FVector2f(Layout.Local(P+R*V(FMath::Cos(Theta),FMath::Sin(Theta)))));}
        FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),MoveTemp(Points),A,Tint,true,float(Width*Layout.S));
    };
    auto MapXY=[&](V UV){return V(12,60)+AtUV(UV)*674.;};
    FSlateDrawElement::MakeBox(Out,Layer++,G.ToPaintGeometry(),Fill,A,C(0,0,0,.42f));
    Box(0,0,1024,746,Ink);++Layer;
    Box(0,0,1024,48,ATColor(61,62,63));Box(0,0,7,48,Amber);Box(972,0,52,48,ATColor(78,79,80));
    ++Layer;
    Text(22,9,ATX::PadName().ToString(),18,White,true);
    Text(767,14,TEXT("ARC TRANSIT    /    01"),11,Faint,true);
    Line({991,17},{1005,31},White,2.5);Line({1005,17},{991,31},White,2.5);
    const bool Active=Inside(Hover)&&!bDrag&&Pad.IsValid()&&Capture.IsValid();
    const auto Target=Active?World(ToUV(Hover)):FVector::ZeroVector;
    const auto Delta=Active?Target-Pad->Entrance():FVector::ZeroVector;
    const auto Trip=ATX::Estimate(Person.Get(),Delta);const bool Valid=Active&&Trip.Duration>0;
    const V Here=MapXY(Origin),End=V(12,60)+Hover*674.;
    ++Layer;
    Out.PushClip(FSlateClippingZone(Geom({12,60},{674,674})));
    for(int k=0;k<4;k++)FSlateDrawElement::MakeBox(Out,Layer,Geom(MapXY({.5*(k%2),.5*(k/2)}),V(337.*Zoom,337.*Zoom)),&Tiles[k],A,C::White);
    ++Layer;
    Box(12,60,674,674,ATColor(8,24,32,.10f));
    ++Layer;
    for(int j=0;j<=10;j++){
        V Q=MapXY(V(.1*j,.1*j));
        Line({Q.X,60},{Q.X,734},C(1,1,1,.09f),1.);Line({12,Q.Y},{686,Q.Y},C(1,1,1,.09f),1.);
    }
    ++Layer;
    for(const auto& It:Pins){
        V P=MapXY(It.Pos);
        if(!Inside(AtUV(It.Pos)))continue;
        Circle(P,5,Ink,5);Circle(P,4,White,2);Circle(P,2,It.Tint,3);
        if(Active&&(P-End).Size()<23&&!It.Name.IsEmpty()){
            Box(P.X+10,P.Y-31,153,24,Ink);++Layer;Text(P.X+15,P.Y-28,It.Name.Left(10),11,White);
        }
    }
    ++Layer;
    if(Active){
        Line(Here,End,ATColor(28,23,18,.85f),5.);Line(Here,End,Amber,2.1);
        Circle(End,13,Ink,4);Circle(End,13,Amber,2.2);
        for(V Dir:{V(1,0),V(-1,0),V(0,1),V(0,-1)})Line(End+Dir*8.,End+Dir*20.,Amber,2.5);
    }
    ++Layer;
    Circle(Here,9,Ink,6);Circle(Here,9,Cyan,2.5);Circle(Here,2,Cyan,4);
    Box(26,75,112,32,ATColor(19,25,29,.89f));
    Box(26,688,245,33,ATColor(19,25,29,.89f));
    ++Layer;
    Line({41,96},{46,84},White,2);Line({46,84},{51,96},White,2);Line({41,96},{46,92},White,1);Line({51,96},{46,92},White,1);
    Text(59,81,FString::Printf(TEXT("N    %.1f×"),Zoom),12,White,true);
    Circle({42,704},5,Cyan,2);Text(56,694,L(TEXT("出发点"),TEXT("Launch")),12,White);
    Circle({151,704},5,Amber,2);Text(165,694,L(TEXT("目标位置"),TEXT("Target")),12,White);
    Out.PopClip();++Layer;
    Box(698,60,314,674,Back);Box(698,60,314,5,Amber);
    Box(713,149,284,142,Ink);Box(713,305,284,117,Ink);
    Box(713,601,284,117,ATColor(49,43,36));
    ++Layer;
    Text(718,81,L(TEXT("选择目的地"),TEXT("Choose destination")),19,White,true);
    Text(718,117,L(TEXT("单击地图，自动转向并发射"),TEXT("Click the map to aim and launch.")),12,Faint);
    Text(730,164,L(TEXT("水平距离"),TEXT("Horizontal distance")),12,Faint);
    Text(728,185,Active?FString::Printf(TEXT("%.0f m"),Delta.Size2D()/100.):TEXT("—"),26,Amber,true);
    Text(730,241,Active?FString::Printf(TEXT("X   %.0f m"),Target.X/100.):TEXT("X   —"),12,White);
    Text(859,241,Active?FString::Printf(TEXT("Y   %.0f m"),Target.Y/100.):TEXT("Y   —"),12,White);
    Text(730,266,L(TEXT("预计飞行"),TEXT("Est. time")),11,Faint);
    Text(859,262,Valid?FString::Printf(TEXT("%.1f s"),Trip.Duration):TEXT("—"),13,White,true);
    Text(728,316,L(TEXT("预计升高"),TEXT("Est. rise")),11,Faint);
    if(Valid)Text(815,314,FString::Printf(TEXT("%.0f m"),Trip.Height/100.),13,White,true);
    if(Valid)Text(924,314,FString::Printf(TEXT("%.0f°"),Trip.Velocity.Rotation().Pitch),13,Amber,true);
    Line({730,399},{980,399},ATColor(94,102,104),1.);
    TArray<FVector2f> Profile;
    for(int i=0;i<=40;i++){
        const double T=i/40.;
        Profile.Add(FVector2f(Layout.Local({736+237*T,397-50.5*Trip.Profile(T)})));
    }
    FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),MoveTemp(Profile),A,
        Valid?Amber:ATColor(96,102,104),true,float(Layout.S*2.));
    Circle({736,397},4,Cyan,2);Circle({973,397},4,Amber,2);
    const TCHAR* Z[]={TEXT("左键单击"),TEXT("拖动"),TEXT("滚轮"),TEXT("右键 / Esc")};
    const TCHAR* E[]={TEXT("Click"),TEXT("Drag"),TEXT("Scroll"),TEXT("RMB / Esc")};
    const TCHAR* A1[]={TEXT("选择并出发"),TEXT("移动地图"),TEXT("缩放地图"),TEXT("取消")};
    const TCHAR* A2[]={TEXT("Launch"),TEXT("Pan map"),TEXT("Zoom"),TEXT("Cancel")};
    for(int i=0;i<4;i++){Text(726,434+i*27,L(Z[i],E[i]),12,Faint);Text(863,434+i*27,L(A1[i],A2[i]),12,White,true);}
    const bool Hot=OnProtection(Hover)&&!bDown;
    const V Corner=ProtectionRow.Min,Size=ProtectionRow.GetSize();
    Box(Corner.X,Corner.Y,Size.X,Size.Y,Hot?ATColor(82,70,54):ATColor(55,59,62));++Layer;
    Box(727,557,24,24,bProtectLanding||Hot?Amber:Faint);
    Text(764,557,L(TEXT("开启降落保护"),TEXT("Landing protection")),14,bProtectLanding?Amber:White,true);
    ++Layer;
    if(!bProtectLanding)Box(729,559,20,20,Ink);
    else{
        Line({732,569},{737,574},Ink,3.2);Line({737,574},{746,563},Ink,3.2);
    }
    const bool TooNear=Active&&!Valid;
    const FString Landing=bProtectLanding?L(TEXT("本次着陆免摔伤"),TEXT("No fall damage on landing")):
        L(TEXT("着陆由先锋自行负责"),TEXT("Land at your own risk"));
    Text(728,611,TooNear?L(TEXT("目标过近，请选 20 米外"),TEXT("Choose a point 20 m away")):Landing,13,Amber,true);
    Text(728,646,bProtectLanding?L(TEXT("保护在首次落地后解除。"),TEXT("Ends at the first landing.")):
        L(TEXT("请自备降落伞或喷气背包。"),TEXT("Bring a parachute or jetpack.")),12,White);
    Text(728,670,L(TEXT("按同高度估算，山体和建筑"),TEXT("Assumes level terrain. Hills")),12,White);
    Text(728,694,L(TEXT("可能改变实际落点。"),TEXT("or buildings can stop you.")),12,White);
    return Layer;
}


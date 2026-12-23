#pragma once
#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"
#include "UObject/StrongObjectPtr.h"
class AArcPad;
class AFGCharacterPlayer;
class AFGMinimapCaptureActor;
class UTexture2D;
class SArcDestination final : public SLeafWidget {
public:
    SLATE_BEGIN_ARGS(SArcDestination){} SLATE_END_ARGS()
    void Construct(const FArguments&, AArcPad* InPad, AFGCharacterPlayer* InPerson);
    bool Open();
    void Close();
    bool ProtectsLanding() const {return bProtectLanding;}
    virtual bool SupportsKeyboardFocus() const override {return true;}
    virtual FVector2D ComputeDesiredSize(float) const override {return {1040,760};}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32,const FWidgetStyle&,bool) const override;
    virtual FReply OnKeyDown(const FGeometry&,const FKeyEvent&) override;
    virtual FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent&) override;
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&) override;
    virtual FReply OnMouseMove(const FGeometry&,const FPointerEvent&) override;
    virtual FReply OnMouseWheel(const FGeometry&,const FPointerEvent&) override;
    FVector2D AtUV(FVector2D UV) const {return (UV-Center)*Zoom+FVector2D(.5,.5);}
    FVector2D ToUV(FVector2D XY)const {return (XY-FVector2D(.5,.5))/Zoom+Center;}
    FVector2D MapPoint(const FGeometry&,FVector2D Screen)const;
    FVector2D ScreenPoint(const FGeometry&,FVector2D UV)const;
private:
    struct FPin {FVector2D Pos;FString Name;FLinearColor Tint;};
    TArray<FPin> Pins;
    TWeakObjectPtr<AArcPad> Pad;
    TWeakObjectPtr<AFGCharacterPlayer> Person;
    TWeakObjectPtr<APlayerController> PC;
    TWeakObjectPtr<AFGMinimapCaptureActor> Capture;
    TWeakObjectPtr<UGameViewportClient> View;
    TArray<TStrongObjectPtr<UTexture2D>> Textures;
    FSlateBrush Tiles[4];
    FVector2D Center{.5,.5},Origin{},Hover{-1,-1},Start{},Before{};
    double Zoom=1;
    bool bDown=false,bDrag=false,WasCursor=false;
    bool bProtectLanding=true,bPressProtection=false;
    void ClampCenter();
    FVector World(FVector2D UV)const;
};


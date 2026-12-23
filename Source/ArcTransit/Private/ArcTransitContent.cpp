#include "ArcTransitContent.h"
#include "ArcPad.h"
#include "ArcCommon.h"
#include "FGCharacterPlayer.h"
#include "FGSchematicManager.h"
#include "FGRecipeManager.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
DEFINE_LOG_CATEGORY(LogArcTransit);
void UArcPadDesc::Configure(UClass* Original)
{
    mBuildableClass=AArcPad::StaticClass();
    auto* Pad=GetMutableDefault<AArcPad>();
    Pad->Prepare();
    mDisplayName=Pad->mDisplayName;
    mDescription=Pad->mDescription;
    mCategory=UFGItemDescriptor::GetCategory(Original);
    mSubCategories.Reset(); UFGItemDescriptor::GetSubCategories(Original,mSubCategories);
    auto* Icon=ATX::Asset<UTexture2D>(TEXT("T_AT_Arc"));
    auto* Small=Icon?Icon:UFGItemDescriptor::GetSmallIcon(Original);
    auto* Big=Icon?Icon:UFGItemDescriptor::GetBigIcon(Original);
    UFGItemDescriptor::SetSmallIcon(GetClass(),Small);
    UFGItemDescriptor::SetBigIcon(GetClass(),Big);

    // Keep only resources assigned to the native templates, never world actors or widgets.
    TemplateAssets.Reset();
    if(Small)TemplateAssets.Emplace(Small);
    if(Big&&Big!=Small)TemplateAssets.Emplace(Big);
    TArray<UObject*> Components;
    Pad->GetDefaultSubobjects(Components);
    for(auto* C:Components){
        auto* Part=Cast<UStaticMeshComponent>(C);
        if(Part&&Part->GetStaticMesh())TemplateAssets.Emplace(Part->GetStaticMesh().Get());
    }
}
void UArcPadRecipe::Configure(UClass* Original)
{
    mDisplayNameOverride=true;
    mDisplayName=GetDefault<UArcPadDesc>()->mDisplayName;
    mProduct={FItemAmount(UArcPadDesc::StaticClass(),1)};
    mIngredients=Original->GetDefaultObject<UFGRecipe>()->GetIngredients();
    for(auto& I:mIngredients)I.Amount*=3;
    mProducedIn.Reset();
    for(auto& C:UFGRecipe::GetProducedIn(Original))if(C)mProducedIn.Add(TSoftClassPtr<UObject>(C.Get()));
    mManufactoringDuration=1.f;
}
UArcPadUnlock::UArcPadUnlock(){mRecipes={UArcPadRecipe::StaticClass()};}
UArcPadSchematic::UArcPadSchematic(){
    mType=ESchematicType::EST_Custom;
    mTechTier=4;
    mDisplayName=ATX::PadName();
    mTimeToComplete=0;
    mUnlocks.Add(CreateDefaultSubobject<UArcPadUnlock>(TEXT("ArcPad")));
}
UArcTransitWorld::UArcTransitWorld(){bRootModule=true;mSchematics.Add(UArcPadSchematic::StaticClass());}
void UArcTransitWorld::DispatchLifecycleEvent(ELifecyclePhase Phase){
    auto* Origin=ATX::Game<UFGRecipe>(TEXT("Recipe_PipeHyperStart"));
    if(Phase==ELifecyclePhase::CONSTRUCTION&&Origin){
        if(auto* Desc=ATX::Game<UFGItemDescriptor>(TEXT("Buildable/Factory/PipeHyperStart/Desc_PipeHyperStart"))){
            GetMutableDefault<UArcPadDesc>()->Configure(Desc);
            GetMutableDefault<UArcPadRecipe>()->Configure(Origin);
            for(const auto& Part:GetDefault<UArcPadRecipe>()->GetIngredients())
                UE_LOG(LogArcTransit,Log,TEXT("Build part %s x%d"), *GetNameSafe(Part.ItemClass.Get()),Part.Amount);
        }
    }
    Super::DispatchLifecycleEvent(Phase);
    UWorld* W=GetWorld();
    if(Phase!=ELifecyclePhase::INITIALIZATION||!W||!Origin||W->GetNetMode()!=NM_Standalone)return;
    TSharedRef<FTimerHandle> Handle=MakeShared<FTimerHandle>();
    W->GetTimerManager().SetTimer(*Handle,FTimerDelegate::CreateWeakLambda(this,[Handle,Origin,W](){
        if(!W->HasBegunPlay())return;
        auto* R=AFGRecipeManager::Get(W);auto* S=AFGSchematicManager::Get(W);
        auto* P=Cast<AFGCharacterPlayer>(UGameplayStatics::GetPlayerCharacter(W,0));
        if(!P||!R||!S||!R->IsRecipeAvailable(Origin))return;
        if(!S->IsSchematicPurchased(UArcPadSchematic::StaticClass()))S->GiveAccessToSchematic(UArcPadSchematic::StaticClass(),P);
        if(!R->IsRecipeAvailable(UArcPadRecipe::StaticClass()))R->AddAvailableRecipes(GetDefault<UArcPadUnlock>()->GetRecipesToUnlock());
        W->GetTimerManager().ClearTimer(*Handle);
        UE_LOG(LogArcTransit,Log,TEXT("Unlocked Electromagnetic Human Launcher with Hypertube Entrance"));
    }),2.f,true,1.f);
}


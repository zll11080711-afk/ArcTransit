#pragma once
#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"
#include "Module/GameWorldModule.h"
#include "Resources/FGBuildingDescriptor.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "ArcTransitContent.generated.h"

UCLASS()
class ARCTRANSIT_API UArcPadDesc final : public UFGBuildingDescriptor
{
    GENERATED_BODY()
public:
    void Configure(UClass* Original);
private:
    // Native class defaults predate world loading. GC skips their late asset assignments.
    TArray<TStrongObjectPtr<UObject>> TemplateAssets;
};
UCLASS()
class ARCTRANSIT_API UArcPadRecipe final : public UFGRecipe
{
    GENERATED_BODY()
public:
    void Configure(UClass* Original);
};
UCLASS()
class ARCTRANSIT_API UArcPadUnlock final : public UFGUnlockRecipe
{
    GENERATED_BODY()
public:
    UArcPadUnlock();
};
UCLASS()
class ARCTRANSIT_API UArcPadSchematic final : public UFGSchematic
{
    GENERATED_BODY()
public:
    UArcPadSchematic();
};
UCLASS()
class ARCTRANSIT_API UArcTransitWorld final : public UGameWorldModule
{
    GENERATED_BODY()
public:
    UArcTransitWorld();
    virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};


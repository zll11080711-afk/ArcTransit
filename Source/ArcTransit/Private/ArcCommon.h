#pragma once
#include "CoreMinimal.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
DECLARE_LOG_CATEGORY_EXTERN(LogArcTransit,Log,All);
namespace ATX {
inline FString L(const TCHAR* Z,const TCHAR* E){return FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName()==TEXT("zh")?Z:E;}
inline FText T(const TCHAR* Z,const TCHAR* E){return FText::FromString(L(Z,E));}
inline FText PadName(){return T(TEXT("人体电磁弹射装置"),TEXT("Electromagnetic Human Launcher"));}
template<class T> T* Asset(const FString& Name,const TCHAR* Path=TEXT("/ArcTransit/")){
    return LoadObject<T>(nullptr,*(FString(Path)+Name+TEXT(".")+Name));
}
template<class T> UClass* Game(const FString& Name){
    const FString S=TEXT("/Game/FactoryGame/")+Name+TEXT(".")+FPaths::GetCleanFilename(Name)+TEXT("_C");
    return LoadClass<T>(nullptr,*S);
}
}


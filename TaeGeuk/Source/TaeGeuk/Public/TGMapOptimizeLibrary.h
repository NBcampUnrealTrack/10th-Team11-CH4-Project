// 맵 최적화용으로 추가한 코드
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TGMapOptimizeLibrary.generated.h"

UCLASS()
class TAEGEUK_API UTGMapOptimizeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	UFUNCTION(BlueprintCallable, Category = "Map|Optimize", meta = (WorldContext = "WorldContextObject"))
	static FString RemoveUnseenFoliage(UObject* WorldContextObject, FVector2D AreaMin, FVector2D AreaMax, float MarginCm, bool bDryRun);
#endif
};

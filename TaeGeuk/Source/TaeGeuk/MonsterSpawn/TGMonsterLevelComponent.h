#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TGMonsterLevelComponent.generated.h"

UCLASS(BlueprintType)
class TAEGEUK_API UTGMonsterLevelComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTGMonsterLevelComponent();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category = "Monster")
	int32 MonsterLevel = 1;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};

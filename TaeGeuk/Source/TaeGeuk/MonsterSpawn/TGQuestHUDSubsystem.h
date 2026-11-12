#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "TGQuestHUDSubsystem.generated.h"

class UTGHUDWidget;

UCLASS()
class TAEGEUK_API UTGQuestHUDSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	UFUNCTION()
	void QuestChanged(FName QuestId, FTGHuntQuestProgress Progress);
	void FindWidget();
	void Refresh();

	UPROPERTY()
	TObjectPtr<UDataTable> Table;
	TWeakObjectPtr<UTGHUDWidget> Widget;
	TWeakObjectPtr<UTGSpawnHistory> History;
	FTimerHandle WidgetTimer;
};

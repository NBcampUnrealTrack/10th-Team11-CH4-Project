#pragma once

#include "CoreMinimal.h"
#include "Engine/TriggerBox.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "TGVillageTutorialExit.generated.h"

UCLASS()
class TAEGEUK_API ATGVillageTutorialExit : public ATriggerBox
{
	GENERATED_BODY()

public:
	ATGVillageTutorialExit();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditInstanceOnly, Category = "Tutorial Exit")
	TObjectPtr<AActor> RoadBarrier;

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial Exit")
	TSoftObjectPtr<UWorld> Destination;

private:
	UFUNCTION()
	void QuestChanged(FName Id, FTGHuntQuestProgress Progress);

	UFUNCTION()
	void PlayerEntered(AActor* Trigger, AActor* Other);

	void ApplyProgress(ETGHuntQuestState State);

	bool bOpen = false;
	bool bTravelling = false;
};

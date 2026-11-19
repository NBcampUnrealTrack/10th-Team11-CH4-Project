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

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditInstanceOnly, Category = "Tutorial Exit")
	TObjectPtr<AActor> RoadBarrier;

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial Exit")
	TSoftObjectPtr<UWorld> Destination;

	/** 촌장과 대화한 뒤 연습을 마치지 않았을 때 막 앞에 'F 연습 건너뛰고 떠나기'를 띄우는 거리 */
	UPROPERTY(EditAnywhere, Category = "Tutorial Exit", meta = (ClampMin = "100"))
	float SkipPromptDistance = 350.f;

private:
	UFUNCTION()
	void QuestChanged(FName Id, FTGHuntQuestProgress Progress);

	UFUNCTION()
	void PlayerEntered(AActor* Trigger, AActor* Other);

	void ApplyProgress(ETGHuntQuestState State);

	bool bOpen = false;
	bool bTravelling = false;
};

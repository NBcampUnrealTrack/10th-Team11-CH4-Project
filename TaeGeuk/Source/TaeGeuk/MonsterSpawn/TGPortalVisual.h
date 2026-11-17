#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "TGPortalVisual.generated.h"

class UNiagaraComponent;
class USceneComponent;

// 포탈의 외형만 담당한다. 충돌, 퀘스트 완료, 맵 이동은 기존 포탈이 담당한다.
UCLASS(Blueprintable)
class TAEGEUK_API ATGPortalVisual : public AActor
{
	GENERATED_BODY()
public:
	ATGPortalVisual();

	UFUNCTION(BlueprintCallable, Category = "Portal|Visual")
	void SetPortalAvailable(bool bAvailable);
	UFUNCTION(BlueprintPure, Category = "Portal|Visual")
	bool IsPortalAvailable() const { return bPortalAvailable; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// BP에서 메시, 빛, 추가 이펙트를 이 컴포넌트 아래에 배치한다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal|Visual")
	TObjectPtr<USceneComponent> VisualRoot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Portal|Visual")
	TObjectPtr<UNiagaraComponent> Effect;

	// None이면 퀘스트를 구독하지 않고 SetPortalAvailable로 직접 제어한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal|Condition")
	FName RequiredQuest;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal|Condition")
	bool bAllowSkippedQuest = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal|Condition")
	bool bInitiallyAvailable = false;

	// 잠긴 외형/열린 외형, 사운드, 등장 연출을 추가할 수 있다. 초기 상태에도 한 번 호출한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Portal|Visual")
	void OnPortalAvailabilityChanged(bool bAvailable);

private:
	friend class FTGPortalVisualTest;
	UFUNCTION()
	void QuestChanged(FName Id, FTGHuntQuestProgress Progress);
	void RefreshAvailability();
	UPROPERTY(Transient)
	TObjectPtr<UTGSpawnHistory> History;
	bool bPortalAvailable = false;
	bool bVisualInitialized = false;
};

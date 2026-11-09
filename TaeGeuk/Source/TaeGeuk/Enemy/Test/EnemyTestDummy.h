#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "EnemyTestDummy.generated.h"

class UCapsuleComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

// 애니메이션이나 플레이어 캐릭터 없이 적 AI를 시험하려고 두는 가짜 플레이어.
// 적이 플레이어처럼 노리고 때린다. 옵션으로 좌우로 움직이거나 주변 적을 반격해 경직을 볼 수 있다.
// 판정과 머리 위 표시는 서버(호스트) 기준이다.
UCLASS()
class TAEGEUK_API AEnemyTestDummy : public APawn
{
	GENERATED_BODY()

public:
	AEnemyTestDummy();

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "Dummy")
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere, Category = "Dummy")
	TObjectPtr<UStaticMeshComponent> Body;

	// 어느 쪽을 보는지 알 수 있게 앞에 붙인 표시.
	UPROPERTY(VisibleAnywhere, Category = "Dummy")
	TObjectPtr<UStaticMeshComponent> Nose;

	UPROPERTY(VisibleAnywhere, Category = "Dummy")
	TObjectPtr<UTextRenderComponent> InfoText;

	// 좌우로 왔다 갔다 하면 적이 따라 도는지, 시선 고정 뒤 옆으로 비켜서 빗나가는지 볼 수 있다.
	UPROPERTY(EditAnywhere, Category = "Dummy|Move")
	bool bMoveSideToSide = false;

	UPROPERTY(EditAnywhere, Category = "Dummy|Move", meta = (EditCondition = "bMoveSideToSide"))
	float MoveDistance = 400.f;

	// 가운데를 지날 때의 속도(cm/s).
	UPROPERTY(EditAnywhere, Category = "Dummy|Move", meta = (EditCondition = "bMoveSideToSide"))
	float MoveSpeed = 200.f;

	// 주기적으로 주변 적을 때려 경직, 넉백, 슈퍼아머를 확인한다.
	UPROPERTY(EditAnywhere, Category = "Dummy|Counter")
	bool bCounterAttack = true;

	UPROPERTY(EditAnywhere, Category = "Dummy|Counter", meta = (EditCondition = "bCounterAttack"))
	float CounterInterval = 3.f;

	UPROPERTY(EditAnywhere, Category = "Dummy|Counter", meta = (EditCondition = "bCounterAttack"))
	float CounterRadius = 250.f;

	UPROPERTY(EditAnywhere, Category = "Dummy|Counter", meta = (EditCondition = "bCounterAttack"))
	float CounterDamage = 5.f;

	// 맞을 때마다 화면 왼쪽 위에 로그를 남긴다. 타격 간격을 눈으로 확인하는 용도.
	UPROPERTY(EditAnywhere, Category = "Dummy")
	bool bPrintHits = true;

private:
	void CounterAttack();
	void UpdateInfoText();

	FTimerHandle CounterTimer;
	FVector StartLocation = FVector::ZeroVector;
	float MoveTime = 0.f;
	int32 HitCount = 0;
	double LastHitTime = -1.0;
	float LastHitGap = 0.f;
};

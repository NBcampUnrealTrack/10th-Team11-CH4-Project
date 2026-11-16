#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyGroundBlast.generated.h"

class UDamageType;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraComponent;
class UNiagaraSystem;
class UStaticMeshComponent;

// 술사가 바닥에 까는 장판. 놓인 자리에서 WarnTime 동안 범위를 보여준 뒤 터지면서
// 원 안의 플레이어(와 등록된 테스트 더미)에게 피해를 준다. 판정은 서버에서만 한다.
UCLASS()
class TAEGEUK_API AEnemyGroundBlast : public AActor
{
	GENERATED_BODY()

public:
	AEnemyGroundBlast();

	// 시전한 적이 스폰을 끝내기 전에 부른다. 서버 전용.
	void SetDamage(float InDamage, TSubclassOf<UDamageType> InDamageTypeClass);

protected:
	virtual void BeginPlay() override;

	// 범위 표시가 차오르는 동안에만 돈다.
	virtual void Tick(float DeltaSeconds) override;

	// 풀에 가리지 않게 적의 공격 범위 표시와 같은 평면 메시로 깐다.
	UPROPERTY(VisibleAnywhere, Category = "Blast")
	TObjectPtr<UStaticMeshComponent> IndicatorMesh;

	UPROPERTY(EditAnywhere, Category = "Blast")
	float Radius = 220.f;

	// 놓인 뒤 터지기까지(초). 플레이어가 보고 빠져나갈 시간이다.
	UPROPERTY(EditAnywhere, Category = "Blast")
	float WarnTime = 1.2f;

	// 적의 공격 범위 표시와 같은 머티리얼을 쓴다. CosHalfAngle, Fill 파라미터를 받는다.
	UPROPERTY(EditAnywhere, Category = "Blast")
	TObjectPtr<UMaterialInterface> IndicatorMaterial;

	// 놓인 순간부터 터질 때까지 장판 자리에 튼다. 곧 무언가 솟는다는 것을 알린다. 모든 머신에서 보인다.
	UPROPERTY(EditAnywhere, Category = "Blast|Effect")
	TObjectPtr<UNiagaraSystem> WarnEffect;

	UPROPERTY(EditAnywhere, Category = "Blast|Effect")
	FVector WarnEffectScale = FVector::OneVector;

	// 터지는 순간 장판 자리에 튼다. 모든 머신에서 보인다.
	UPROPERTY(EditAnywhere, Category = "Blast|Effect")
	TObjectPtr<UNiagaraSystem> BlastEffect;

	UPROPERTY(EditAnywhere, Category = "Blast|Effect")
	FVector BlastEffectScale = FVector::OneVector;

	// 터진 뒤 사라지기까지(초). 바로 지우면 멀티캐스트가 닿기 전에 액터가 사라진다.
	UPROPERTY(EditAnywhere, Category = "Blast|Effect")
	float BlastLingerTime = 0.5f;

private:
	// 서버 전용.
	void Explode();

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Explode();

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> IndicatorDynamicMaterial;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> WarnEffectComponent;

	double StartTime = 0.0;

	float Damage = 0.f;
	TSubclassOf<UDamageType> DamageTypeClass;
};

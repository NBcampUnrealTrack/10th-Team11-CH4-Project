#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CheonmaSwordWave.generated.h"

class UBoxComponent;
class UDamageType;
class UProjectileMovementComponent;

// 천마검을 휘두를 때마다 날아가는 검기. 곧게 날아가며 닿은 플레이어에게 한 번씩 피해를 주고 지나간다.
// 벽은 통과하고, 정해진 거리를 다 날면 사라진다. 판정은 서버에서만 한다.
// 외형은 BP에서 붙이고, 속도는 BP에서 Movement 컴포넌트의 Initial Speed / Max Speed로 바꾼다.
UCLASS()
class TAEGEUK_API ACheonmaSwordWave : public AActor
{
	GENERATED_BODY()

public:
	ACheonmaSwordWave();

	// 쏜 스킬이 스폰을 끝내기 전에 부른다. 서버 전용.
	void InitWave(float InDamage, TSubclassOf<UDamageType> InDamageTypeClass, float Range, float InKnockbackStrength);

protected:
	virtual void BeginPlay() override;

	// X가 날아가는 방향이고 Y가 검기의 폭이다.
	UPROPERTY(VisibleAnywhere, Category = "SwordWave")
	TObjectPtr<UBoxComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "SwordWave")
	TObjectPtr<UProjectileMovementComponent> Movement;

private:
	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void HitActor(AActor* OtherActor);

	float Damage = 0.f;
	float KnockbackStrength = 0.f;
	TSubclassOf<UDamageType> DamageTypeClass;

	// 한 검기가 같은 플레이어를 두 번 때리지 않게 한다.
	TArray<TWeakObjectPtr<AActor>> HitActors;
};

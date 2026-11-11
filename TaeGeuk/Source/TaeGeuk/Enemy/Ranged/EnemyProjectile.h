#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyProjectile.generated.h"

class UDamageType;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

// 원거리 적이 던지는 투사체. 곧게 날아가 처음 닿은 플레이어(와 등록된 테스트 더미)에게 피해를 주고 사라진다.
// 다른 적은 그냥 지나가고 벽에 닿으면 사라진다. 판정은 서버에서만 한다.
// 속도는 BP에서 Movement 컴포넌트의 Initial Speed / Max Speed로 바꾼다.
UCLASS()
class TAEGEUK_API AEnemyProjectile : public AActor
{
	GENERATED_BODY()

public:
	AEnemyProjectile();

	// 쏜 적이 스폰을 끝내기 전에 부른다. 서버 전용.
	void SetDamage(float InDamage, TSubclassOf<UDamageType> InDamageTypeClass);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<USphereComponent> Collision;

	// 외형만 담당한다. 충돌은 Collision이 한다.
	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> Movement;

private:
	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleStop(const FHitResult& ImpactResult);

	float Damage = 0.f;
	TSubclassOf<UDamageType> DamageTypeClass;
};

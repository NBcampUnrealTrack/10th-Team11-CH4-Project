#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TGKunaiProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

UCLASS()
class TAEGEUK_API ATGKunaiProjectile : public AActor
{
	GENERATED_BODY()

public:
	ATGKunaiProjectile();
	// 피격음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kunai")
	TObjectPtr<class USoundBase> KunaiHitSound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kunai")
	float KunaiHitVolume = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kunai")
	float KunaiHitPitch = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kunai")
	float KunaiHitRandomPitch = 0.1f;

	void PlayKunaiHitSound() const;

protected:
	virtual void BeginPlay() override;

	// 쿠나이 충돌 범위
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kunai")
	TObjectPtr<USphereComponent> CollisionComponent;

	// 쿠나이 외형
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kunai")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	// 쿠나이 이동 처리
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kunai")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	// 쿠나이 충돌 처리
	UFUNCTION()
	void OnKunaiHit(
		UPrimitiveComponent* HitComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		FVector NormalImpulse,
		const FHitResult& Hit
	);

	// 쿠나이 Overlap 처리
	UFUNCTION()
	void OnKunaiBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult
	);

	// 대상에게 쿠나이 피해 적용
	bool ApplyKunaiDamage(AActor* OtherActor);
public:
	virtual void Tick(float DeltaTime) override;

	// 쿠나이 공격력
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kunai")
	float Damage = 10.f;

	// 각성 쿠나이 관통 여부
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kunai")
	bool bCanPierce = false;

	// 이미 피해를 준 대상 목록
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kunai")
	TSet<TObjectPtr<AActor>> HitActors;
};

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "TGPlayerCharacter.generated.h"

UCLASS()
class TAEGEUK_API ATGPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ATGPlayerCharacter();



protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	// 플레이어 이동 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> MoveAction;

	// 플레이어 입력 매핑 컨텍스트
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputMappingContext> DefaultMappingContext;

	// 회피 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> DodgeAction;

	// 패링 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> ParryAction;

	// 카메라 시점 회전 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> LookAction;
public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	// 플레이어 이동 처리
	void Move(const struct FInputActionValue& Value);

	// 카메라 시점 회전 처리
	void Look(const FInputActionValue& Value);

	// 회피 이동 거리
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float DodgeDistance = 600.f;

	// 회피 이동 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float DodgeDuration = 0.25f;

	// 패링 판정 지속시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float ParryDuration = 0.2f;

	// 회피 무적 지속시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float DodgeInvincibleDuration = 0.2f;

	// 기본 공격 진행 여부
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	bool bIsAttacking = false;

	// 기본 공격 판정 거리
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float BasicAttackRange = 200.f;

	// 기본 공격 데미지
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float BasicAttackDamage = 20.f;

	// 기본 공격 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> BasicAttackAction;

	// 기본 공격 쿨타임
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float BasicAttackCooldown = 0.5f;

	// 기본 공격 쿨타임 남은 시간
	float BasicAttackCooldownRemainingTime = 0.f;

	// 회피 무적 남은 시간
	float DodgeInvincibleRemainingTime = 0.f;

	// 패링 남은 시간
	float ParryRemainingTime = 0.f;

	// 회피 진행 방향
	FVector DodgeDirection;

	// 회피 남은 시간
	float DodgeRemainingTime = 0.f;

	// 회피 및 패링 처리
	void Dodge();
	void Parry();

	// 현재 패링 중인지 확인
	bool IsParrying() const;

	// 현재 회피 무적 상태인지 확인
	bool IsInvincible() const;

	// 기본 공격 처리
	void BasicAttack();
};

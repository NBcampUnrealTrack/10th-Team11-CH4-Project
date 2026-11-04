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

	// 패링 스테미나 소모량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float ParryStaminaCost = 30.f;

	// Q 발도 입력 액션
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<class UInputAction> DrawSwordAction;

	// 발도 돌진 거리
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Skill")
	float DrawSwordDistance = 800.f;

	// 발도 돌진 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Skill")
	float DrawSwordDuration = 0.15f;

	// 발도 공격 배율
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Skill")
	float DrawSwordDamageMultiplier = 2.5f;

	// 발도 쿨타임
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Skill")
	float DrawSwordCooldown = 6.f;

	// 발도 쿨타임 남은 시간
	float DrawSwordCooldownRemainingTime = 0.f;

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

	// 일반 회피 스테미나 소모량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float DodgeStaminaCost = 20.f;

	// 2초 이내 재회피 스테미나 소모량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float RepeatedDodgeStaminaCost = 40.f;

	// 재회피 판정 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float DodgeRepeatInterval = 2.f;

	// 마지막 회피 시각
	float LastDodgeTime = -1000.f;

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

	// 현재 스테미나
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	float CurrentStamina = 100.f;

	// 기본 최대 스테미나
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float BaseMaxStamina = 100.f;

	// 레벨당 최대 스테미나 증가량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float StaminaPerLevel = 5.f;

	// 반지로 증가하는 최대 스테미나
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float RingStaminaBonus = 0.f;

	// 현재 최대 스테미나
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Combat")
	float MaxStamina = 100.f;

	// 초당 스테미나 자연 회복량
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Combat")
	float StaminaRecoveryRate = 2.f;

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

	// 현재 패링의 성공 환급 처리 여부
	bool bParrySuccessHandled = false;

	// 회피 진행 방향
	FVector DodgeDirection;

	// 회피 남은 시간
	float DodgeRemainingTime = 0.f;

	// 회피 및 패링 처리
	void Dodge();
	void Parry();

	// 현재 패링 중인지 확인
	bool IsParrying() const;

	// 패링 성공 처리
	void OnParrySuccess();

	// 현재 회피 무적 상태인지 확인
	bool IsInvincible() const;

	// 기본 공격 처리
	void BasicAttack();
};

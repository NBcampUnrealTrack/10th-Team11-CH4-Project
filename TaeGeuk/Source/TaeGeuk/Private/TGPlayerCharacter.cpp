#include "TGPlayerCharacter.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Controller.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "GameFramework/PlayerController.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Animation/AnimMontage.h"
#include "Sound/SoundBase.h"
#include "Animation/AnimInstance.h" 
#include "Animation/AnimNotifies/AnimNotify.h"
#include "TGKunaiProjectile.h"
#include "Enemy/EnemyCharacter.h"
#include "Components/AudioComponent.h"
#include "TGGameInstance.h"
#include "CheonmaHealthComponent.h"
#include "EngineUtils.h"
#include "Components/SkeletalMeshComponent.h"
#include "Component/TGEquipmentComponent.h"
#include "DrawDebugHelpers.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "NiagaraFunctionLibrary.h"
#include "Notifies/TGAnimNotify_AttackHit.h"
#include "Particles/ParticleSystem.h"
// Sets default values
ATGPlayerCharacter::ATGPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// 컨트롤러 회전에 캐릭터 방향을 종속시키지 않음
	bUseControllerRotationYaw = false;

	// 이동 방향을 바라보도록 설정
	GetCharacterMovement()->bOrientRotationToMovement = true;

	// 회전 속도 설정
	GetCharacterMovement()->RotationRate = FRotator(0.f, 720.f, 0.f);
	// 장비용 컴포넌트
	EquipmentComponent = CreateDefaultSubobject<UTGEquipmentComponent>(TEXT("EquipmentComponent"));
}

// Called when the game starts or when spawned
void ATGPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	// 블루프린트에 배치한 검 충돌 박스 찾기
	TArray<UBoxComponent*> BoxComponents;
	GetComponents<UBoxComponent>(BoxComponents);

	for (UBoxComponent* Box : BoxComponents)
	{
		if (Box->GetFName() == TEXT("Sword_Box"))
		{
			SwordBox = Box;
			break;
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("[PlayerCharacter] BeginPlay 실행"));
	UpdateComboMontage();
	BuildBasicAttackSections();
	EquipmentComponent->OnEquipmentChanged.AddDynamic(this, &ThisClass::HandleEquipChanged);
	// 게임 인스턴스 가져오기
	UTGGameInstance* GameInstance = Cast<UTGGameInstance>(GetGameInstance());

	// 레벨업 이벤트 등록
	if (GameInstance)
	{
		GameInstance->OnLevelUp.AddUniqueDynamic(this, &ATGPlayerCharacter::OnPlayerLevelUp);
	}

	// 변경된 현재 레벨 가져오기
	const int32 CurrentLevel = GameInstance ? GameInstance->GetLevel() : 0;

	// 게임 시작 위치 저장
	StartTransform = GetActorTransform();
	//호리병 시작할때 안보이게 바꾸기
	GourdMesh = FindComponentByTag<USceneComponent>(GourdComponentTag);
	if (GourdMesh)
	{
		GourdMesh->SetVisibility(false);
	}
	// 플레이어 컨트롤러 가져오기
	APlayerController* PlayerController = Cast<APlayerController>(Controller);

	if (PlayerController)
	{
		// 로컬 플레이어의 입력 서브시스템 가져오기
		UEnhancedInputLocalPlayerSubsystem* Subsystem =
			PlayerController->GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();

		if (Subsystem)
		{
			// 플레이어 입력 매핑 등록
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
	}

	// 몽타주 노티파이 신호 받을 수 있게 등록
	if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		AnimInstance->OnPlayMontageNotifyBegin.AddUniqueDynamic(this, &ATGPlayerCharacter::OnMontageNotifyBegin);
		AnimInstance->OnMontageBlendingOut.AddUniqueDynamic(this, &ATGPlayerCharacter::OnAnyMontageBlendingOut);
	}


	RecalcStats();
	CurrentHealth = MaxHealth;
	CurrentStamina = MaxStamina;
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
}


// 레벨업 시 최대 체력 및 스태미나 갱신
void ATGPlayerCharacter::OnPlayerLevelUp(int32 NewLevel)
{
	//계산식 전부 여기 함수로 이동됨
	RecalcStats();
}
// Called every frame
void ATGPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 발도 종료 후 카메라 180도 회전
	if (bIsDrawSwordCameraTurning && Controller)
	{
		DrawSwordCameraTurnElapsed += DeltaTime;

		// 회전 진행 비율 계산
		const float Alpha = FMath::Clamp(
			DrawSwordCameraTurnElapsed / DrawSwordCameraTurnDuration,
			0.f,
			1.f
		);

		// 적중 대상을 빠르게 확보하고 회전 끝에서 부드럽게 감속함
		const float TurnAlpha = FMath::InterpEaseOut(0.f, 1.f, Alpha, 2.f);

		// 시작 각도에서 180도 회전
		FRotator CameraRotation = Controller->GetControlRotation();
		CameraRotation.Yaw = DrawSwordCameraStartYaw + (180.f * TurnAlpha);

		Controller->SetControlRotation(CameraRotation);

		// 회전 종료
		if (Alpha >= 1.f)
		{
			bIsDrawSwordCameraTurning = false;
			DrawSwordCameraTurnElapsed = 0.f;
		}
	}

	// 회전 상태 관리
	const bool bIsDodging = DodgeRemainingTime > 0.f;

	const bool bShouldFaceCamera = !bIsDodging && (bIsAttacking || IsParrying() || bIsThrowingKunai);
	const bool bShouldLockRotation =
		bShouldFaceCamera || bIsDodging ||
		bIsDrawingSword || bIsDrawSwordCameraTurning;

	GetCharacterMovement()->bOrientRotationToMovement =
		!bShouldLockRotation;


	if (bShouldFaceCamera)
	{
		FRotator CameraRotation = GetControlRotation();
		CameraRotation.Pitch = 0.f;
		CameraRotation.Roll = 0.f;

		SetActorRotation(CameraRotation);
	}
	// 회피 시간 관리
	if (DodgeRemainingTime > 0.f)
	{
		DodgeRemainingTime -= DeltaTime;

		// 회피 종료
		if (DodgeRemainingTime <= 0.f)
		{
			DodgeRemainingTime = 0.f;
			GetCharacterMovement()->StopMovementImmediately();
		}
	}
	// 회피 무적 시간 관리
	if (DodgeInvincibleRemainingTime > 0.f)
	{
		DodgeInvincibleRemainingTime -= DeltaTime;

		if (DodgeInvincibleRemainingTime <= 0.f)
		{
			DodgeInvincibleRemainingTime = 0.f;
		}
	}

	// 발도 무적 시간 관리
	if (DrawSwordInvincibleRemainingTime > 0.f)
	{
		DrawSwordInvincibleRemainingTime -= DeltaTime;

		if (DrawSwordInvincibleRemainingTime <= 0.f)
		{
			DrawSwordInvincibleRemainingTime = 0.f;
		}
	}

	// 패링 시간 관리
	if (ParryRemainingTime > 0.f)
	{
		ParryRemainingTime -= DeltaTime;

		// 패링 종료
		if (ParryRemainingTime <= 0.f)
		{
			ParryRemainingTime = 0.f;

			// 패링에 실패했다면 플레이어에게 강한 경직 및 넉백 적용
			if (!bParrySuccessHandled)
			{
				ApplyHitStun(
					HeavyHitStunDuration,
					FVector::ZeroVector,
					0.f,
					false
				);
			}

			UE_LOG(LogTemp, Warning, TEXT("패링 종료!"));
		}
	}

	// 반격 가능 시간 관리
	if (bCounterAttackReady)
	{
		CounterAttackRemainingTime -= DeltaTime;

		// 제한 시간이 지나면 반격 기회 종료
		if (CounterAttackRemainingTime <= 0.f)
		{
			CounterAttackRemainingTime = 0.f;
			bCounterAttackReady = false;
			bCounterAttackActive = false;
			bComboQueuedAfterDodgeAttack = false;
			bComboAfterCounter = false;
		}
	}
	// 기본 공격 쿨타임 관리
	//if (BasicAttackCooldownRemainingTime > 0.f)
	//{
	//	BasicAttackCooldownRemainingTime -= DeltaTime;
	//
	//	if (BasicAttackCooldownRemainingTime <= 0.f)
	//	{
	//		BasicAttackCooldownRemainingTime = 0.f;
	//	}
	//}

	// 발도 쿨타임 관리
	if (DrawSwordCooldownRemainingTime > 0.f)
	{
		DrawSwordCooldownRemainingTime =
			FMath::Max(0.f, DrawSwordCooldownRemainingTime - DeltaTime);

		// UI에 남은 쿨타임 전달
		OnSkillCooldownChanged.Broadcast(
			static_cast<uint8>(ETGSkillSlot::Q),
			DrawSwordCooldownRemainingTime,
			DrawSwordCooldown
		);
	}

	// 발도 돌진 처리
	if (bIsDrawingSword)
	{
		DrawSwordElapsedTime += DeltaTime;

		// 이동은 DrawSword()에서 건 루트 모션 힘이 처리함

		// 돌진 종료
		if (DrawSwordElapsedTime >= DrawSwordDuration)
		{
			bIsDrawingSword = false;
			DrawSwordElapsedTime = 0.f;

			// 적과의 이동 충돌 복구
			SetDrawSwordEnemyCollisionIgnored(false);


			// 돌진 종료 후 공격 대기 시작
			DrawSwordAttackDelayRemainingTime = 0.2f;
			bDrawSwordAttackPending = true;
		}
		

	}

	// 발도 공격 대기 시간 관리
	if (bDrawSwordAttackPending)
	{
		DrawSwordAttackDelayRemainingTime -= DeltaTime;

		if (DrawSwordAttackDelayRemainingTime <= 0.f)
		{
			DrawSwordAttackDelayRemainingTime = 0.f;
			bDrawSwordAttackPending = false;

			// 발도 공격 판정 실행
			ApplyDrawSwordDamage();

			// 적중했을 때만 카메라 180도 회전
			if (bDrawSwordHit && Controller)
			{
				DrawSwordCameraStartYaw = Controller->GetControlRotation().Yaw;
				DrawSwordCameraTurnElapsed = 0.f;
				bIsDrawSwordCameraTurning = true;
			}
		}
	}

	// 쿠나이 쿨타임 감소
	if (KunaiCooldownRemainingTime > 0.f)
	{
		KunaiCooldownRemainingTime =
			FMath::Max(0.f, KunaiCooldownRemainingTime - DeltaTime);

		// UI에 남은 쿨타임 전달
		OnSkillCooldownChanged.Broadcast(
			static_cast<uint8>(ETGSkillSlot::E),
			KunaiCooldownRemainingTime,
			KunaiCooldown
		);
	}

	// 피격 후 무적 시간 감소
	if (HitInvincibleRemainingTime > 0.f)
	{
		HitInvincibleRemainingTime = FMath::Max(
			0.f,
			HitInvincibleRemainingTime - DeltaTime
		);
	}

	// 피격 경직 시간 관리
	if (HitStunRemainingTime > 0.f)
	{
		HitStunRemainingTime = FMath::Max(
			0.f,
			HitStunRemainingTime - DeltaTime
		);
	}

	// 스테미나 자연 회복
	if (CurrentStamina < MaxStamina)
	{
		CurrentStamina += StaminaRecoveryRate * DeltaTime;

		// 최대 스테미나를 초과하지 않도록 제한
		CurrentStamina = FMath::Min(CurrentStamina, MaxStamina);
	}

	// 호리병 쿨타임 감소
	if (HealCooldownRemainingTime > 0.f)
	{
		HealCooldownRemainingTime = FMath::Max(
			0.f,
			HealCooldownRemainingTime - DeltaTime
		);
	}

	// 호리병 회복 처리
	if (bIsHealing)
	{
		// 이번 프레임에 실제로 회복할 시간 계산
		const float HealStepTime = FMath::Min(
			DeltaTime,
			HealDuration - HealElapsedTime
		);

		HealElapsedTime += HealStepTime;

		// 0.6초에 걸쳐 총 회복량을 나누어 회복
		CurrentHealth = FMath::Min(
			CurrentHealth + HealTotalAmount * (HealStepTime / HealDuration),
			MaxHealth
		);

		// 체력 변경 이벤트 전달
		OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

		// 회복 종료
		if (HealElapsedTime >= HealDuration)
		{
			bIsHealing = false;
			HealElapsedTime = 0.f;

			// 이동 속도 원복
			//GetCharacterMovement()->MaxWalkSpeed = HealOriginalWalkSpeed;
		}
	}
}

// Called to bind functionality to input
void ATGPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// Enhanced Input 컴포넌트로 변환
	UEnhancedInputComponent* EnhancedInputComponent =
		Cast<UEnhancedInputComponent>(PlayerInputComponent);

	if (EnhancedInputComponent)
	{
		// IA_Move 입력 연결
		EnhancedInputComponent->BindAction(
			MoveAction,
			ETriggerEvent::Triggered,
			this,
			&ATGPlayerCharacter::Move
		);
		EnhancedInputComponent->BindAction(
			MoveAction, 
			ETriggerEvent::Completed, 
			this, 
			&ATGPlayerCharacter::StopMoveInput
		);
		// 카메라 시점 회전 입력 연결
		EnhancedInputComponent->BindAction(
			LookAction,
			ETriggerEvent::Triggered,
			this,
			&ATGPlayerCharacter::Look
		);
		// 회피 입력 연결
		EnhancedInputComponent->BindAction(
			DodgeAction,
			ETriggerEvent::Started,
			this,
			&ATGPlayerCharacter::Dodge
		);

		// 패링 입력 연결
		EnhancedInputComponent->BindAction(
			ParryAction,
			ETriggerEvent::Started,
			this,
			&ATGPlayerCharacter::Parry
		);

		// 기본 공격 연결
		EnhancedInputComponent->BindAction(
			BasicAttackAction,
			ETriggerEvent::Started,
			this,
			&ATGPlayerCharacter::TryBasicAttack
		);

		// Q 발도 입력
		EnhancedInputComponent->BindAction(
			DrawSwordAction,
			ETriggerEvent::Started,
			this,
			&ATGPlayerCharacter::DrawSword
		);
		// E 쿠나이 입력
		EnhancedInputComponent->BindAction(
			KunaiAction,
			ETriggerEvent::Started,
			this,
			&ATGPlayerCharacter::ThrowKunai
		);

		// R 각성 입력
		EnhancedInputComponent->BindAction(
			AwakeningAction,
			ETriggerEvent::Started,
			this,
			&ATGPlayerCharacter::ActivateAwakening
		);

		// V 호리병 입력
		EnhancedInputComponent->BindAction(
			HealAction,
			ETriggerEvent::Started,
			this,
			&ATGPlayerCharacter::UseHealingPotion
		);
	}


}

// 플레이어 이동 처리
void ATGPlayerCharacter::Move(const FInputActionValue& Value)
{
	// 각성 몽타주 중에는 이동 입력 무시
	if (IsAwakeningMontagePlaying() || !Controller) return;
	
	//if (bIsDead || bIsFinalAttacking) return; // 사망 또는 파이널 어택 실행 중에는 행동 불가 -> CanMove로 옮겨짐

// 입력받은 WASD 방향값
	FVector2D MovementVector = Value.Get<FVector2D>();

	// 실제 키 입력 상태 확인
	APlayerController* PlayerController = Cast<APlayerController>(Controller);

	if (PlayerController)
	{
		const bool bWDown = PlayerController->IsInputKeyDown(EKeys::W);
		const bool bSDown = PlayerController->IsInputKeyDown(EKeys::S);
		const bool bADown = PlayerController->IsInputKeyDown(EKeys::A);
		const bool bDDown = PlayerController->IsInputKeyDown(EKeys::D);

		// W와 S 동시 입력 시 먼저 누른 방향 유지
		if (bWDown && bSDown)
		{
			if (bMoveForwardPressed)
				MovementVector.X = 1.f;
			else if (bMoveBackwardPressed)
				MovementVector.X = -1.f;
			else
				MovementVector.X = 0.f;
		}
		else
		{
			MovementVector.X = bWDown ? 1.f : (bSDown ? -1.f : 0.f);
		}

		// A와 D 동시 입력 시 먼저 누른 방향 유지
		if (bADown && bDDown)
		{
			if (bMoveLeftPressed)
				MovementVector.Y = -1.f;
			else if (bMoveRightPressed)
				MovementVector.Y = 1.f;
			else
				MovementVector.Y = 0.f;
		}
		else
		{
			MovementVector.Y = bDDown ? 1.f : (bADown ? -1.f : 0.f);
		}

		// 현재 유효한 방향 입력 상태 저장
		bMoveForwardPressed = bWDown && (!bSDown || MovementVector.X > 0.f);
		bMoveBackwardPressed = bSDown && (!bWDown || MovementVector.X < 0.f);
		bMoveLeftPressed = bADown && (!bDDown || MovementVector.Y < 0.f);
		bMoveRightPressed = bDDown && (!bADown || MovementVector.Y > 0.f);
	}

	// 컨트롤러가 바라보는 방향 기준으로 이동
	const FRotator ControlRotation = Controller->GetControlRotation();
	// 좌우 회전만 사용
	const FRotator YawRotation(0.f, ControlRotation.Yaw, 0.f);
	// 전방 및 오른쪽 방향 계산
	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	//이동 안되도 방향은 기록
	MoveInputDirection = (ForwardDirection * MovementVector.X + RightDirection * MovementVector.Y).GetSafeNormal();

	// 공격 중 복귀 모션 중 이동 입력 → 복귀 모션 취소
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		if (UAnimMontage* ActiveMontage = AnimInstance->GetCurrentActiveMontage())
		{
			if (IsRecoverySection(AnimInstance->Montage_GetCurrentSection(ActiveMontage)))
			{
				AnimInstance->Montage_Stop(RecoveryCancelBlendTime, ActiveMontage);
			}
		}
	}

	if (!CanMove()) return;
	// 실제 이동 입력 전달
	AddMovementInput(ForwardDirection, MovementVector.X);
	AddMovementInput(RightDirection, MovementVector.Y);
}
void ATGPlayerCharacter::StopMoveInput()
{
	MoveInputDirection = FVector::ZeroVector;

	bMoveForwardPressed = false;
	bMoveBackwardPressed = false;
	bMoveLeftPressed = false;
	bMoveRightPressed = false;
}
// 회피 처리
void ATGPlayerCharacter::Dodge()
{
	// 사망, 각성기 애니메이션,파이널 어택 또는 피격 경직 중에는 행동 불가
	if (bIsDead  || bIsFinalAttacking ||
		HitStunRemainingTime > 0.f || IsAwakeningMontagePlaying() 
		|| GetCharacterMovement()->IsFalling() || (bIsThrowingKunai && !IsInRecoverySection()))
	{
		return;
	}

	// 회피 중이거나 패링 중이거나 회피 시간이 잘못 설정된 경우 무시
	if (DodgeRemainingTime > 0.f || ParryRemainingTime > 0.f || DodgeDuration <= 0.f)
	{
		return;
	}

	// 현재 시각과 마지막 회피 시각 비교
	const float CurrentTime = GetWorld()->GetTimeSeconds();

	// 직전 회피로부터 2초 이내라면 재회피 비용 적용
	const bool bIsRepeatedDodge =
		(CurrentTime - LastDodgeTime) <= DodgeRepeatInterval;

	const float RequiredStamina = bIsRepeatedDodge
		? RepeatedDodgeStaminaCost
		: DodgeStaminaCost;

	// 스테미나가 부족하면 회피 불가
	if (CurrentStamina < RequiredStamina)
	{
		return;
	}

	// 회피 스테미나 소모
	CurrentStamina -= RequiredStamina;

	// 마지막 회피 시각 갱신
	LastDodgeTime = CurrentTime;

	// 현재 이동 입력 방향 가져오기
	DodgeDirection = MoveInputDirection;

	// 입력이 없으면 캐릭터 정면으로 회피
	if (DodgeDirection.IsNearlyZero())
	{
		DodgeDirection = GetActorForwardVector();
	}

	// 수평 방향으로 정규화
	DodgeDirection.Z = 0.f;
	DodgeDirection.Normalize();

	// 회피 방향을 바라보도록 회전
	SetActorRotation(DodgeDirection.Rotation());

	// 회피 시간 설정
	DodgeRemainingTime = DodgeDuration;

	// 회피 시작 시 무적 시간 설정
	DodgeInvincibleRemainingTime = DodgeInvincibleDuration;

	// 회피 시작 속도 적용
	LaunchCharacter(
		DodgeDirection * (DodgeDistance / DodgeDuration),
		true,
		false
	);
	bJustDodgeHandled = false;
	//회피 이펙트 재생
	bDodgeAttackUsed = false;
	bIsAttacking = false;
	QueuedComboIndex = INDEX_NONE;
	PlayEffects(DodgeMontage, DodgeSound);
}

// 패링 처리
void ATGPlayerCharacter::Parry()
{
	// 사망, 공격 중, 각성기 시전중, 파이널 어택 또는 피격 경직 중에는 행동 불가
	if (bIsDead || bIsFinalAttacking ||
		HitStunRemainingTime > 0.f || IsAwakeningMontagePlaying())
	{
		return;
	}

	// 이미 패링 중이거나 회피 중이면 패링 불가
	if (ParryRemainingTime > 0.f || DodgeRemainingTime > 0.f)
	{
		return;
	}

	// 스테미나가 부족하면 패링 불가
	if (CurrentStamina < ParryStaminaCost)
	{
		return;
	}

	// 패링 스테미나 소모
	CurrentStamina -= ParryStaminaCost;

	// 새로운 패링 시도이므로 성공 처리 상태 초기화
	bParrySuccessHandled = false;

	// 패링 판정 시간 시작
	ParryRemainingTime = ParryDuration;
	// 패링 이펙트 재생
	PlayEffects(ParryMontage, ParrySound);

	UE_LOG(LogTemp, Warning, TEXT("패링 시작!"));
}

// 현재 패링 중인지 확인
bool ATGPlayerCharacter::IsParrying() const
{
	return ParryRemainingTime > 0.f;
}

// 패링 성공 처리
void ATGPlayerCharacter::OnParrySuccess()
{
	// 패링 중이 아니거나 이미 환급했다면 무시
	if (!IsParrying() || bParrySuccessHandled)
	{
		return;
	}

	// 성공 환급은 한 번만 처리
	bParrySuccessHandled = true;

	// 패링 성공 후 기본 공격으로 반격 가능
	bCounterAttackReady = true;
	CounterAttackRemainingTime = CounterAttackWindow;

	// 패링 성공 시 플레이어에게 강한 경직 및 넉백 적용
	ApplyHitStun(
		HeavyHitStunDuration,
		-GetActorForwardVector(),
		500.f
	);

	// 패링 성공 횟수 누적
	AddDodgeParrySuccess();

	// 패링 성공 시 기 충전

	AddQi(ParryQiGain);
	CurrentStamina = FMath::Min(
		CurrentStamina + ParryStaminaCost,
		MaxStamina
	);
	//패링 성공 재생
	PlayEffects(SuccessParryMontage, SuccessParrySound);
}


// 현재 무적 상태인지 확인
bool ATGPlayerCharacter::IsInvincible() const
{
	const UAnimInstance* AnimInstance =
		GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;

	return DodgeInvincibleRemainingTime > 0.f
		|| DrawSwordInvincibleRemainingTime > 0.f
		|| HitInvincibleRemainingTime > 0.f
		|| bIsFinalAttacking
		|| (AnimInstance
			&& AwakeningMontage
			&& AnimInstance->Montage_IsPlaying(AwakeningMontage));
}

// 피격 경직 적용
void ATGPlayerCharacter::ApplyHitStun(
	float StunDuration,
	const FVector& KnockbackDirection,
	float KnockbackStrength,
	bool bInterruptMontage
)
{
	// 사망 상태에서는 적용하지 않음
	if (bIsDead)
	{
		return;
	}

	// 경직 시간 적용
	HitStunRemainingTime = FMath::Max(
		HitStunRemainingTime,
		StunDuration
	);
	if (bInterruptMontage)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_Stop(0.1f);
		}
	}
	// 넉백 적용
	if (KnockbackStrength > 0.f)
	{
		FVector LaunchDirection = KnockbackDirection.GetSafeNormal();

		LaunchCharacter(
			LaunchDirection * KnockbackStrength,
			true,
			true
		);
	}
}

// 카메라 시점 회전 처리
void ATGPlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookVector = Value.Get<FVector2D>();

	if (!Controller)
	{
		return;
	}

	// 자동 카메라 회전 중에는 수동 회전 입력 무시
	if (bIsDrawSwordCameraTurning)
	{
		return;
	}

	FRotator ControlRotation = Controller->GetControlRotation();

	// 좌우 회전
	ControlRotation.Yaw += LookVector.X;

	// 상하 회전 (Pitch 제한)
	ControlRotation.Pitch = FMath::Clamp(
		ControlRotation.Pitch + LookVector.Y,
		-60.0f,
		60.0f
	);

	// Roll 고정
	ControlRotation.Roll = 0.0f;

	Controller->SetControlRotation(ControlRotation);
}
// Q 발도
void ATGPlayerCharacter::DrawSword()
{
	// 사망, 공격 중, 파이널 어택, 피격 경직 또는 각성 몽타주 중에는 행동 불가
	if (bIsDead || bIsFinalAttacking ||
		HitStunRemainingTime > 0.f || IsAwakeningMontagePlaying())
	{
		return;
	}

	// 쿨타임 중이면 실행하지 않음
	if (DrawSwordCooldownRemainingTime > 0.f)
	{
		return;
	}

	// 실행 불가능한 상태라면 발도 실행하지 않음
	if (DodgeRemainingTime > 0.f
		|| IsParrying()
		|| bIsDrawingSword
		|| DrawSwordDuration <= 0.f
		|| DrawSwordDistance <= 0.f)
	{
		return;
	}

	// 카메라가 바라보는 방향 가져오기
	DrawSwordDirection = GetControlRotation().Vector();

	// 지면 방향으로만 돌진하도록 높이 방향 제거
	DrawSwordDirection.Z = 0.f;
	DrawSwordDirection.Normalize();

	// 발도 시작 시 카메라 정면을 바라보도록 회전
	SetActorRotation(DrawSwordDirection.Rotation());

	// 돌진 시작 위치 저장
	DrawSwordStartLocation = GetActorLocation();

	// 돌진 시간 초기화 및 시작
	DrawSwordElapsedTime = 0.f;
	bDrawSwordHit = false;

	// 발도 중 적과의 이동 충돌 무시
	SetDrawSwordEnemyCollisionIgnored(true);

	// 돌진은 루트 모션 힘으로 캐릭터 이동에 맡겨 바닥을 따라가며 낮은 턱을 넘음
	// 같은 시간 · 거리로 가고, 끝나면 멈춤
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		TSharedPtr<FRootMotionSource_ConstantForce> Dash = MakeShared<FRootMotionSource_ConstantForce>();
		Dash->InstanceName = TEXT("DrawSwordDash");
		Dash->AccumulateMode = ERootMotionAccumulateMode::Override;
		Dash->Priority = 500;
		Dash->Force = DrawSwordDirection * (DrawSwordDistance / DrawSwordDuration);
		Dash->Duration = DrawSwordDuration;
		Dash->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
		Dash->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
		Dash->FinishVelocityParams.SetVelocity = FVector::ZeroVector;
		Movement->ApplyRootMotionSource(Dash);
	}

	bIsDrawingSword = true;

	// 발도 돌진 무적 시간 설정
	DrawSwordInvincibleRemainingTime = DrawSwordDuration;

	// 쿨타임 시작
	DrawSwordCooldownRemainingTime = DrawSwordCooldown;
	// UI에 쿨타임 시작 알림
	OnSkillCooldownChanged.Broadcast(
		static_cast<uint8>(ETGSkillSlot::Q),
		DrawSwordCooldownRemainingTime,
		DrawSwordCooldown
	);

	// 발도 몽타주 및 사운드 재생
	PlayEffects(DrawSwordMontage, DrawSwordSound);
}

// 발도 중 적 충돌 무시 설정
void ATGPlayerCharacter::SetDrawSwordEnemyCollisionIgnored(bool bIgnore)
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Target = *It;

		if (!Target || Target == this)
		{
			continue;
		}

		// 일반 몬스터 또는 보스인지 확인
		const bool bIsEnemy = Cast<AEnemyCharacter>(Target) != nullptr;
		const bool bIsBoss =
			Target->FindComponentByClass<UCheonmaHealthComponent>() != nullptr;

		if (bIsEnemy || bIsBoss)
		{
			GetCapsuleComponent()->IgnoreActorWhenMoving(Target, bIgnore);
		}
	}
}

// 발도 공격 판정
void ATGPlayerCharacter::ApplyDrawSwordDamage()
{
	// 죽었다면 발도 중단
	if (bIsDead) return;

	// 돌진 경로의 시작과 끝
	FVector Start = DrawSwordStartLocation;
	FVector End = DrawSwordStartLocation
		+ DrawSwordDirection * DrawSwordDistance;

	// 경로를 따라 구형 충돌 판정
	TArray<FHitResult> HitResults;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);

	FCollisionShape CollisionShape =
		FCollisionShape::MakeSphere(100.f);

	GetWorld()->SweepMultiByObjectType(
		HitResults,
		Start,
		End,
		FQuat::Identity,
		ObjectParams,
		CollisionShape,
		QueryParams
	);

	// 같은 대상에게 중복 피해가 들어가지 않도록 처리
	TSet<AActor*> HitActors;

	for (const FHitResult& Hit : HitResults)
	{
		AActor* HitActor = Hit.GetActor();

		if (!HitActor || HitActors.Contains(HitActor))
		{
			continue;
		}

		// 기본 공격 피해량 × 발도 배율
		float Damage = GetCurrentAttackPower() * DrawSwordDamageMultiplier;

		// 각성 중에는 발도 피해량 추가 강화
		if (bIsAwakened)
		{
			Damage *= 1.5f;
		}
		Damage = GetRandomizedDamage(Damage);
		// 일반 몬스터인지 확인
		AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(HitActor);

		if (Enemy)
		{
			if (Enemy->IsDead())
			{
				continue;
			}

			HitActors.Add(HitActor);

			UGameplayStatics::ApplyDamage(
				Enemy,
				Damage,
				GetController(),
				this,
				nullptr
			);
			PlayHitFeedback(Enemy);
			AddQi(DrawSwordQiGain);

			bDrawSwordHit = true;

			UE_LOG(LogTemp, Warning,
				TEXT("[DrawSword] Target: %s | Damage: %.1f | HP: %.1f / %.1f"),
				*Enemy->GetName(),
				Damage,
				Enemy->GetHealth(),
				Enemy->GetMaxHealth());

			continue;
		}

		// 보스 체력 컴포넌트 확인
		UCheonmaHealthComponent* BossHealth =
			HitActor->FindComponentByClass<UCheonmaHealthComponent>();

		if (!BossHealth || BossHealth->IsDead() ||
			BossHealth->IsTransitionPending())
		{
			continue;
		}

		HitActors.Add(HitActor);

		// 보스에게 피해 전달
		UGameplayStatics::ApplyDamage(
			HitActor,
			Damage,
			GetController(),
			this,
			nullptr
		);
		PlayHitFeedback(HitActor);
		AddQi(DrawSwordQiGain);

		bDrawSwordHit = true;

		UE_LOG(LogTemp, Warning,
			TEXT("[DrawSword] Boss: %s | Damage: %.1f | HP: %.1f / %.1f"),
			*HitActor->GetName(),
			Damage,
			BossHealth->GetCurrentHP(),
			BossHealth->GetMaxHP());
	}
}
// 파이널 피해를 대상 하나에 넣음. 관통 검기 · 좌우 굴절 연출이 대상마다 한 번씩 부를 수 있게 따로 뺌
bool ATGPlayerCharacter::DamageFinalTarget(AActor* Target)
{
	// 저장한 검기 게이지를 0~3 범위로 제한
	const int32 EnergyIndex = FMath::Clamp(
		FMath::RoundToInt(FinalAttackSwordEnergy),
		0,
		3
	);

	// 검기 게이지에 따른 피해 배율
	const float NormalDamageMultipliers[4] =
	{
		15.f, 20.f, 25.f, 30.f
	};

	// 보스 최대 체력 비례 피해량
	const float BossDamageRates[4] =
	{
		0.10f, 0.11f, 0.13f, 0.15f
	};

	if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Target))
	{
		if (Enemy->IsDead())
		{
			return false;
		}
		const float Previous = Enemy->GetHealth();
		const float Damage = GetRandomizedDamage(
			GetCurrentAttackPower() *
			NormalDamageMultipliers[EnergyIndex] );
		UGameplayStatics::ApplyDamage(Enemy, Damage, GetController(), this, nullptr);
		PlayHitFeedback(Enemy);
		return Enemy->GetHealth() < Previous;
	}

	UCheonmaHealthComponent* BossHealth = Target ? Target->FindComponentByClass<UCheonmaHealthComponent>() : nullptr;
	if (!BossHealth || BossHealth->IsDead() || BossHealth->IsTransitionPending())
	{
		return false;
	}
	const float Previous = BossHealth->GetCurrentHP();
	const float Damage = GetRandomizedDamage(
		BossHealth->GetMaxHP() *
		BossDamageRates[EnergyIndex] );
	UGameplayStatics::ApplyDamage(Target, Damage, GetController(), this, nullptr);
	PlayHitFeedback(Target);
	return BossHealth->GetCurrentHP() < Previous;
}

// 파이널 어택 공격 판정
void ATGPlayerCharacter::ApplyFinalAttackDamage()
{
	// 전투 연출(관통 검기)이 붙어 있으면 검기가 날아가며 대상마다 DamageFinalTarget을 부름
	if (OnPiercingFinalRelease.ExecuteIfBound())
	{
		return;
	}

	APlayerController* PlayerController =
		Cast<APlayerController>(GetController());

	if (!PlayerController)
	{
		return;
	}

	int32 ViewportX = 0;
	int32 ViewportY = 0;
	PlayerController->GetViewportSize(ViewportX, ViewportY);

	// 화면 안에 있는 대상만 공격
	auto IsOnScreen = [&](AActor* Target) -> bool
		{
			if (!Target)
			{
				return false;
			}

			FVector Origin;
			FVector Extent;
			Target->GetActorBounds(false, Origin, Extent);

			FVector2D ScreenPosition;

			if (!PlayerController->ProjectWorldLocationToScreen(
				Origin, ScreenPosition))
			{
				return false;
			}

			return ScreenPosition.X >= 0.f
				&& ScreenPosition.X <= ViewportX
				&& ScreenPosition.Y >= 0.f
				&& ScreenPosition.Y <= ViewportY;
		};

	TSet<AActor*> DamagedActors;

	// 일반 몬스터 공격
	for (TActorIterator<AEnemyCharacter> It(GetWorld()); It; ++It)
	{
		AEnemyCharacter* Enemy = *It;

		if (!Enemy || Enemy->IsDead() || !IsOnScreen(Enemy))
		{
			continue;
		}

		DamagedActors.Add(Enemy);
		DamageFinalTarget(Enemy);
	}

	// 보스 공격
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Boss = *It;

		if (!Boss || DamagedActors.Contains(Boss) || !IsOnScreen(Boss))
		{
			continue;
		}

		UCheonmaHealthComponent* BossHealth =
			Boss->FindComponentByClass<UCheonmaHealthComponent>();

		if (!BossHealth || BossHealth->IsDead() ||
			BossHealth->IsTransitionPending())
		{
			continue;
		}

		DamageFinalTarget(Boss);
		DamagedActors.Add(Boss);
	}
}
// 쿠나이 발사 시작
void ATGPlayerCharacter::ThrowKunai()
{
	UE_LOG(LogTemp, Warning, TEXT("[Kunai] ThrowKunai 진입"));

	// 사망, 파이널 어택, 피격 경직 또는 각성 몽타주 중에는 행동 불가
	if (bIsDead || bIsFinalAttacking ||
		HitStunRemainingTime > 0.f || IsAwakeningMontagePlaying())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Kunai] 상태 제한 - Dead=%d, Attacking=%d, FinalAttack=%d, HitStun=%.2f"),
			bIsDead, bIsAttacking, bIsFinalAttacking, HitStunRemainingTime);
		return;
	}

	// E 스킬 해금 여부 확인
	UTGGameInstance* GameInstance = GetGameInstance<UTGGameInstance>();
	if (!GameInstance || !GameInstance->IsSkillUnlocked(ETGSkillSlot::E))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Kunai] E 스킬 미해금 또는 GameInstance 없음"));

		return;
	}

	// 쿨타임 중이거나 투사체 클래스가 없으면 발사하지 않음
	if (KunaiCooldownRemainingTime > 0.f || !KunaiProjectileClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Kunai] Cooldown=%.2f, ProjectileClass=%s"),
			KunaiCooldownRemainingTime,
			KunaiProjectileClass ? TEXT("Valid") : TEXT("NULL"));

		return;
	}

	// 쿠나이 쿨타임 시작
	KunaiCooldownRemainingTime = KunaiCooldown;

	// UI에 쿨타임 시작 알림
	OnSkillCooldownChanged.Broadcast(
		static_cast<uint8>(ETGSkillSlot::E),
		KunaiCooldownRemainingTime,
		KunaiCooldown
	);

	// 쿠나이 시전 중 실제 점프
	LaunchCharacter(FVector(0.f, 0.f, 500.f), false, true);

	// 쿠나이 몽타주 및 사운드 재생
	PlayEffects(KunaiMontage, KunaiSound);

	// 쿠나이 몽타주 재생 상태 관리
	UAnimInstance* AnimInstance = GetMesh()
		? GetMesh()->GetAnimInstance()
		: nullptr;

	if (AnimInstance && KunaiMontage &&
		AnimInstance->Montage_IsPlaying(KunaiMontage))
	{
		bIsThrowingKunai = true;

		FOnMontageEnded EndDelegate;
		EndDelegate.BindUObject(
			this,
			&ATGPlayerCharacter::OnKunaiMontageEnded
		);

		AnimInstance->Montage_SetEndDelegate(EndDelegate, KunaiMontage);
	}
}

// 쿠나이 몽타주 종료 처리
void ATGPlayerCharacter::OnKunaiMontageEnded(
	UAnimMontage* Montage, bool bInterrupted)
{
	if (Montage == KunaiMontage)
	{
		bIsThrowingKunai = false;
	}
}
static FVector GetKunaiAimPoint(const AActor* Target)
{
	const USceneComponent* Root = Target ? Target->GetRootComponent() : nullptr;
	return Root ? Root->Bounds.Origin : FVector::ZeroVector;
}
// 화면 중앙 기준으로 쿠나이 타깃 탐색
AActor* ATGPlayerCharacter::FindKunaiTarget() const
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !GetWorld())
	{
		return nullptr;
	}

	// 화면 중앙 위치 가져오기
	int32 ViewportX = 0;
	int32 ViewportY = 0;
	PC->GetViewportSize(ViewportX, ViewportY);

	const FVector2D ScreenCenter(
		ViewportX * 0.5f,
		ViewportY * 0.5f
	);

	// 조준점 주변 타깃 탐색 범위
	const float TargetingRadius = 150.f;
	float ClosestDistanceSquared = FMath::Square(TargetingRadius);

	AActor* BestTarget = nullptr;

	// 월드 내 적 탐색
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Candidate = *It;
		if (!IsValid(Candidate))
		{
			continue;
		}

		// 살아 있는 일반 적인지 확인
		if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Candidate))
		{
			if (Enemy->IsDead())
			{
				continue;
			}
		}
		// 살아 있고 전환 중이 아닌 보스인지 확인
		else if (UCheonmaHealthComponent* Health =
			Candidate->FindComponentByClass<UCheonmaHealthComponent>())
		{
			if (Health->IsDead() || Health->IsTransitionPending())
			{
				continue;
			}
		}
		else
		{
			continue;
		}

		// 적의 화면상 위치 확인
		const FVector BoundsOrigin = GetKunaiAimPoint(Candidate);

		FVector2D ScreenPosition;
		if (!PC->ProjectWorldLocationToScreen(BoundsOrigin, ScreenPosition))
		{
			continue;
		}

		// 조준점과의 화면상 거리 계산
		const float DistanceSquared =
			FVector2D::DistSquared(ScreenCenter, ScreenPosition);

		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			BestTarget = Candidate;
		}
	}

	return BestTarget;
}

// 쿠나이 투사체 생성
void ATGPlayerCharacter::SpawnKunai()
{
	UE_LOG(LogTemp, Warning, TEXT("[Kunai] SpawnKunai 진입"));

	// 사망, 공격 또는 파이널 어택 실행 중에는 발사하지 않음
	if (bIsDead || bIsAttacking || bIsFinalAttacking || !KunaiProjectileClass)
	{
		return;
	}

	// 카메라가 바라보는 방향 가져오기
	FRotator CameraRotation = GetControlRotation();
	FVector KunaiDirection = CameraRotation.Vector();

	// 조준점에 가까운 적이 있으면 해당 적을 조준
	if (AActor* Target = FindKunaiTarget())
	{
		const FVector TargetLocation = GetKunaiAimPoint(Target);
		const FVector KunaiOrigin =
			GetActorLocation() + FVector(0.f, 0.f, 60.f);

		KunaiDirection = (TargetLocation - KunaiOrigin).GetSafeNormal();

		if (!KunaiDirection.IsNearlyZero())
		{
			CameraRotation = KunaiDirection.Rotation();
		}
	}

	// 쿠나이 생성 위치 설정
	FVector SpawnLocation =
		GetActorLocation() +
		FVector(0.f, 0.f, 60.f) +
		KunaiDirection * 100.f;

	// 쿠나이 생성 설정
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;

	// 쿠나이 생성
	ATGKunaiProjectile* Kunai = GetWorld()->SpawnActor<ATGKunaiProjectile>(
		KunaiProjectileClass,
		SpawnLocation,
		CameraRotation,
		SpawnParams
	);

	// 쿠나이 공격력 및 각성 관통 설정
	if (Kunai)
	{
		// 기본 공격력의 50% 적용
		Kunai->Damage = GetCurrentAttackPower() * 0.5f;

		// 각성 중에는 쿠나이 피해량 1.3배
		if (bIsAwakened)
		{
			Kunai->Damage *= 1.3f;
		}

		// 발사 시 각성 상태라면 관통 활성화
		Kunai->bCanPierce = bIsAwakened;
		if (KunaiSound)
		{
			Kunai->KunaiHitSound = KunaiSound;
		}
	}
}

// 호리병 사용
void ATGPlayerCharacter::UseHealingPotion()
{
	// 쿨타임 중이면 사용 불가(체력이 가득 차도 마실 수 있음)
	// 회복 동작 끊기보다 먼저 봐서, 쿨타임 중에 누르면 공격 동작을 끊지 않음
	if (HealCooldownRemainingTime > 0.f)
	{
		UE_LOG(LogTemp, Display, TEXT("[Heal] 쿨타임 %.1f초 남음"), HealCooldownRemainingTime);
		return;
	}

	// 기본 공격 · 회피 공격의 회복(마무리) 동작 중이면 끊고 바로 마심
	// 이동 입력이 회복 동작을 끊는 Move()와 같은 방식이고, 휘두르는 중에는 그대로 막힘
	if (bIsAttacking && !bIsDead && !bIsFinalAttacking)
	{
		if (UAnimInstance* RecoveryAnim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
		{
			// 기본/대쉬/전진 공격 공통: 현재 몽타주가 Recovery 섹션이면 끊음
			if (IsInRecoverySection())
			{
				RecoveryAnim->Montage_Stop(RecoveryCancelBlendTime, RecoveryAnim->GetCurrentActiveMontage());
				bIsAttacking = false;
				QueuedComboIndex = INDEX_NONE;
			}
		}
	}

	// 사망, 공격 중, 파이널 어택, 피격 경직,
// 발도, 쿠나이 투척, 회피, 패링 또는 각성 몽타주 중에는 사용 불가
	if (bIsDead || bIsAttacking || bIsFinalAttacking ||
		HitStunRemainingTime > 0.f || IsAwakeningMontagePlaying() ||
		bIsDrawingSword || KunaiShotsRemaining > 0 ||
		DodgeRemainingTime > 0.f || IsParrying())
	{
		// 마시지 못한 이유를 로그로 남김
		UE_LOG(LogTemp, Display, TEXT("[Heal] 막힘 - Dead=%d Attacking=%d Final=%d HitStun=%.2f AwakeMontage=%d DrawSword=%d Kunai=%d Dodge=%.2f Parry=%d"),
			bIsDead, bIsAttacking, bIsFinalAttacking, HitStunRemainingTime, IsAwakeningMontagePlaying(),
			bIsDrawingSword, KunaiShotsRemaining, DodgeRemainingTime, IsParrying());
		return;
	}

	// 회복 시간 및 이동 컴포넌트 확인
	if (HealDuration <= 0.f || !GetCharacterMovement())
	{
		return;
	}

	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (HealDuration <= 0.f || !GetCharacterMovement() || !HealMontage || !AnimInstance)
	{
		return;
	}
	if (PlayAnimMontage(HealMontage) <= 0.f)
	{
		return;
	}
	if (GourdMesh)
	{
		GourdMesh->SetVisibility(true);
	}
	// 회복 시작
	//bIsHealing = true;
	//HealElapsedTime = 0.f;

	// 최대 체력의 30%를 회복 목표량으로 설정
	//HealTotalAmount = MaxHealth * HealAmountRatio;

	// 쿨타임 시작
	HealCooldownRemainingTime = HealCooldown;
	bHealConsumed = false;
	// 기존 이동 속도 저장 후 50%로 감소
	HealOriginalWalkSpeed = GetCharacterMovement()->MaxWalkSpeed;
	GetCharacterMovement()->MaxWalkSpeed = HealOriginalWalkSpeed * 0.5f;
	// 몽타주가 끝나거나 끊기면 속도 복구
	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &ATGPlayerCharacter::OnHealMontageEnded);
	AnimInstance->Montage_SetEndDelegate(EndDelegate, HealMontage);
}
//실제 회복 처리
void ATGPlayerCharacter::BeginHealing()
{
	if (bIsDead || bIsHealing)
	{
		return;
	}

	bIsHealing = true;
	HealElapsedTime = 0.f;
	HealTotalAmount = MaxHealth * HealAmountRatio;
}
//속도 복구용
void ATGPlayerCharacter::OnHealMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->MaxWalkSpeed = HealOriginalWalkSpeed;
	}

	if (GourdMesh)
	{
		GourdMesh->SetVisibility(false);
	}

	// 회복은 HealStart 노티파이에서 시작함. 그 전에 끊기면 쿨타임을 돌려주고, 그 뒤면 회복을 끝까지 함
	if (bHealConsumed)
	{
		// 이미 회복을 시작했으면 Tick에서 끝까지 회복함
	}
	else if (bInterrupted)
	{
		// 쿨타임 환급
		HealCooldownRemainingTime = 0.f;

		// 진행 중인 회복 중단
		bIsHealing = false;
		HealElapsedTime = 0.f;
	}
	else
	{
		// 노티파이 없이 몽타주가 끝나면 이때 회복을 시작함
		BeginHealing();
	}
	bHealConsumed = false;
}
// 플레이어 피해 처리
float ATGPlayerCharacter::TakeDamage(
	float DamageAmount,
	FDamageEvent const& DamageEvent,
	AController* EventInstigator,
	AActor* DamageCauser)
{
	// 이미 사망했다면 피해 차단
	if (bIsDead)
	{
		bIsHealing = false;
		HealElapsedTime = 0.f;
		return 0.f;
	}

	// 패링 중 적의 공격을 받으면 패링 성공
	if (IsParrying())
	{
		AEnemyCharacter* AttackingEnemy = Cast<AEnemyCharacter>(DamageCauser);

		if (!AttackingEnemy && IsValid(EventInstigator))
		{
			AttackingEnemy = Cast<AEnemyCharacter>(
				EventInstigator->GetPawn()
			);
		}

		if (IsValid(AttackingEnemy))
		{
			// 적에게 피해 없이 경직 적용
			AttackingEnemy->ApplyParryStagger(GetController(), this);

			// 플레이어 패링 성공 처리
			OnParrySuccess();

			return 0.f;
		}
	}

	// 회피 무적 시간 중 공격을 받으면 저스트 회피 성공
	if (DodgeInvincibleRemainingTime > 0.f &&
		(IsValid(DamageCauser) && DamageCauser->IsA<AEnemyCharacter>() ||
			(IsValid(EventInstigator) &&
				IsValid(EventInstigator->GetPawn()) &&
				EventInstigator->GetPawn()->IsA<AEnemyCharacter>())))
	{
		// 한 번의 회피에서 성공 처리는 한 번만 진행
		if (!bJustDodgeHandled)
		{
			bJustDodgeHandled = true;

			// 회피 및 패링 성공 횟수 누적
			AddDodgeParrySuccess();

			// 저스트 회피 성공 시 기 충전
			AddQi(DodgeQiGain);

			// 저스트 회피 연출
			PlayEffects(JustDodgeMontage, JustDodgeSound);

			// 게임 전체 시간 감속
			UGameplayStatics::SetGlobalTimeDilation(
				GetWorld(),
				JustDodgeTimeDilation
			);

			// 시간 감속 복구 타이머 설정
			GetWorldTimerManager().SetTimer(
				JustDodgeTimerHandle,
				this,
				&ATGPlayerCharacter::RestoreTimeDilation,
				JustDodgeSlowDuration * JustDodgeTimeDilation,
				false
			);
		}

		return 0.f;
	}

	// 그 외 무적 상태라면 피해 차단
	if (IsInvincible())
	{
		return 0.f;
	}

	// 사망 시 진행 중인 전투 동작 정리
	bIsAttacking = false;
	BasicAttackComboIndex = INDEX_NONE;
	QueuedComboIndex = INDEX_NONE;
	bComboQueuedAfterDodgeAttack = false;

	bIsDrawingSword = false;
	DrawSwordElapsedTime = 0.f;
	DrawSwordAttackDelayRemainingTime = 0.f;
	bDrawSwordAttackPending = false;

	DodgeRemainingTime = 0.f;
	DodgeInvincibleRemainingTime = 0.f;
	DrawSwordInvincibleRemainingTime = 0.f;
	ParryRemainingTime = 0.f;

	// 쿠나이 연속 투척 중단
	GetWorldTimerManager().ClearTimer(KunaiThrowTimerHandle);
	KunaiShotsRemaining = 0;

	// 필살기 진행 상태 정리
	GetWorldTimerManager().ClearTimer(FinalAttackTimerHandle);
	bIsFinalAttacking = false;

	// 부모 클래스의 기본 피해 처리
	float ActualDamage = Super::TakeDamage(
		DamageAmount,
		DamageEvent,
		EventInstigator,
		DamageCauser
	);

	// 실제 적용할 피해량 제한
	ActualDamage = FMath::Clamp(ActualDamage, 0.f, CurrentHealth);

	// 체력 감소
	CurrentHealth -= ActualDamage;

	// 실제 피해를 받으면 피격 무적 시간 시작
	if (ActualDamage > 0.f)
	{
		HitInvincibleRemainingTime = HitInvincibleDuration;
	}

	// 체력이 0이 되면 사망 상태로 전환
	if (CurrentHealth <= 0.f)
	{
		CurrentHealth = 0.f;
		bIsDead = true;

		// 각성 타이머 정리
		GetWorldTimerManager().ClearTimer(AwakeningTimerHandle);

		// 각성 및 검기 초기화
		bIsAwakened = false;
		OnAwakeningStateChanged.Broadcast(false);
		CurrentSwordEnergy = 0.f;
		DodgeParrySuccessCount = 0;

		// 파이널 어택 상태 정리
		bIsFinalAttacking = false;

		// 사망 순간 이동 속도 정지
		GetCharacterMovement()->StopMovementImmediately();

		// 기존 전투 몽타주 중단
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_Stop(0.1f);
		}

		// 사망 애니메이션 재생
		if (DeathMontage)
		{
			PlayAnimMontage(DeathMontage);
		}

		// 일정 시간 후 부활 함수 호출
		if (bAutoRespawn)
		{
			GetWorldTimerManager().SetTimer(
				RespawnTimerHandle,
				this,
				&ATGPlayerCharacter::RespawnPlayer,
				RespawnDelay,
				false
			);
		}
	}

	// 사망하지 않았고 실제 피해를 받았다면 일반 피격 경직 적용
	else if (ActualDamage > 0.f)
	{
		ApplyHitStun(HitStunDuration);
		PlayEffects(HitReactMontage, HitReactSound);
	}

	// 체력 변경 이벤트 전달
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
	return ActualDamage;
}

// 저스트 회피 시간 감속 복구
void ATGPlayerCharacter::RestoreTimeDilation()
{
	// 게임 전체 시간 속도 원상복구
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.f);
}

// 사망 후 부활 처리
void ATGPlayerCharacter::RespawnPlayer()
{
	// 시작 위치로 이동
	SetActorTransform(StartTransform);

	// 이동 속도 초기화
	GetCharacterMovement()->StopMovementImmediately();

	// 체력 최대치로 회복
	CurrentHealth = MaxHealth;

	// 체력 변경 이벤트 전달
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	// 스태미나 최대치로 회복
	CurrentStamina = MaxStamina;

	// 피격 무적 시간 초기화
	HitInvincibleRemainingTime = 0.f;

	// 각성 및 검기 초기화
	GetWorldTimerManager().ClearTimer(AwakeningTimerHandle);
	bIsAwakened = false;
	OnAwakeningStateChanged.Broadcast(false);
	CurrentSwordEnergy = 0.f;
	DodgeParrySuccessCount = 0;

	// 전투 동작 상태 초기화
	bIsAttacking = false;
	bIsDrawingSword = false;
	bIsFinalAttacking = false;
	BasicAttackComboIndex = INDEX_NONE;
	QueuedComboIndex = INDEX_NONE;
	bComboQueuedAfterDodgeAttack = false;
	// 전투 관련 시간 초기화
	DodgeRemainingTime = 0.f;
	DodgeInvincibleRemainingTime = 0.f;
	DrawSwordInvincibleRemainingTime = 0.f;
	ParryRemainingTime = 0.f;
	DrawSwordElapsedTime = 0.f;
	DrawSwordAttackDelayRemainingTime = 0.f;
	bDrawSwordAttackPending = false;
	
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->Montage_Stop(0.f);
	}
	// 쿠나이 투척 상태 초기화
	GetWorldTimerManager().ClearTimer(KunaiThrowTimerHandle);
	KunaiShotsRemaining = 0;

	// 파이널 어택 타이머 초기화
	GetWorldTimerManager().ClearTimer(FinalAttackTimerHandle);

	// 사망 상태 해제
	bIsDead = false;
}

// 기 충전 처리
void ATGPlayerCharacter::AddQi(float Amount)
{
	if (Amount <= 0.f)
	{
		return;
	}

	CurrentQi = FMath::Clamp(
		CurrentQi + Amount,
		0.f,
		MaxQi
	);
}

// 검기 충전 처리
void ATGPlayerCharacter::AddSwordEnergy(float Amount)
{
	// 각성 중이 아니면 충전하지 않음
	if (!bIsAwakened || Amount <= 0.f)
	{
		return;
	}

	// 충전 전 검기 칸 수
	const int32 PreviousCells = FMath::FloorToInt(CurrentSwordEnergy);

	// 검기 충전
	CurrentSwordEnergy = FMath::Clamp(
		CurrentSwordEnergy + Amount,
		0.f,
		MaxSwordEnergy
	);

	// 충전 후 검기 칸 수
	const int32 CurrentCells = FMath::FloorToInt(CurrentSwordEnergy);

	// 새로 획득한 검기 칸만큼 각성 시간 연장
	const int32 GainedCells = CurrentCells - PreviousCells;

	if (GainedCells > 0)
	{
		const float RemainingTime =
			GetWorldTimerManager().GetTimerRemaining(AwakeningTimerHandle);

		if (RemainingTime > 0.f)
		{
			GetWorldTimerManager().SetTimer(
				AwakeningTimerHandle,
				this,
				&ATGPlayerCharacter::EndAwakening,
				RemainingTime + (GainedCells * AwakeningExtensionPerEnergy),
				false
			);
		}
	}
}
// 회피 및 패링 성공 횟수 누적
void ATGPlayerCharacter::AddDodgeParrySuccess()
{
	++DodgeParrySuccessCount;

	// 성공 2회마다 검기 1칸 충전
	if (DodgeParrySuccessCount >= 2)
	{
		DodgeParrySuccessCount -= 2;
		AddSwordEnergy(1.f);
	}
}
// 각성 상태 시작 처리, 윤민님 UI 각성 연출이 끝난 뒤 이 함수를 호출하도록 연결
void ATGPlayerCharacter::ActivateAwakening()
{
	// 사망, 파이널 어택 또는 피격 경직 중에는 행동 불가
	if (bIsDead || bIsFinalAttacking || HitStunRemainingTime > 0.f)
	{
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("Awakening Input Called!"));

	// GameInstance 가져오기
	UTGGameInstance* GameInstance = GetGameInstance<UTGGameInstance>();

	if (!GameInstance)
	{
		UE_LOG(LogTemp, Warning, TEXT("GameInstance is NULL!"));
		return;
	}

	if (!GameInstance->IsSkillUnlocked(ETGSkillSlot::R))
	{
		UE_LOG(LogTemp, Warning, TEXT("R Skill is NOT Unlocked!"));
		return;
	}

	// 이미 각성 중이면 파이널 어택 실행
	if (bIsAwakened)
	{
		ActivateFinalAttack();
		return;
	}

	// 각성 발동 전 기 게이지 확인
	UE_LOG(LogTemp, Warning, TEXT("Qi: %f / MaxQi: %f"), CurrentQi, MaxQi);

	// 기가 부족하면 각성 시작 불가
	if (CurrentQi < MaxQi)
	{
		return;
	}

	// 각성 상태 활성화
	bIsAwakened = true;
	// 각성 시작 시 성공 횟수 초기화
	DodgeParrySuccessCount = 0;

	// 각성 지속 시간 타이머 시작 (기본 20초)
	GetWorldTimerManager().SetTimer(
		AwakeningTimerHandle,
		this,
		&ATGPlayerCharacter::EndAwakening,
		AwakeningBaseDuration,
		false
	);

	// 각성 몽타주 및 사운드 재생
	PlayEffects(AwakeningMontage, AwakeningSound);
	// 타이머를 건 뒤에 알림(R 각성 연출이 이 신호를 받아 연출 동안 각성 타이머를 멈춤)
	OnAwakeningStateChanged.Broadcast(true);

	// 각성 발동에 사용한 기 소모
	CurrentQi = 0.f;

	// 각성 시작 시 검기 초기화
	CurrentSwordEnergy = 0.f;

	UE_LOG(LogTemp, Warning, TEXT("Awakening Activated!"));
}
// 각성 종료 처리
void ATGPlayerCharacter::EndAwakening()
{
	// 이미 각성이 종료됐다면 무시
	if (!bIsAwakened)
	{
		return;
	}

	// 각성 상태 종료
	bIsAwakened = false;
	OnAwakeningStateChanged.Broadcast(false);
	// 검기 초기화
	CurrentSwordEnergy = 0.f;

	// 회피 및 패링 성공 횟수 초기화
	DodgeParrySuccessCount = 0;

	// 타이머 정리
	GetWorldTimerManager().ClearTimer(AwakeningTimerHandle);

	UE_LOG(LogTemp, Warning, TEXT("Awakening Ended!"));
}
// 파이널 어택 실행
void ATGPlayerCharacter::ActivateFinalAttack()
{
	// 사망했거나 각성 중이 아니거나 이미 실행 중이면 무시
	if (bIsDead || !bIsAwakened || bIsFinalAttacking)
	{
		return;
	}

	// 카메라가 바뀌기 전에 화면 안 대상을 고정
	OnFinalTargetLock.ExecuteIfBound();
	// 파이널 어택 실행 상태
	bIsFinalAttacking = true;

	// 현재 검기 게이지 저장
	FinalAttackSwordEnergy = CurrentSwordEnergy;

	UE_LOG(LogTemp, Warning,
		TEXT("Final Attack! Used Sword Energy: %f"),
		FinalAttackSwordEnergy);

	// 파이널 어택 몽타주 및 사운드 재생
	PlayEffects(FinalAttackMontage, FinalAttackSound);
	// 파이널 어택 몽타주가 끝나면 각성 연출 해제
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (AnimInstance && FinalAttackMontage && AnimInstance->Montage_IsPlaying(FinalAttackMontage))
	{
		FOnMontageEnded EndDelegate;
		EndDelegate.BindUObject(this, &ATGPlayerCharacter::OnFinalAttackMontageEnded);
		AnimInstance->Montage_SetEndDelegate(EndDelegate, FinalAttackMontage);
	}
	else
	{
		OnAwakeningStateChanged.Broadcast(false);
	}
	// 각성 종료 및 타이머 정리
	GetWorldTimerManager().ClearTimer(AwakeningTimerHandle);
	bIsAwakened = false;

	// 검기 및 성공 횟수 초기화
	CurrentSwordEnergy = 0.f;
	DodgeParrySuccessCount = 0;

	// 파이널 어택 종료 타이머 설정
	//GetWorldTimerManager().SetTimer(
		//FinalAttackTimerHandle,
		//this,
		//&ATGPlayerCharacter::EndFinalAttack,
		//FinalAttackDuration,
	//	false
	//);
}
// 파이널 어택 종료
void ATGPlayerCharacter::EndFinalAttack()
{
	bIsFinalAttacking = false;

	UE_LOG(LogTemp, Warning, TEXT("Final Attack Ended!"));
}
void ATGPlayerCharacter::OnFinalAttackMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	// 파이널 어택 종료
	bIsFinalAttacking = false;

	if (!bIsAwakened)
	{
		OnAwakeningStateChanged.Broadcast(false);
	}
}
// 기본 공격 처리
void ATGPlayerCharacter::TryBasicAttack()
{
	// 사망, 파이널 어택, 피격 경직 또는 각성 몽타주 중에는 공격 불가
	if (bIsDead || bIsFinalAttacking ||
		(HitStunRemainingTime > 0.f && !bCounterAttackReady) ||
		IsAwakeningMontagePlaying()) return;
	UpdateComboMontage();
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance || !BasicAttackMontage || BasicAttackMontages.Num() == 0) return;

	// 패링 성공 후 반격 입력 처리
	if (bCounterAttackReady && CounterAttackMontage)
	{
		LastBasicAttackInputTime = GetWorld()->GetTimeSeconds();
		StartCounterAttack();
		return;
	}

	if (CanDodgeAttack())
	{
		LastBasicAttackInputTime = GetWorld()->GetTimeSeconds();
		StartDodgeAttack();
		return;
	}

	// 회피 공격 중 입력 → 끝날 때 다음 콤보로 이어지게 예약
	if (UAnimMontage* AttackMontage = GetActiveSpecialAttackMontage())
	{
		LastBasicAttackInputTime = GetWorld()->GetTimeSeconds();
		const FName DashSection = AnimInstance->Montage_GetCurrentSection(AttackMontage);

		// 복귀 모션 중 → 바로 다음 콤보
		if (IsRecoverySection(DashSection))
		{
			bComboQueuedAfterDodgeAttack = false;
			StartBasicAttack((BasicAttackComboIndex + 1) % BasicAttackMontages.Num());
			return;
		}
		if (!bComboQueuedAfterDodgeAttack)
		{
			bComboQueuedAfterDodgeAttack = true;
			AnimInstance->Montage_SetNextSection(DashSection, NAME_None, AttackMontage);
		}
		return;
	}
	// 회피/패링 중에는 공격 불가
	if (DodgeRemainingTime > 0.f || ParryRemainingTime > 0.f) return;

	// 콤보가 이어질지 아닐지 판단하기 위한 시간초 체크
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bDoCombo = (Now - LastBasicAttackInputTime) <= ComboResetTime;
	LastBasicAttackInputTime = Now;

	const int32 TotalIndex = BasicAttackMontages.Num();
	const int32 CurrentIndex = GetBasicAttackIndex(); // 0타째 = Index None

	if (CurrentIndex != INDEX_NONE)
	{
		if (QueuedComboIndex != CurrentIndex)
		{
			const int32 NextIndex = (CurrentIndex + 1) % TotalIndex; // 마지막 타 → 1타로 복귀

			// 이전 예약 남아있는거 안정적으로 제거 후 복귀하도록
			AnimInstance->Montage_SetNextSection(BasicAttackMontages[NextIndex], GetRecoverySectionName(NextIndex), BasicAttackMontage);
			AnimInstance->Montage_SetNextSection(BasicAttackMontages[CurrentIndex], BasicAttackMontages[NextIndex], BasicAttackMontage);
			QueuedComboIndex = CurrentIndex;
		}
		return;
	}
	const bool bHasLastAttack = BasicAttackComboIndex != INDEX_NONE;
	// 반격 직후에는 시간과 상관없이 지정 타수로 이어짐
	const bool bContinueCombo = (bDoCombo && bHasLastAttack) || bComboAfterCounter;

	// 콤보가 이어지지 않는 상태 + W 입력 중 → 전진 공격
	if (!bContinueCombo && bMoveForwardPressed && ForwardAttackMontage)
	{
		StartForwardAttack();
		return;
	}

	const int32 NextIndex = bContinueCombo ? (BasicAttackComboIndex + 1) % TotalIndex : 0;

	StartBasicAttack(NextIndex);

	// 공격 중 입력들어오면 다음 몽타주 색션 예약
	//if (bIsAttacking)
	//{
	//	const int32 CurrentIndex = GetBasicAttackIndex();
	//	const bool bHasNextSection =
	//		CurrentIndex != INDEX_NONE && BasicAttackMontages.IsValidIndex(CurrentIndex + 1);
	//
	//	// 같은 섹션에서 중복 예약 방지
	//	if (bHasNextSection && QueuedComboIndex != CurrentIndex)
	//	{
	//		AnimInstance->Montage_SetNextSection(BasicAttackMontages[CurrentIndex],	BasicAttackMontages[CurrentIndex + 1], BasicAttackMontage);
	//		QueuedComboIndex = CurrentIndex;
	//	}
	//	return;
	//}
	// 공격 쿨타임 있으면 반려
	//if (BasicAttackCooldownRemainingTime > 0.f) return;
	//
	//// 1타부터 콤보 시작
	//bIsAttacking = true;
	//BasicAttackComboIndex = 0;
	//QueuedComboIndex = INDEX_NONE;
	//if (BasicAttackSound)
	//{
	//	UGameplayStatics::PlaySoundAtLocation(this, BasicAttackSound, GetActorLocation());
	//}
	//const float MontageLength = PlayAnimMontage(BasicAttackMontage, 1.f, BasicAttackMontages[0]);
	//
	//if (MontageLength <= 0.f)
	//{
	//	bIsAttacking = false;
	//	return;
	//}
	// 몽타주가 끝나거나 끊기면 콤보 초기화
	//FOnMontageEnded EndDelegate;
	//EndDelegate.BindUObject(this, &ATGPlayerCharacter::OnBasicAttackEnd);
	//AnimInstance->Montage_SetEndDelegate(EndDelegate, BasicAttackMontage);
	// 공격 판정 종료는 몽타주 노티파이에서 같이 처리
	//bIsAttacking = false;
}
void ATGPlayerCharacter::StartBasicAttack(int32 Index)
{                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance || !BasicAttackMontages.IsValidIndex(Index)) return;

	const float MontageLength = PlayAnimMontage(BasicAttackMontage, 1.f, BasicAttackMontages[Index]);
	if (MontageLength <= 0.f) return;
	bIsAttacking = true;
	BasicAttackComboIndex = Index;
	QueuedComboIndex = INDEX_NONE;
	bComboAfterCounter = false;

	// 몽타주가 끝나거나 끊기면 공격 상태 해제
	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &ATGPlayerCharacter::OnBasicAttackEnd);
	AnimInstance->Montage_SetEndDelegate(EndDelegate, BasicAttackMontage);

	if (BasicAttackSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BasicAttackSound, GetActorLocation());
	}
}
void ATGPlayerCharacter::StartCounterAttack()
{
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance || PlayAnimMontage(CounterAttackMontage) <= 0.f) return;

	// 반격 기회 소모
	bCounterAttackReady = false;
	CounterAttackRemainingTime = 0.f;

	bIsAttacking = true;
	QueuedComboIndex = INDEX_NONE;
	bComboQueuedAfterDodgeAttack = false;

	// 반격 후 다음 입력은 지정 타수부터
	const int32 NextIndex = FMath::Clamp(CounterNextComboNumber - 1, 0, BasicAttackMontages.Num() - 1);
	BasicAttackComboIndex = NextIndex - 1;
	bComboAfterCounter = true;

	// 대쉬/전진 공격과 같은 방식으로 블렌드 아웃 시 예약된 콤보 연결
	FOnMontageBlendingOutStarted BlendOutDelegate;
	BlendOutDelegate.BindUObject(this, &ATGPlayerCharacter::OnDodgeAttackBlendingOut);
	AnimInstance->Montage_SetBlendingOutDelegate(BlendOutDelegate, CounterAttackMontage);

	if (BasicAttackSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BasicAttackSound, GetActorLocation());
	}
}
FName ATGPlayerCharacter::GetRecoverySectionName(int32 Index) const
{
	return FName(*(BasicAttackMontages[Index].ToString() + RecoverySectionSuffix));
}
float ATGPlayerCharacter::GetCurrentAttackPower() const
{
	const UTGGameInstance* GameInstance = Cast<UTGGameInstance>(GetGameInstance());
	const int32 CurrentLevel = GameInstance ? GameInstance->GetLevel() : 0;

	return BaseAttackPower + (CurrentLevel * 2.f) + BonusAttackPower + EquipmentComponent->GetBonusAttack();
}
float ATGPlayerCharacter::GetRandomizedDamage(float BaseDamage) const
{
	const float Range = RandomDamageValue;
	return BaseDamage * FMath::FRandRange(1.f - Range, 1.f + Range);
}
int32 ATGPlayerCharacter::ApplyBasicAttack(float DamageScale)
{
	UE_LOG(LogTemp, Warning, TEXT("[BasicAttack] Function Called"));

	// 검 충돌 박스를 이용한 공격 판정
	if (!SwordBox)
	{
		return 0;
	}

	// 검 공격 범위의 월드 바운드
	const FBox SwordBounds = SwordBox->Bounds.GetBox();

	TArray<AActor*> HitActors;

	// 월드에 존재하는 액터들의 위치와 크기 비교
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Candidate = *It;

		if (!Candidate || Candidate == this)
		{
			continue;
		}

		FVector ActorOrigin;
		FVector ActorExtent;

		Candidate->GetActorBounds(false, ActorOrigin, ActorExtent);

		const FBox ActorBounds(
			ActorOrigin - ActorExtent,
			ActorOrigin + ActorExtent
		);

		if (SwordBounds.Intersect(ActorBounds))
		{
			HitActors.Add(Candidate);
		}
	}

	// 이미 데미지를 적용한 대상 목록
	TSet<AActor*> DamagedActors;

	// 검색된 대상에게 데미지 적용
	for (AActor* HitActor : HitActors)
	{
		// 대상이 없거나 이미 공격한 대상이면 건너뛰기
		if (!HitActor || DamagedActors.Contains(HitActor))
		{
			continue;
		}

		// 현재 공격력을 기본 피해량으로 사용
		float Damage = GetCurrentAttackPower() * DamageScale;
		// 각성 중에는 기본 공격 피해량 1.3배
		if (bIsAwakened)
		{
			Damage *= 1.3f;
		}
		Damage = GetRandomizedDamage(Damage);
		// 일반 몬스터인지 확인
		AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(HitActor);

		if (Enemy)
		{
			if (Enemy->IsDead())
			{
				continue;
			}

			DamagedActors.Add(HitActor);

			UGameplayStatics::ApplyDamage(
				Enemy,
				Damage,
				GetController(),
				this,
				nullptr
			);
			PlayHitFeedback(HitActor);
			UE_LOG(LogTemp, Warning,
				TEXT("[BasicAttack] Target: %s | Damage: %.1f | HP: %.1f / %.1f"),
				*Enemy->GetName(),
				Damage,
				Enemy->GetHealth(),
				Enemy->GetMaxHealth());

			continue;
		}

		// 보스 체력 컴포넌트 확인
		UCheonmaHealthComponent* BossHealth =
			HitActor->FindComponentByClass<UCheonmaHealthComponent>();

		if (!BossHealth || BossHealth->IsDead() ||
			BossHealth->IsTransitionPending())
		{
			continue;
		}

		DamagedActors.Add(HitActor);

		// 보스에게 피해 전달
		// CheonmaHealthComponent의 OnTakeAnyDamage가 체력을 감소시킨다.
		UGameplayStatics::ApplyDamage(
			HitActor,
			Damage,
			GetController(),
			this,
			nullptr
		);
		PlayHitFeedback(HitActor);
		UE_LOG(LogTemp, Warning,
			TEXT("[BasicAttack] Boss: %s | Damage: %.1f | HP: %.1f / %.1f"),
			*HitActor->GetName(),
			Damage,
			BossHealth->GetCurrentHP(),
			BossHealth->GetMaxHP());
	}

	// 평타 적중 대상 수만큼 기 충전
	AddQi(BasicAttackQiGain * DamagedActors.Num());

	return DamagedActors.Num();
}

// 반격 전용 원형 공격 판정
int32 ATGPlayerCharacter::ApplyCounterAttack(float DamageScale)
{
	const float CounterAttackRadius = 600.f;
	const FVector AttackCenter = GetActorLocation();

	TSet<AActor*> DamagedActors;

	// 플레이어 주변 원형 범위의 적 탐색
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* HitActor = *It;

		if (!HitActor || HitActor == this ||
			FVector::DistSquared(AttackCenter, HitActor->GetActorLocation()) >
			FMath::Square(CounterAttackRadius))
		{
			continue;
		}

		AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(HitActor);
		UCheonmaHealthComponent* BossHealth =
			HitActor->FindComponentByClass<UCheonmaHealthComponent>();

		if (Enemy && Enemy->IsDead())
		{
			continue;
		}

		if (!Enemy && (!BossHealth || BossHealth->IsDead() ||
			BossHealth->IsTransitionPending()))
		{
			continue;
		}

		float Damage = GetCurrentAttackPower() * DamageScale;

		if (bIsAwakened)
		{
			Damage *= 1.3f;
		}

		Damage = GetRandomizedDamage(Damage);

		UGameplayStatics::ApplyDamage(
			HitActor,
			Damage,
			GetController(),
			this,
			nullptr
		);

		DamagedActors.Add(HitActor);
		PlayHitFeedback(HitActor);
	}

	AddQi(BasicAttackQiGain * DamagedActors.Num());

	return DamagedActors.Num();
}

#pragma region MontageAndSFX
void ATGPlayerCharacter::BuildBasicAttackSections()
{
	BasicAttackMontages.Reset();
	if (!BasicAttackMontage) return;

	for (int32 Index = 0; Index < BasicAttackMontage->GetNumSections(); ++Index)
	{
		const FName SectionName = BasicAttackMontage->GetSectionName(Index);
		if (!IsRecoverySection(SectionName))
		{
			BasicAttackMontages.Add(SectionName);
		}
	}
}
void ATGPlayerCharacter::UpdateComboMontage()
{
	UAnimMontage* NewMontage = bIsAwakened ? AwakenAttackComboMontage : BasicAttackComboMontage;
	if (!NewMontage || NewMontage == BasicAttackMontage) return;

	BasicAttackMontage = NewMontage;
	BuildBasicAttackSections();
}
bool ATGPlayerCharacter::IsRecoverySection(FName SectionName) const
{
	return SectionName != NAME_None && SectionName.ToString().EndsWith(RecoverySectionSuffix);
}
bool ATGPlayerCharacter::IsInRecoverySection() const
{
	const UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	const UAnimMontage* ActiveMontage = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
	return ActiveMontage && IsRecoverySection(AnimInstance->Montage_GetCurrentSection(ActiveMontage));
}
void ATGPlayerCharacter::PlayEffects(UAnimMontage* Montage, USoundBase* Sound, float PlayRate) //몽타주 및 이펙트 재생
{
	if (Montage)
	{
		PlayAnimMontage(Montage, PlayRate);
	}
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
}
int32 ATGPlayerCharacter::GetBasicAttackIndex() const
{
	const UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;

	if (!AnimInstance || !BasicAttackMontage) return INDEX_NONE;

	const FName CurrentSection = AnimInstance->Montage_GetCurrentSection(BasicAttackMontage);
	return BasicAttackMontages.IndexOfByKey(CurrentSection);
}
FName ATGPlayerCharacter::GetBasicAttackSection() const 
{
	const UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!bIsAttacking || !AnimInstance || !BasicAttackMontage) return NAME_None;
	return AnimInstance->Montage_GetCurrentSection(BasicAttackMontage);
}
// 기본 공격 몽타주 종료 처리
void ATGPlayerCharacter::OnBasicAttackEnd(UAnimMontage* Montage, bool bInterrupted)
{
	// 반격 몽타주 종료 또는 취소 시 반격 상태 초기화
	bCounterAttackActive = false;
	const UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (AnimInstance && (AnimInstance->Montage_IsActive(BasicAttackMontage) || GetActiveSpecialAttackMontage())) return;

	// 회피/패링 시 콤보 초기화
	bIsAttacking = false;
	//BasicAttackComboIndex = 0;
	QueuedComboIndex = INDEX_NONE;

	// 콤보가 끝난 뒤부터 쿨타임 시작
	//BasicAttackCooldownRemainingTime = BasicAttackCooldown;
}
// 몽타주 노티파이 수신
void ATGPlayerCharacter::OnMontageNotifyBegin(FName NotifyName, const FBranchingPointNotifyPayload& BranchingPointPayload)
{
	UE_LOG(LogTemp, Warning,
		TEXT("[Notify] Received: %s"), *NotifyName.ToString());

	// 사망 중 공격 판정 방지
	if (bIsDead) return;

	// 파이널 어택 공격 판정
	//if (bIsFinalAttacking
	//	&& NotifyName == FinalAttackNotify
	//	&& BranchingPointPayload.SequenceAsset == FinalAttackMontage)
	//{
	//	ApplyFinalAttackDamage();
	//	return;
	//}
	//회피 공격 몽타주
	//const bool bIsDodgeAttackHit = DodgeAttackMontage && BranchingPointPayload.SequenceAsset == DodgeAttackMontage;
	//
	//// 다른 몽타주에 Hit 노티파이 들어가는거 방지용
	//if (!bIsAttacking || NotifyName != BasicAttackNotify ||	(BranchingPointPayload.SequenceAsset != BasicAttackMontage && !bIsDodgeAttackHit)) return;
	//
	//// 회피 공격은 콤보 인덱스를 바꾸지 않음 (StartDodgeAttack에서 정리함)
	//if (!bIsDodgeAttackHit)
	//{
	//	BasicAttackComboIndex = FMath::Max(0, GetBasicAttackIndex());
	//}
	// 파이널 어택 공격 판정
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;

	if (bIsFinalAttacking
		&& NotifyName == FinalAttackNotify
		&& AnimInstance
		&& AnimInstance->Montage_IsPlaying(FinalAttackMontage))
	{
		ApplyFinalAttackDamage();
		return;
	}

	// 호리병 회복 시작. 이 뒤로는 끊겨도 쿨타임을 돌려주지 않음
	if (NotifyName == HealNotify && BranchingPointPayload.SequenceAsset == HealMontage)
	{
		bHealConsumed = true;
		BeginHealing();
		return;
	}

	// 쿠나이 몽타주의 발사 노티파이 확인
	if (NotifyName == FName("KunaiThrow")
		&& AnimInstance
		&& AnimInstance->Montage_IsPlaying(KunaiMontage))
	{
		SpawnKunai();
		return;
	}
	//반격 몽타주
	const bool bIsCounterHit = CounterAttackMontage && BranchingPointPayload.SequenceAsset == CounterAttackMontage;
	//회피 공격 몽타주
	const bool bIsDodgeAttackHit = (DodgeAttackMontage && BranchingPointPayload.SequenceAsset == DodgeAttackMontage) || (ForwardAttackMontage && BranchingPointPayload.SequenceAsset == ForwardAttackMontage) || bIsCounterHit;

	// 다른 몽타주에 Hit 노티파이 들어가는거 방지용
	if (!bIsAttacking || NotifyName != BasicAttackNotify ||	(BranchingPointPayload.SequenceAsset != BasicAttackMontage && !bIsDodgeAttackHit)) return;

	// 회피 공격은 콤보 인덱스를 바꾸지 않음 (StartDodgeAttack에서 정리함)
	if (!bIsDodgeAttackHit)
	{
		BasicAttackComboIndex = FMath::Max(0, GetBasicAttackIndex());
	}
	const auto* HitNotify = BranchingPointPayload.NotifyEvent
		? Cast<UTGAnimNotify_AttackHit>(BranchingPointPayload.NotifyEvent->Notify) : nullptr;
	const float DamageScale = HitNotify ? HitNotify->DamagePercent * 0.01f : 1.f;
	const bool bFinalHit = !bIsDodgeAttackHit && IsFinalBasicAttackHit(BranchingPointPayload);
	if (!bIsDodgeAttackHit && HitNotify && HitNotify->bResolveAfterPoseUpdate)
	{
		PendingBasicHits.Add({BranchingPointPayload.MontageInstanceID, DamageScale, bFinalHit});
		if (!PostActorTickHandle.IsValid())
		{
			// 소켓에 붙은 칼은 메시 본이 확정된 뒤에 새 위치를 받으므로 그때 판정함
			PostActorTickHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &ThisClass::ResolvePendingBasicHits);
		}
		return;
	}
	const int32 HitCount = bIsCounterHit
		? ApplyCounterAttack(DamageScale * CounterAttackDamageMultiplier)
		: ApplyBasicAttack(DamageScale);
	FinishMeleeHit(HitCount, bFinalHit);
}

void ATGPlayerCharacter::ResolvePendingBasicHits(UWorld* World, ELevelTick, float)
{
	if (World != GetWorld()) return;
	FWorldDelegates::OnWorldPostActorTick.Remove(PostActorTickHandle);
	PostActorTickHandle.Reset();
	TArray<FPendingBasicHit> Hits = MoveTemp(PendingBasicHits);
	for (const FPendingBasicHit& Hit : Hits)
	{
		UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
		const FAnimMontageInstance* Instance = Anim ? Anim->GetActiveInstanceForMontage(BasicAttackMontage) : nullptr;
		if (!bIsDead && bIsAttacking && Instance && Instance->GetInstanceID() == Hit.MontageInstanceID)
		{
			FinishMeleeHit(ApplyBasicAttack(Hit.DamageScale), Hit.bFinalHit);
		}
	}
}

void ATGPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FWorldDelegates::OnWorldPostActorTick.Remove(PostActorTickHandle);
	PostActorTickHandle.Reset();
	PendingBasicHits.Reset();
	Super::EndPlay(EndPlayReason);
}

void ATGPlayerCharacter::FinishMeleeHit(int32 HitCount, bool bFinalHit)
{
	if (HitCount > 0 && BasicAttackEnemyHitShake)
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			PC->ClientStartCameraShake(BasicAttackEnemyHitShake, BasicAttackShakeScale);
		}
	}
	else if (HitCount > 0)
	{
		PlayBasicAttackHitShake(bFinalHit);
	}
	// 각성 중 평타 적중 시 검기 충전
	if (HitCount > 0)
	{
		AddSwordEnergy(0.25f);
	}

	// 공격음
	if (HitCount > 0 && BasicAttackHitSound)
	{
		for (int i = 0; i < HitCount; i++) {
			UGameplayStatics::PlaySoundAtLocation(this, BasicAttackHitSound, GetActorLocation());
		}
	}

	// 적 피격음
	PlayEnemyHitSounds(HitCount);
	
}

// 각성 몽타주 재생 여부 확인
bool ATGPlayerCharacter::IsAwakeningMontagePlaying() const
{
	const UAnimInstance* AnimInstance =
		GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;

	return AnimInstance
		&& AwakeningMontage
		&& AnimInstance->Montage_IsPlaying(AwakeningMontage);
}

// 몽타주 중 움직임 판정
bool ATGPlayerCharacter::CanMove() const
{
	//못움직일 상태들
	if (bIsDead || bIsFinalAttacking || HitStunRemainingTime > 0.f || bIsDrawingSword || bDrawSwordAttackPending || DodgeRemainingTime > 0.f || IsParrying() || KunaiShotsRemaining > 0) return false;

	const UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	UAnimMontage* ActiveMontage = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;

	return !ActiveMontage || ActiveMontage == HealMontage;
}
bool ATGPlayerCharacter::IsFinalBasicAttackHit(const FBranchingPointNotifyPayload& Payload) const
{
	if (!BasicAttackMontage || !Payload.NotifyEvent) return false;

	float LastHitTime = -1.f;
	for (const FAnimNotifyEvent& Event : BasicAttackMontage->Notifies)
	{
		FName EventName = Event.NotifyName;
		if (Event.Notify) EventName = FName(*Event.Notify->GetNotifyName());
		else if (Event.NotifyStateClass) EventName = FName(*Event.NotifyStateClass->GetNotifyName());

		if (EventName == BasicAttackNotify)
		{
			LastHitTime = FMath::Max(LastHitTime, Event.GetTriggerTime());
		}
	}
	return LastHitTime >= 0.f && FMath::IsNearlyEqual(Payload.NotifyEvent->GetTriggerTime(), LastHitTime);
}

void ATGPlayerCharacter::PlayBasicAttackHitShake(bool bFinalHit) const
{
	const TSubclassOf<UCameraShakeBase> ShakeClass = bFinalHit ? BasicAttackFinalHitShake : BasicAttackHitShake;
	if (!ShakeClass) return;

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->ClientStartCameraShake(ShakeClass, BasicAttackShakeScale);
	}
}

void ATGPlayerCharacter::PlayHitFeedback(AActor* HitActor, const AActor* SourceActor) const
{
	if (!HitActor) return;

	// 자기 피격 이펙트를 직접 띄우는 적(일반몹, 중간보스)에게는 겹치지 않게 띄우지 않는다
	const AEnemyCharacter* EnemyWithOwnEffect = Cast<AEnemyCharacter>(HitActor);
	if (EnemyWithOwnEffect && EnemyWithOwnEffect->HasHitEffect()) return;

	const UPrimitiveComponent* EnemyCollision = Cast<UPrimitiveComponent>(HitActor->GetRootComponent());
	if (!EnemyCollision) return;

	const FVector SourceLocation = SourceActor ? SourceActor->GetActorLocation() : GetActorLocation();

	FVector HitPoint = FVector::ZeroVector;
	if (EnemyCollision->GetClosestPointOnCollision(SourceLocation, HitPoint) < 0.f) return;
	FVector ToSource = SourceLocation - HitPoint;
	if (ToSource.IsNearlyZero() && SourceActor)
	{
		ToSource = -SourceActor->GetActorForwardVector();
	}
	const FRotator HitRotation = ToSource.Rotation();

	// 나이아가라
	if (HitFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), HitFX, HitPoint, HitRotation, HitNiagaraScale);
	}
	// 파티클
	if (HitParticle)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), HitParticle, HitPoint, HitRotation, HitParticleScale);
	}
}
void ATGPlayerCharacter::RegisterMontageSound(UAnimMontage* Montage, UAudioComponent* Audio)
{
	if (!Montage || !Audio) return;

	// 이미 끝난 사운드 정리
	ActiveMontageSounds.RemoveAll([](const FTGMontageSound& Entry)
		{
			return !Entry.Audio.IsValid() || !Entry.Audio->IsPlaying();
		});

	ActiveMontageSounds.Add(FTGMontageSound{ Montage, Audio });
}

void ATGPlayerCharacter::OnAnyMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted)
{
	for (int32 Index = ActiveMontageSounds.Num() - 1; Index >= 0; --Index)
	{
		const FTGMontageSound& Entry = ActiveMontageSounds[Index];
		if (Entry.Montage.IsValid() && Entry.Montage.Get() != Montage) continue;

		// 끊긴 경우에만 정지, 정상 종료면 끝까지 재생
		if (bInterrupted && Entry.Audio.IsValid())
		{
			Entry.Audio->FadeOut(MontageSoundFadeOutTime, 0.f);
		}
		ActiveMontageSounds.RemoveAtSwap(Index);
	}
}
void ATGPlayerCharacter::PlayEnemyHitSoundPick()
{
	if (EnemyHitSounds.Num() == 0) return;

	USoundBase* Sound = EnemyHitSounds[FMath::RandRange(0, EnemyHitSounds.Num() - 1)];
	if (!Sound) return;

	const float RandomOffset = FMath::FRandRange(-EnemyHitRandomPitch, EnemyHitRandomPitch);
	const float FinalPitch = EnemyHitPitch + RandomOffset;

	UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), EnemyHitVolume, FinalPitch);
}
void ATGPlayerCharacter::PlayEnemyHitSounds(int32 HitCount)
{
	if (EnemyHitSounds.Num() == 0 || HitCount <= 0) return;

	const int32 SoundCount = FMath::Min(HitCount, MaxEnemyHitSounds);

	for (int32 Index = 0; Index < SoundCount; ++Index)
	{
		if (Index == 0)
		{
			PlayEnemyHitSoundPick();
			continue;
		}
		FTimerHandle TimerHandle;
		GetWorldTimerManager().SetTimer(TimerHandle, FTimerDelegate::CreateWeakLambda(this, [this]() {PlayEnemyHitSoundPick(); }),
			EnemyHitSoundInterval * Index,
			false);
	}
}
// 회피 시작 ~ 회피 종료 + 입력 허용 시간  체크
bool ATGPlayerCharacter::CanDodgeAttack() const
{
	if (!DodgeAttackMontage || bDodgeAttackUsed) return false;

	const float ElapsedSinceDodge = GetWorld()->GetTimeSeconds() - LastDodgeTime;
	return ElapsedSinceDodge <= DodgeDuration + DodgeAttackInputWindow;
}

void ATGPlayerCharacter::StartDodgeAttack()
{
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance || PlayAnimMontage(DodgeAttackMontage) <= 0.f) return;

	bDodgeAttackUsed = true;
	bIsAttacking = true;
	QueuedComboIndex = INDEX_NONE;
	bComboQueuedAfterDodgeAttack = false;

	if (BasicAttackComboIndex == INDEX_NONE || BasicAttackComboIndex >= BasicAttackMontages.Num() - 1)
	{
		BasicAttackComboIndex = 0;
	}

	// 블렌드 아웃이 시작될 때 다음 콤보로 바로 연결
	FOnMontageBlendingOutStarted BlendOutDelegate;
	BlendOutDelegate.BindUObject(this, &ATGPlayerCharacter::OnDodgeAttackBlendingOut);
	AnimInstance->Montage_SetBlendingOutDelegate(BlendOutDelegate, DodgeAttackMontage);

	if (BasicAttackSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BasicAttackSound, GetActorLocation());
	}
}
void ATGPlayerCharacter::StartForwardAttack()
{
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance || PlayAnimMontage(ForwardAttackMontage) <= 0.f) return;

	bIsAttacking = true;
	QueuedComboIndex = INDEX_NONE;
	bComboQueuedAfterDodgeAttack = false;
	BasicAttackComboIndex = 0; // 전진공격이 1타 대체

	FOnMontageBlendingOutStarted BlendOutDelegate;
	BlendOutDelegate.BindUObject(this, &ATGPlayerCharacter::OnDodgeAttackBlendingOut);
	AnimInstance->Montage_SetBlendingOutDelegate(BlendOutDelegate, ForwardAttackMontage);

	if (BasicAttackSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BasicAttackSound, GetActorLocation());
	}
}

UAnimMontage* ATGPlayerCharacter::GetActiveSpecialAttackMontage() const
{
	const UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance) return nullptr;

	if (DodgeAttackMontage && AnimInstance->Montage_IsActive(DodgeAttackMontage)) return DodgeAttackMontage;
	if (ForwardAttackMontage && AnimInstance->Montage_IsActive(ForwardAttackMontage)) return ForwardAttackMontage;
	if (CounterAttackMontage && AnimInstance->Montage_IsActive(CounterAttackMontage)) return CounterAttackMontage;
	return nullptr;
}
void ATGPlayerCharacter::OnDodgeAttackBlendingOut(UAnimMontage* Montage, bool bInterrupted)
{
	// 회피, 피격 등으로 끊겼으면 예약 취소
	const bool bContinueCombo = bComboQueuedAfterDodgeAttack && !bInterrupted;
	bComboQueuedAfterDodgeAttack = false;

	if (bContinueCombo && BasicAttackMontages.Num() > 0)
	{
		StartBasicAttack((BasicAttackComboIndex + 1) % BasicAttackMontages.Num());
		return;
	}
	const UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (AnimInstance && AnimInstance->Montage_IsActive(BasicAttackMontage)) return;

	bIsAttacking = false;
}

#pragma endregion
#pragma region Equipment
void ATGPlayerCharacter::HandleEquipChanged()
{
	RecalcStats();
}
void ATGPlayerCharacter::RecalcStats()
{
	const UTGGameInstance* GameInstance = GetGameInstance<UTGGameInstance>();
	const int32 Level = GameInstance ? GameInstance->GetLevel() : 0;

	const float PreviousMaxHealth = MaxHealth;
	const float PreviousMaxStamina = MaxStamina;

	// 기본 + 레벨 성장 + 기타 보너스 + 장비 보너스
	MaxHealth = BaseMaxHealth + (Level * HealthPerLevel) + BonusMaxHealth + EquipmentComponent->GetBonusHealth();
	MaxStamina = BaseMaxStamina + (Level * StaminaPerLevel) + RingStaminaBonus + EquipmentComponent->GetBonusStamina();

	// 사망 처리
	if (!bIsDead)
	{
		CurrentHealth = FMath::Clamp(CurrentHealth + (MaxHealth - PreviousMaxHealth), 0.f, MaxHealth);
	}
	CurrentStamina = FMath::Clamp(CurrentStamina + (MaxStamina - PreviousMaxStamina), 0.f, MaxStamina);

	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
}
void ATGPlayerCharacter::DebugEquip(FName ItemID)
{
	const bool bSuccess = EquipmentComponent->Equip(ItemID);
	UE_LOG(LogTemp, Warning, TEXT("[DebugEquip] %s: %s | HP %.0f / ST %.0f / ATK %.0f | Set %d"),
		*ItemID.ToString(), bSuccess ? TEXT("OK") : TEXT("FAIL"),
		MaxHealth, MaxStamina, GetCurrentAttackPower(),
		static_cast<int32>(EquipmentComponent->GetActiveSet()));
}
#pragma endregion

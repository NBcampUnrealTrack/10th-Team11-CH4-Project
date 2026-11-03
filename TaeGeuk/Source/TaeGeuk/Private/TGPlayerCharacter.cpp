#include "TGPlayerCharacter.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Controller.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

// Sets default values
ATGPlayerCharacter::ATGPlayerCharacter()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;



}

// Called when the game starts or when spawned
void ATGPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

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
	
}

// Called every frame
void ATGPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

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
	// 패링 시간 관리
	if (ParryRemainingTime > 0.f)
	{
		ParryRemainingTime -= DeltaTime;

		// 패링 종료
		if (ParryRemainingTime <= 0.f)
		{
			ParryRemainingTime = 0.f;
			UE_LOG(LogTemp, Warning, TEXT("패링 종료!"));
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
	}


}

// 플레이어 이동 처리
void ATGPlayerCharacter::Move(const FInputActionValue& Value)
{
	// 입력받은 WASD 방향값
	const FVector2D MovementVector = Value.Get<FVector2D>();

	// 컨트롤러가 바라보는 방향 기준으로 이동
	if (Controller != nullptr)
	{
		const FRotator ControlRotation = Controller->GetControlRotation();

		// 좌우 회전만 사용
		const FRotator YawRotation(0.f, ControlRotation.Yaw, 0.f);

		// 전방 및 오른쪽 방향 계산
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// 실제 이동 입력 전달
		AddMovementInput(ForwardDirection, MovementVector.X);
		AddMovementInput(RightDirection, MovementVector.Y);
	}
}

// 회피 처리
void ATGPlayerCharacter::Dodge()
{
	// 회피 중이거나 회피 시간이 잘못 설정된 경우 무시
	if (DodgeRemainingTime > 0.f || ParryRemainingTime > 0.f || DodgeDuration <= 0.f)
	{
		return;
	}

	// 현재 이동 입력 방향 가져오기
	DodgeDirection = GetLastMovementInputVector();

	// 입력이 없으면 캐릭터 정면으로 회피
	if (DodgeDirection.IsNearlyZero())
	{
		DodgeDirection = GetActorForwardVector();
	}

	// 수평 방향으로 정규화
	DodgeDirection.Z = 0.f;
	DodgeDirection.Normalize();

	// 회피 시간 설정
	DodgeRemainingTime = DodgeDuration;
	//패링 중에는 회피가 시작되지 않고, 회피가 시작되면 0.2초 무적 타이머
	DodgeInvincibleRemainingTime = DodgeInvincibleDuration;

	// 회피 시작 속도 적용
	LaunchCharacter(
		DodgeDirection * (DodgeDistance / DodgeDuration),
		true,
		false
	);
}

// 패링 처리
void ATGPlayerCharacter::Parry()
{
    // 이미 패링 중이거나 회피 중이면 패링 불가
	if (ParryRemainingTime > 0.f || DodgeRemainingTime > 0.f)
	{
		return;
	}

	// 패링 판정 시간 시작
	ParryRemainingTime = ParryDuration;

	UE_LOG(LogTemp, Warning, TEXT("패링 시작!"));
}

// 현재 패링 중인지 확인
bool ATGPlayerCharacter::IsParrying() const
{
	return ParryRemainingTime > 0.f;
}

// 현재 회피 무적 상태인지 확인
bool ATGPlayerCharacter::IsInvincible() const
{
	return DodgeInvincibleRemainingTime > 0.f;
}

// 카메라 시점 회전 처리
void ATGPlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookVector = Value.Get<FVector2D>();

	if (!Controller)
	{
		return;
	}

	FRotator ControlRotation = Controller->GetControlRotation();

	// 좌우 회전
	ControlRotation.Yaw += LookVector.X;

	// 상하 회전 (Pitch 제한)
	ControlRotation.Pitch = FMath::Clamp(
		ControlRotation.Pitch - LookVector.Y,
		-60.0f,
		60.0f
	);

	// Roll 고정
	ControlRotation.Roll = 0.0f;

	Controller->SetControlRotation(ControlRotation);
}

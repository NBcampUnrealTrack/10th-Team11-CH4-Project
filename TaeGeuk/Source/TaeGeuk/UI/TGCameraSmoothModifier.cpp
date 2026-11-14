#include "UI/TGCameraSmoothModifier.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/SpringArmComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"

bool UTGCameraSmoothModifier::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	Super::ModifyCamera(DeltaTime, InOutPOV);

	const APawn* Pawn = CameraOwner ? Cast<APawn>(CameraOwner->GetViewTarget()) : nullptr;
	const USpringArmComponent* Arm = Pawn ? Pawn->FindComponentByClass<USpringArmComponent>() : nullptr;
	if (!Arm || !Arm->bDoCollisionTest)
	{
		SmoothedDistance = -1.f;
		return false;
	}

	// 스프링암 끝(소켓)은 팔 시작점에서 원하는 자리로 가는 선 위에 있고, 카메라는 그 끝에서 일정하게 떨어져 붙어 있음
	const FVector Origin = Arm->GetComponentLocation() + Arm->TargetOffset;
	const FVector Socket = Arm->GetSocketLocation(USpringArmComponent::SocketName);
	const FVector CameraFromSocket = InOutPOV.Location - Socket;
	FVector ToCamera = Socket - Origin;
	float Actual = ToCamera.Size();
	if (Actual < 1.f)
	{
		return false;
	}

	// 장애물이 없을 때의 자리 (팔 길이 · 끝 오프셋)
	const FRotator ArmRotation = Arm->GetTargetRotation();
	const FVector FullOffset = FRotationMatrix(ArmRotation).TransformVector(Arm->SocketOffset) - ArmRotation.Vector() * Arm->TargetArmLength;
	const float FullDistance = FullOffset.Size();

	// 스프링암이 당겼으면 시작점을 올려 다시 검사 (발밑 땅 요철은 빼고 실제 장애물만)
	UWorld* World = CameraOwner->GetWorld();
	if (ProbeLift > 0.f && Actual < FullDistance - 1.f && World)
	{
		const FVector Desired = Origin + FullOffset;
		const FVector Start = Origin + FVector(0.f, 0.f, ProbeLift);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TGCameraProbe), false, Pawn);
		FHitResult Hit;
		const bool bHit = World->SweepSingleByChannel(Hit, Start, Desired, FQuat::Identity, Arm->ProbeChannel, FCollisionShape::MakeSphere(Arm->ProbeSize), Params);
		// 올린 시작점부터 막혀 있으면(낮은 천장 등) 스프링암 결과를 그대로 씀
		if (!(bHit && Hit.bStartPenetrating))
		{
			const float Along = bHit ? Hit.Time : 1.f;
			ToCamera = FullOffset * Along;
			Actual = FMath::Max(ToCamera.Size(), 1.f);
		}
	}

	// 처음이거나 순간이동하면 그 자리에서 다시 시작
	if (SmoothedDistance < 0.f || FVector::DistSquared(Origin, LastOrigin) > FMath::Square(500.f))
	{
		SmoothedDistance = Actual;
	}
	else if (LastFullDistance >= 0.f)
	{
		// 줌 연출로 바뀐 만큼은 바로 따라감 (충돌에서 풀릴 때만 천천히)
		SmoothedDistance = FMath::Max(0.f, SmoothedDistance + FullDistance - LastFullDistance);
	}
	LastOrigin = Origin;
	LastFullDistance = FullDistance;

	if (Actual < SmoothedDistance)
	{
		SmoothedDistance = PullInSpeed > 0.f ? FMath::FInterpTo(SmoothedDistance, Actual, DeltaTime, PullInSpeed) : Actual;
	}
	else
	{
		SmoothedDistance = FMath::FInterpTo(SmoothedDistance, Actual, DeltaTime, PullOutSpeed);
	}

	InOutPOV.Location = Origin + ToCamera / Actual * SmoothedDistance + CameraFromSocket;
	return false;
}

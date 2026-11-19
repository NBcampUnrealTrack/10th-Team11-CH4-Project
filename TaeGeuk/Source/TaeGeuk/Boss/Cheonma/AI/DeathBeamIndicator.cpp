
#include "DeathBeamIndicator.h"

// 컴포넌트
#include "Components/SceneComponent.h"
#include "Components/DecalComponent.h"
#include "Components/CapsuleComponent.h"

// 엔진
#include "Engine/World.h"
#include "Engine/EngineTypes.h"
#include "Materials/MaterialInterface.h"

// 캐릭터
#include "GameFramework/Character.h"

// 디버그
#include "DrawDebugHelpers.h"

// =====================================================
// 생성자
// =====================================================

ADeathBeamIndicator::ADeathBeamIndicator()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	// 서버에서 생성한 인디케이터를
	// 클라이언트에서도 표시할 수 있도록 설정
	SetReplicates(true);
	SetReplicateMovement(false);
	bAlwaysRelevant = true;

	// 루트 컴포넌트
	SceneRoot = CreateDefaultSubobject<USceneComponent>(
		TEXT("IndicatorRoot")
	);

	SetRootComponent(SceneRoot);

	// 경고선은 충돌을 발생시키지 않는다.
	SetActorEnableCollision(false);
}

// =====================================================
// BeginPlay
// =====================================================

void ADeathBeamIndicator::BeginPlay()
{
	Super::BeginPlay();

	// Tick 간격 설정
	SetActorTickInterval(
		FMath::Max(0.02f, UpdateInterval)
	);

	// 전용 서버에서는 렌더링하지 않는다.
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}

	// 머티리얼 확인
	if (!IsValid(WarningMaterial.Get()))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT(
				"[DeathBeamIndicator] "
				"WarningMaterial is not assigned."
			)
		);

		SetActorTickEnabled(false);
		return;
	}

	// 데칼 생성
	CreateDecalSegments();

	// 생성 즉시 위치 갱신
	UpdateGroundIndicator();
}

// =====================================================
// Tick
// =====================================================

void ADeathBeamIndicator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateGroundIndicator();
}

// =====================================================
// 데칼 컴포넌트 생성
// =====================================================

void ADeathBeamIndicator::CreateDecalSegments()
{
	if (!IsValid(WarningMaterial.Get()))
	{
		return;
	}

	const float Step =
		FMath::Max(30.0f, SegmentSpacing);

	const float EffectiveLength =
		FMath::Max(
			0.0f,
			IndicatorLength - StartOffset
		);

	// 필요한 데칼 개수 계산
	const int32 SegmentCount =
		FMath::Clamp(
			FMath::CeilToInt(EffectiveLength / Step),
			0,
			FMath::Clamp(MaxSegments, 1, 128)
		);

	DecalSegments.Reserve(SegmentCount);

	// ==========================================
	// 각 구간에 사용할 데칼 생성
	// ==========================================

	for (int32 Index = 0;
		Index < SegmentCount;
		++Index)
	{
		UDecalComponent* Decal =
			NewObject<UDecalComponent>(this);

		if (!IsValid(Decal))
		{
			continue;
		}

		Decal->SetupAttachment(
			GetRootComponent()
		);

		// 경고선 머티리얼 적용
		Decal->SetDecalMaterial(
			WarningMaterial.Get()
		);

		// 데칼 크기 설정
		//
		// X : 투영 깊이
		// Y : 경고선 폭
		// Z : 경고선 구간 길이

		Decal->DecalSize = FVector(
			FMath::Max(10.0f, ProjectionDepth),
			FMath::Max(10.0f, WarningWidth),
			Step * 1.12f
		);

		Decal->SetSortOrder(10);

		// 먼 거리에서도 표시되도록 설정
		Decal->SetFadeScreenSize(0.001f);

		Decal->RegisterComponent();

		// 지형 탐지 전에는 숨김
		Decal->SetVisibility(false);

		DecalSegments.Add(Decal);
	}

	UE_LOG(
		LogTemp,
		Log,
		TEXT(
			"[DeathBeamIndicator] "
			"Created %d decal segments."
		),
		DecalSegments.Num()
	);
}

// =====================================================
// 모든 데칼 숨기기
// =====================================================

void ADeathBeamIndicator::HideAllSegments()
{
	for (UDecalComponent* Decal : DecalSegments)
	{
		if (IsValid(Decal))
		{
			Decal->SetVisibility(false);
		}
	}
}

// =====================================================
// 지형에 맞춰 경고선 갱신
// =====================================================

void ADeathBeamIndicator::UpdateGroundIndicator()
{
	UWorld* World = GetWorld();

	// BTT_DeathBeam의 SpawnIndicator에서
	// Owner로 설정한 천마 보스를 가져온다.
	AActor* Boss = GetOwner();

	if (!IsValid(World) ||
		!IsValid(Boss) ||
		DecalSegments.IsEmpty())
	{
		HideAllSegments();
		return;
	}

	// ==========================================
	// 1. 천마의 전방 방향 계산
	// ==========================================

	const FVector Forward =
		Boss->GetActorForwardVector().GetSafeNormal2D();

	if (Forward.IsNearlyZero())
	{
		HideAllSegments();
		return;
	}

	const FVector BossLocation =
		Boss->GetActorLocation();

	// ==========================================
	// 2. 천마의 발밑 높이 계산
	// ==========================================

	float ExpectedGroundZ = BossLocation.Z;

	if (const ACharacter* BossCharacter =
		Cast<ACharacter>(Boss))
	{
		if (const UCapsuleComponent* Capsule =
			BossCharacter->GetCapsuleComponent())
		{
			ExpectedGroundZ -=
				Capsule->GetScaledCapsuleHalfHeight();
		}
	}

	// ==========================================
	// 3. 지형 탐지 설정
	// ==========================================

	// 플레이어나 몬스터가 아니라
	// 월드 지형을 탐색한다.
	FCollisionObjectQueryParams ObjectParams;

	ObjectParams.AddObjectTypesToQuery(
		ECC_WorldStatic
	);

	FCollisionQueryParams QueryParams(
		SCENE_QUERY_STAT(DeathBeamGroundTrace),
		bTraceComplex
	);

	// 천마 자신은 탐지 대상에서 제외
	QueryParams.AddIgnoredActor(Boss);

	const float Step =
		FMath::Max(30.0f, SegmentSpacing);

	const float Up =
		FMath::Max(50.0f, TraceUpHeight);

	const float Down =
		FMath::Max(50.0f, TraceDownHeight);

	const float VisibleLength =
		FMath::Max(0.0f, IndicatorLength);

	// 데칼의 투영 방향
	const FRotator DecalRotation(
		DecalPitch,
		Forward.Rotation().Yaw,
		0.0f
	);

	// ==========================================
	// 4. 데칼별 지형 탐색
	// ==========================================

	for (int32 Index = 0;
		Index < DecalSegments.Num();
		++Index)
	{
		UDecalComponent* Decal =
			DecalSegments[Index];

		if (!IsValid(Decal))
		{
			continue;
		}

		// 현재 데칼 중심까지의 거리
		const float Distance =
			StartOffset +
			(static_cast<float>(Index) + 0.5f) * Step;

		// 표시 범위를 초과하면 숨김
		if (Distance > VisibleLength)
		{
			Decal->SetVisibility(false);
			continue;
		}

		// ======================================
		// 5. 현재 구간의 수평 위치 계산
		// ======================================

		const FVector HorizontalPoint =
			BossLocation +
			Forward * Distance;

		// 예상 지면 높이에서 위/아래로 탐색
		const FVector TraceStart(
			HorizontalPoint.X,
			HorizontalPoint.Y,
			ExpectedGroundZ + Up
		);

		const FVector TraceEnd(
			HorizontalPoint.X,
			HorizontalPoint.Y,
			ExpectedGroundZ - Down
		);

		FHitResult GroundHit;

		const bool bFoundGround =
			World->LineTraceSingleByObjectType(
				GroundHit,
				TraceStart,
				TraceEnd,
				ObjectParams,
				QueryParams
			);

		// ======================================
		// 6. 디버그 표시
		// ======================================

		if (bShowTraceDebug)
		{
			DrawDebugLine(
				World,
				TraceStart,
				TraceEnd,
				bFoundGround
				? FColor::Green
				: FColor::Red,
				false,
				FMath::Max(0.02f, UpdateInterval),
				0,
				1.0f
			);
		}

		// ======================================
		// 7. 지면을 찾지 못한 경우
		// ======================================

		if (!bFoundGround ||
			!GroundHit.bBlockingHit)
		{
			Decal->SetVisibility(false);
			continue;
		}

		// ======================================
		// 8. 벽이나 급경사 제외
		// ======================================

		if (GroundHit.ImpactNormal.Z <
			MinGroundNormalZ)
		{
			Decal->SetVisibility(false);
			continue;
		}

		// 이전 지면과 높이 차이 검사
		const float HeightDifference =
			FMath::Abs(
				GroundHit.ImpactPoint.Z -
				ExpectedGroundZ
			);

		if (HeightDifference > MaxGroundHeightChange)
		{
			Decal->SetVisibility(false);
			continue;
		}

		// ======================================
		// 9. 다음 구간을 위한 지형 높이 갱신
		// ======================================

		ExpectedGroundZ =
			GroundHit.ImpactPoint.Z;

		// ======================================
		// 10. 데칼 배치
		// ======================================

		// 지면보다 약간 위에서
		// 아래 방향으로 데칼 투영
		const FVector DecalLocation =
			GroundHit.ImpactPoint +
			FVector(
				0.0f,
				0.0f,
				ProjectionHeight
			);

		Decal->SetWorldLocation(
			DecalLocation
		);

		Decal->SetWorldRotation(
			DecalRotation
		);

		// 정상 지면에서만 표시
		Decal->SetVisibility(true);
	}
}

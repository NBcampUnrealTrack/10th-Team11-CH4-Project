
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DeathBeamIndicator.generated.h"

class USceneComponent;
class UDecalComponent;
class UMaterialInterface;

/**
 * 데스빔 지형 추적 인디케이터
 *
 * [동작 순서]
 * 1. 데스빔 BT Task에서 인디케이터 생성
 * 2. 천마의 전방 방향 확인
 * 3. 일정 간격으로 지형을 LineTrace
 * 4. 감지한 지형에 데칼을 배치
 * 5. 조준 중 천마 회전에 맞춰 위치 갱신
 * 6. 발사 또는 스킬 중단 시 BT Task에서 제거
 *
 * 실제 레이저 공격 판정과는 독립적으로 작동한다.
 */
UCLASS(Blueprintable)
class TAEGEUK_API ADeathBeamIndicator : public AActor
{
	GENERATED_BODY()

public:

	ADeathBeamIndicator();

protected:

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	// ==========================================
	// 컴포넌트
	// ==========================================

	UPROPERTY(VisibleAnywhere, Category = "DeathBeam|Component")
	TObjectPtr<USceneComponent> SceneRoot;

	// ==========================================
	// 인디케이터 시각 효과
	// ==========================================

	// 지면에 표시할 데칼 머티리얼
	UPROPERTY(EditDefaultsOnly, Category = "DeathBeam|Visual")
	TObjectPtr<UMaterialInterface> WarningMaterial = nullptr;

	// 경고선 폭
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Visual",
		meta = (ClampMin = "10.0")
	)
	float WarningWidth = 70.0f;

	// 경고선 전체 길이
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Visual",
		meta = (ClampMin = "100.0")
	)
	float IndicatorLength = 6000.0f;

	// 천마 중심으로부터 경고선 시작 거리
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Visual",
		meta = (ClampMin = "0.0")
	)
	float StartOffset = 100.0f;

	// ==========================================
	// 지형 감지
	// ==========================================

	// 경고선을 나누는 간격
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Ground",
		meta = (ClampMin = "30.0")
	)
	float SegmentSpacing = 120.0f;

	// 최대 데칼 개수
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Ground",
		meta = (ClampMin = "1", ClampMax = "128")
	)
	int32 MaxSegments = 64;

	// 예상 지면 높이보다 위쪽으로 검사할 거리
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Ground",
		meta = (ClampMin = "50.0")
	)
	float TraceUpHeight = 250.0f;

	// 예상 지면 높이보다 아래쪽으로 검사할 거리
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Ground",
		meta = (ClampMin = "50.0")
	)
	float TraceDownHeight = 600.0f;

	// 연속된 지형 사이에 허용할 높이 차이
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Ground",
		meta = (ClampMin = "10.0")
	)
	float MaxGroundHeightChange = 200.0f;

	// 바닥으로 인정할 최소 노멀 Z값
	// 1.0 = 평평한 바닥
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Ground",
		meta = (ClampMin = "0.0", ClampMax = "1.0")
	)
	float MinGroundNormalZ = 0.55f;

	// 복잡한 메시의 삼각형 충돌을 사용할지
	UPROPERTY(EditDefaultsOnly, Category = "DeathBeam|Ground")
	bool bTraceComplex = false;

	// ==========================================
	// 데칼 투영
	// ==========================================

	// 감지한 바닥보다 데칼을 위에 배치할 높이
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Decal",
		meta = (ClampMin = "0.0")
	)
	float ProjectionHeight = 50.0f;

	// 데칼의 투영 깊이
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Decal",
		meta = (ClampMin = "10.0")
	)
	float ProjectionDepth = 180.0f;

	// 데칼이 아래쪽으로 투영되도록 회전
	UPROPERTY(EditDefaultsOnly, Category = "DeathBeam|Decal")
	float DecalPitch = -90.0f;

	// ==========================================
	// 성능 / 디버그
	// ==========================================

	// 경고선 위치 갱신 주기
	UPROPERTY(
		EditDefaultsOnly,
		Category = "DeathBeam|Performance",
		meta = (ClampMin = "0.02")
	)
	float UpdateInterval = 0.1f;

	// LineTrace 디버그 표시
	UPROPERTY(EditDefaultsOnly, Category = "DeathBeam|Debug")
	bool bShowTraceDebug = false;

private:

	// 생성된 데칼 컴포넌트를 보관
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDecalComponent>> DecalSegments;

	// 데칼 컴포넌트 생성
	void CreateDecalSegments();

	// 지형을 따라 인디케이터 위치 갱신
	void UpdateGroundIndicator();

	// 모든 데칼 숨기기
	void HideAllSegments();
};

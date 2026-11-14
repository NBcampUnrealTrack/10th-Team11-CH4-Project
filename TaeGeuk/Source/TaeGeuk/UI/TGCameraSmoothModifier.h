#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "TGCameraSmoothModifier.generated.h"

/**
 * 카메라 충돌 보정
 * 스프링암은 뒤쪽 지형 · 벽에 걸리면 카메라를 바로 당기고, 풀리면 바로 원래 거리로 돌려서 울퉁불퉁한 곳에서 화면이 툭툭 튐
 * 걸릴 때는 그대로 당기고(PullInSpeed가 0이면 즉시), 풀릴 때는 PullOutSpeed로 천천히 돌아가게 거리만 바꿈 (방향 · 회전은 그대로)
 * 플레이어 블루프린트는 그대로 두고 HUD가 카메라 관리자에 붙임
 */
UCLASS()
class TAEGEUK_API UTGCameraSmoothModifier : public UCameraModifier
{
	GENERATED_BODY()

public:
	/** 장애물에 걸려 가까워질 때 따라가는 빠르기 (0 = 즉시) */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float PullInSpeed = 0.f;

	/** 장애물이 사라져 멀어질 때 돌아가는 빠르기 */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float PullOutSpeed = 4.f;

	/**
	 * 충돌 검사를 다시 할 때 시작점을 올리는 높이 (0 = 스프링암 결과 그대로)
	 * 스프링암 시작점이 발목 높이라 검사 구가 출발하자마자 울퉁불퉁한 땅에 닿아 카메라를 당기므로, 올린 자리에서 다시 검사해 실제 장애물에만 걸리게 함
	 */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float ProbeLift = 70.f;

	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;

private:
	/** 지금 쓰는 카메라 거리 (-1 = 아직 없음) */
	float SmoothedDistance = -1.f;

	/** 순간이동을 알아보려고 지난 프레임 팔 시작점 */
	FVector LastOrigin = FVector::ZeroVector;

	/** 지난 프레임에 장애물이 없을 때의 거리 (줌 연출로 팔 길이가 바뀌면 그만큼은 바로 따라감) */
	float LastFullDistance = -1.f;
};

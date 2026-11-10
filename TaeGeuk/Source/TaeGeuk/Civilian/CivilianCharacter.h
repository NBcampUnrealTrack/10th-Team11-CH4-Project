#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CivilianCharacter.generated.h"

// 맵을 꾸미는 장식용 시민. 놓인 자리 근처를 겁먹은 듯 계속 뛰어다닌다.
// 적이나 플레이어에게 반응하지 않고, 피해도 받지 않는다. 이동은 서버의 ACivilianAIController가 시킨다.
// 달리는 속도는 CharacterMovement의 MaxWalkSpeed로 정한다.
UCLASS()
class TAEGEUK_API ACivilianCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ACivilianCharacter();

	float GetRunRadius() const { return RunRadius; }
	float PickPauseTime() const { return FMath::FRandRange(PauseTimeMin, PauseTimeMax); }

protected:
	// 놓인 자리에서 이 반경 안의 내비메시 위를 뛰어다닌다.
	UPROPERTY(EditAnywhere, Category = "Civilian")
	float RunRadius = 800.f;

	// 목적지에 닿은 뒤 다음 곳으로 뛰기 전에 멈칫하는 시간(초). 범위 안에서 랜덤.
	UPROPERTY(EditAnywhere, Category = "Civilian")
	float PauseTimeMin = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Civilian")
	float PauseTimeMax = 1.5f;
};

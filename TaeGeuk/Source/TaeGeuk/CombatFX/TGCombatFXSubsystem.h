#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TGCombatFXSubsystem.generated.h"

class ATGPlayerCharacter;

/**
 * 전투 연출(Q 발도 · R 각성 · 각성 파이널) 컴포넌트를 플레이어에 붙이는 서브시스템
 * 플레이어 BeginPlay 뒤에 붙이려고 틱에서 확인함
 */
UCLASS()

class TAEGEUK_API UTGCombatFXSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** 이 플레이어에 전투 연출 컴포넌트가 없으면 붙임 */
	static void AttachTo(ATGPlayerCharacter* Player);

private:
	TWeakObjectPtr<ATGPlayerCharacter> Attached;
};

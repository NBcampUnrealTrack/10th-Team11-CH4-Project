#include "CombatFX/TGCombatFXSubsystem.h"

#include "CombatFX/TGBasicAttackFX.h"
#include "CombatFX/TGFinalAttackFX.h"
#include "CombatFX/TGInkAwakeningFX.h"
#include "CombatFX/TGQCombatFX.h"
#include "Kismet/GameplayStatics.h"
#include "TGPlayerCharacter.h"

bool UTGCombatFXSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UTGCombatFXSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTGCombatFXSubsystem, STATGROUP_Tickables);
}

void UTGCombatFXSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	// 새 플레이어(맵 이동 · 부활)마다 BeginPlay가 끝난 뒤 한 번만 붙임
	if (!Player || Player == Attached.Get() || !Player->HasActorBegunPlay())
	{
		return;
	}
	AttachTo(Player);
	Attached = Player;
}

void UTGCombatFXSubsystem::AttachTo(ATGPlayerCharacter* Player)
{
	if (!Player)
	{
		return;
	}
	// 컴포넌트의 BeginPlay가 RegisterComponent 안에서 돌므로 값은 그 전에 넣어야 함
	if (!Player->FindComponentByClass<UTGQCombatFX>())
	{
		UTGQCombatFX* QFX = NewObject<UTGQCombatFX>(Player, TEXT("TG_QCombatFX"));
		QFX->RegisterComponent();
	}
	// R 각성: 팀 각성 몽타주 · 소리를 이 연출(먹 스밈 → 응축 → 굴절 방출, 4.8초)로 바꿈
	if (!Player->FindComponentByClass<UTGInkAwakeningFX>())
	{
		UTGInkAwakeningFX* RFX = NewObject<UTGInkAwakeningFX>(Player, TEXT("TG_InkAwakeningFX"));
		RFX->RegisterComponent();
	}
	// 파이널: 확정한 설정(관통 검기 · 큰 베기 · 먹불 · 화면 판정 · 발밑 문양)은 컴포넌트 기본값
	if (!Player->FindComponentByClass<UTGFinalAttackFX>())
	{
		UTGFinalAttackFX* FinalFX = NewObject<UTGFinalAttackFX>(Player, TEXT("TG_FinalAttackFX"));
		FinalFX->RegisterComponent();
	}
	// 평타 · 각성 평타: 칼 궤적 · 적중 먹 · 역경직 · 타수별 소리
	if (!Player->FindComponentByClass<UTGBasicAttackFX>())
	{
		UTGBasicAttackFX* BasicFX = NewObject<UTGBasicAttackFX>(Player, TEXT("TG_BasicAttackFX"));
		BasicFX->RegisterComponent();
	}
}

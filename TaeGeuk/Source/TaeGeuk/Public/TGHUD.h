#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TGGameInstance.h"
#include "TGHUD.generated.h"

class UTGHUDWidget;
class UPostProcessComponent;
class UMaterialInterface;
class ATGPlayerCharacter;
class UTGEquipmentComponent;
class UCheonmaHealthComponent;
class FFloatProperty;
class FBoolProperty;

/**
 * 인게임 HUD 액터 (게임모드의 HUD Class로 지정)
 * 시작할 때 WBP_TGHUD를 만들어 화면에 띄움
 * 게임 상태는 팀 델리게이트(체력, 레벨 업, 기술 해금, 장비 변경, 천마 사망)를 구독해서 위젯에 넘기고 플레이어 상태 소리(UTGSoundSubsystem)를 부름
 * 알림이 없는 값(스태미나, 기, 각성 여부, 검기, 레이더, 보스 체력)은 HUD가 직접 읽음 (팀 델리게이트가 생기면 구독으로 바꿈)
 * 화면 톤(평소 수묵 톤, 각성 흑백) 후처리도 여기서 화면 전체에 걸어 레벨마다 볼륨을 두지 않아도 됨
 */
UCLASS()
class TAEGEUK_API ATGHUD : public AHUD
{
	GENERATED_BODY()

public:
	ATGHUD();

	virtual void Tick(float DeltaSeconds) override;

	/** 화면에 띄운 HUD 위젯 (BeginPlay 전에는 비어 있음) */
	UFUNCTION(BlueprintPure, Category = "UI|HUD")
	UTGHUDWidget* GetHUDWidget() const;

	/** 게임 상태 연결 켜기·끄기 (끄면 HUD 시험 액터가 넘긴 값을 덮어쓰지 않음, 다시 켜면 지금 값으로 다시 채움) */
	UFUNCTION(BlueprintCallable, Category = "UI|HUD")
	void SetGameStateBinding(bool bEnabled);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 띄울 HUD 위젯 클래스 (기본 WBP_TGHUD) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	TSubclassOf<UTGHUDWidget> HUDWidgetClass;

	/** 화면 톤 후처리 머티리얼 (기본 MI_PP_InkTone, 비우면 화면 톤을 끔). 각성 흑백은 MPC_UI의 Awaken 값을 따름 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Tone")
	TObjectPtr<UMaterialInterface> InkToneMaterial;

	/** 화면 톤을 거는 후처리 (범위 없음, 이 HUD를 가진 플레이어 화면에만 적용) */
	UPROPERTY(VisibleAnywhere, Category = "UI|Tone")
	TObjectPtr<UPostProcessComponent> InkTonePostProcess;

	// 게임 상태 연결

	/** 레이더 적과 보스를 다시 찾는 간격 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	float ScanInterval = 0.1f;

	/** 레이더에 넣을 적의 최대 거리 (미터, 위젯 레이더 반경 밖은 테두리 안쪽에 옅게 보임) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	float RadarSearchRange = 45.f;

	/** 보스 체력바를 띄우는 거리 (미터) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	float BossBarRange = 50.f;

	/** 천마 체력바 이름 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	FText CheonmaName;

	/** 보스 단계 문구 ({0} = 단계 번호) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	FText BossPhaseFormat;

	/** 레벨 업 기록 문구 ({0} = 새 레벨) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	FText LevelUpLogFormat;

	/** 기술 해금 기록 문구 (Q · E · R 순서) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Bind")
	TArray<FText> SkillUnlockLogs;

private:
	/** 조종 중인 캐릭터가 바뀌면 구독을 옮김 */
	void BindPlayer(APawn* Pawn);

	/** 캐릭터 쪽 구독을 모두 끊음 */
	void UnbindPlayer();

	/** 알림이 없는 캐릭터 값(스태미나, 기, 각성 여부, 검기)을 읽어 바뀐 것만 위젯에 넘김 */
	void PollPlayer();

	/** 주변 적을 레이더에, 가까운 천마를 보스 체력바에 넘김 */
	void ScanFoes();

	/** 보스 체력바 숨김과 천마 사망 구독 해제 */
	void HideBoss();

	UFUNCTION()
	void HandleHealthChanged(float CurrentHealth, float MaxHealth);

	UFUNCTION()
	void HandleLevelUp(int32 NewLevel);

	UFUNCTION()
	void HandleSkillUnlocked(ETGSkillSlot SkillSlot);

	UFUNCTION()
	void HandleEquipmentChanged();

	UFUNCTION()
	void HandleCheonmaDied();

	UPROPERTY()
	TObjectPtr<UTGHUDWidget> HUDWidget;

	/** 구독 중인 조종 대상·캐릭터·게임 인스턴스·장비·천마 */
	TWeakObjectPtr<APawn> BoundPawn;
	TWeakObjectPtr<ATGPlayerCharacter> BoundPlayer;
	TWeakObjectPtr<UTGGameInstance> BoundGameInstance;
	TWeakObjectPtr<UTGEquipmentComponent> BoundEquipment;
	TWeakObjectPtr<UCheonmaHealthComponent> BoundCheonma;

	/** 팀 캐릭터의 보호된 값(각성·검기)을 블루프린트처럼 이름으로 읽기 위한 속성 정보 */
	FFloatProperty* QiProperty = nullptr;
	FFloatProperty* MaxQiProperty = nullptr;
	FFloatProperty* SwordEnergyProperty = nullptr;
	FBoolProperty* AwakenedProperty = nullptr;
	FFloatProperty* Phase2HPProperty = nullptr;

	/** 사운드 서브시스템 (없으면 소리만 안 남) */
	class UTGSoundSubsystem* GetSoundSubsystem() const;

	/** 지난 체력 (줄었을 때 피격·사망 소리, 처음 값과 최대치가 바뀐 경우는 건너뜀) */
	float LastHealth = 0.f;
	float LastMaxHealth = 0.f;
	bool bHealthKnown = false;

	/** 마지막으로 위젯에 넘긴 값 (바뀔 때만 다시 넘김, -1은 아직 안 넘김) */
	float LastStamina = -1.f;
	float LastMaxStamina = -1.f;
	float LastQiFraction = -1.f;
	int32 LastGems = -1;
	int32 LastAwake = -1;
	bool bBossShown = false;
	bool bBindingEnabled = true;
	float ScanTimer = 0.f;
};

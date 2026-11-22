#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TGSessionSubsystem.generated.h"

class USoundMix;

/** 소리 크기 종류 */
UENUM(BlueprintType)
enum class ETGVolume : uint8
{
	Master,
	/** 배경음 · 환경음 말고 모든 소리 (팀 스킬 · 적 소리 포함) */
	Effects,
	Music,
	Ambience
};

/**
 * 한 판의 기록과 화면 설정 (레벨을 옮겨도 남음, 세이브 없음)
 * 기록: 플레이 시간 · 처치한 적 · 각성 횟수 · 사망 횟수 (클리어 화면)
 * 설정: 소리 크기(전체 · 효과음 · 배경음 · 환경음, 다음 실행에도 남음) · 피해 숫자 표시 (일시정지의 설정)
 * 가진 장비: 보상 창으로 받은 장비 (장비 창의 '장착' 카드, 장비 컴포넌트에 가진 목록이 생기면 그쪽으로 옮김)
 * 들고 갈 장비: 클리어 뒤 마을로 갈 때 입던 장비 (새 맵의 캐릭터에 다시 입힘)
 */
UCLASS()
class TAEGEUK_API UTGSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 처음부터 지난 시간 (초, 일시정지 중에도 흐름) */
	UFUNCTION(BlueprintPure, Category = "UI|Session")
	float GetPlayTimeSeconds() const;

	/** 플레이 시간을 지금부터 다시 셈. 클리어 시간에서 프롤로그를 뺄 때 씀 */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void RestartPlayClock();

	/** 적 처치 하나 더함 */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void AddKill();

	/** 각성 한 번 더함 */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void AddAwakening();

	/** 쓰러짐 하나 더함 */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void AddDeath();

	/** 처치한 적 수 */
	UFUNCTION(BlueprintPure, Category = "UI|Session")
	int32 GetKills() const;

	/** 각성 횟수 */
	UFUNCTION(BlueprintPure, Category = "UI|Session")
	int32 GetAwakenings() const;

	/** 쓰러진 횟수 */
	UFUNCTION(BlueprintPure, Category = "UI|Session")
	int32 GetDeaths() const;

	/** 받은 장비 더함 (보상 창) */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void AddOwnedItems(const TArray<FName>& ItemIDs);

	/** 받은 장비면 true (입고 있는 것은 장비 창이 따로 셈) */
	UFUNCTION(BlueprintPure, Category = "UI|Session")
	bool IsItemOwned(FName ItemID) const;

	/** 받은 장비 모두 */
	UFUNCTION(BlueprintPure, Category = "UI|Session")
	TArray<FName> GetOwnedItems() const;

	/** 맵을 옮길 때 입던 장비를 맡김 */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void SetCarriedGear(const TArray<FName>& ItemIDs);

	/** 맡긴 장비가 있으면 true */
	UFUNCTION(BlueprintPure, Category = "UI|Session")
	bool HasCarriedGear() const;

	/** 맡긴 장비를 꺼냄 (꺼내면 비움) */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	TArray<FName> TakeCarriedGear();

	/** 맵을 옮길 때 기 게이지 값을 맡김 */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void SetCarriedQi(float Qi);

	/** 맡긴 기가 있으면 true */
	UFUNCTION(BlueprintPure, Category = "UI|Session")
	bool HasCarriedQi() const;

	/** 맡긴 기를 꺼냄 (꺼내면 비움, 없으면 -1) */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	float TakeCarriedQi();

	/** 기록(시간 · 처치 · 각성 · 사망)과 받은 장비를 처음으로 되돌림 (설정은 그대로 둠) */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void ResetRecord();

	/** 새 판: 기록 · 받은 장비에 더해 퀘스트 진행과 레벨 · 경험치도 처음으로 되돌림 (설정은 그대로 둠) */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void ResetForNewGame();

	/** 종류별 소리 크기 (0~1, 다음 실행에도 남음) */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void SetVolume(ETGVolume Kind, float Volume);

	UFUNCTION(BlueprintPure, Category = "UI|Session")
	float GetVolume(ETGVolume Kind) const;

	/** 소리 크기를 오디오 장치에 다시 걺 (맵을 열 때) */
	void ApplyVolumes();

	/** 전체 소리 크기 (0~1) */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void SetMasterVolume(float Volume);

	/** 전체 소리 크기 (0~1) */
	UFUNCTION(BlueprintPure, Category = "UI|Session")
	float GetMasterVolume() const;

	/** 피해 숫자 표시 켜기·끄기 */
	UFUNCTION(BlueprintCallable, Category = "UI|Session")
	void SetShowDamageNumbers(bool bShow);

	/** 피해 숫자 표시 여부 */
	UFUNCTION(BlueprintPure, Category = "UI|Session")
	bool GetShowDamageNumbers() const;

private:
	double StartSeconds = 0.0;
	int32 Kills = 0;
	int32 Awakenings = 0;
	int32 Deaths = 0;
	TSet<FName> OwnedItems;
	TArray<FName> CarriedGear;
	float CarriedQi = -1.f;
	/** 전체 · 효과음 · 배경음 · 환경음 (ETGVolume 순서) */
	float Volumes[4] = { 1.f, 1.f, 1.f, 1.f };
	bool bShowDamageNumbers = true;

	/** 종류별 크기를 거는 사운드 믹스 */
	UPROPERTY(Transient)
	TObjectPtr<USoundMix> VolumeMix;
};

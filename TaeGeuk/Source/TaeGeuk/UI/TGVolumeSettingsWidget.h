#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/TGSessionSubsystem.h"
#include "TGVolumeSettingsWidget.generated.h"

class USlider;
class UTextBlock;

/**
 * 소리 크기 (전체 · 효과음 · 배경음 · 환경음)
 * 일시정지 설정과 메인메뉴 설정 판에 같이 들어감. 한 줄에 이름 · 슬라이더 · 퍼센트, 값은 세션이 저장해 다음 실행에도 남음
 */
UCLASS()
class TAEGEUK_API UTGVolumeSettingsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 세션에 저장된 값으로 다시 맞춤 */
	void Refresh();

	/** 종류별 크기를 바꿈 (설정 판 슬라이더와 같음) */
	UFUNCTION(BlueprintCallable, Category = "UI|Volume")
	void SetVolume(ETGVolume Kind, float Volume);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleMasterChanged(float Value);

	UFUNCTION()
	void HandleEffectsChanged(float Value);

	UFUNCTION()
	void HandleMusicChanged(float Value);

	UFUNCTION()
	void HandleAmbienceChanged(float Value);

	void BuildTree();
	void Apply(ETGVolume Kind, float Value);
	UTGSessionSubsystem* GetSession() const;

	/** 종류별 슬라이더 (ETGVolume 순서) */
	UPROPERTY()
	TArray<TObjectPtr<USlider>> Sliders;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> ValueTexts;
};

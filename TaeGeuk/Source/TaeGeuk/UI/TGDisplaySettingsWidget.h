#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Containers/Ticker.h"
#include "GenericPlatform/GenericWindow.h"
#include "TGDisplaySettingsWidget.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class UWidget;

/**
 * 화면 설정 (해상도 · 화면 모드 · 적용)
 * 일시정지 설정과 메인메뉴 설정 판에 같이 들어감. 값은 엔진의 게임 사용자 설정에 저장되어 다음에 켤 때도 남음
 * 적용 뒤 정해진 시간 안에 '유지'를 누르지 않으면 이전 화면으로 되돌림 (화면이 안 나오는 해상도를 골랐을 때 대비)
 */
UCLASS()
class TAEGEUK_API UTGDisplaySettingsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 해상도를 하나 앞 · 뒤로 옮김 */
	UFUNCTION(BlueprintCallable, Category = "UI|Display")
	void StepResolution(int32 Delta);

	/** 화면 모드를 하나 앞 · 뒤로 옮김 (전체 화면 · 테두리 없는 창 · 창 모드) */
	UFUNCTION(BlueprintCallable, Category = "UI|Display")
	void StepWindowMode(int32 Delta);

	/** 고른 해상도 · 화면 모드를 적용 */
	UFUNCTION(BlueprintCallable, Category = "UI|Display")
	void Apply();

	/** 바뀐 화면을 유지 */
	UFUNCTION(BlueprintCallable, Category = "UI|Display")
	void Keep();

	/** 이전 화면으로 되돌림 */
	UFUNCTION(BlueprintCallable, Category = "UI|Display")
	void Revert();

	/** 상태 글 (고른 값 · 적용된 값 · 유지 대기 남은 초 · 목록 수) */
	UFUNCTION(BlueprintPure, Category = "UI|Display")
	FString GetStateText() const;

	/** 엔진에 저장된 지금 값으로 다시 맞춤 */
	void Refresh();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 적용 뒤 유지를 기다리는 시간 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Display")
	float ConfirmSeconds = 15.f;

	/** 목록에 넣을 가장 작은 해상도 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Display")
	FIntPoint MinResolution = FIntPoint(1280, 720);

private:
	UFUNCTION()
	void HandleResolutionPrev();

	UFUNCTION()
	void HandleResolutionNext();

	UFUNCTION()
	void HandleModePrev();

	UFUNCTION()
	void HandleModeNext();

	UFUNCTION()
	void HandleApply();

	UFUNCTION()
	void HandleKeep();

	UFUNCTION()
	void HandleRevert();

	void BuildTree();
	void BuildResolutions();
	void UpdateTexts();
	void PlaySelect() const;
	bool TickConfirm(float DeltaTime);
	void StopConfirm();

	/** 고를 수 있는 해상도 (큰 것부터) */
	TArray<FIntPoint> Resolutions;
	int32 ResolutionIndex = 0;
	TEnumAsByte<EWindowMode::Type> WindowMode = EWindowMode::Fullscreen;

	/** 유지를 기다리며 남은 초 (-1 = 기다리지 않음), 되돌릴 이전 화면 */
	float ConfirmLeft = -1.f;
	FTSTicker::FDelegateHandle ConfirmTicker;
	FIntPoint PrevResolution = FIntPoint::ZeroValue;
	TEnumAsByte<EWindowMode::Type> PrevWindowMode = EWindowMode::Fullscreen;

	/** 이 모드에서 고를 수 있는 해상도인지 확인 (모니터보다 크면 제외, 창 모드는 제목줄 · 작업 표시줄만큼 넘치므로 모니터 크기도 제외) */
	bool IsAllowed(const FIntPoint& Resolution) const;

	/** 에디터 플레이에서는 엔진이 해상도 바꾸기를 처리하지 않으므로 잠금 (실행 파일 · 독립형 게임에서만 바뀜) */
	bool IsLocked() const;

	/** 지금 고른 해상도 (테두리 없는 창은 모니터 해상도) */
	FIntPoint GetSelectedResolution() const;

	UPROPERTY()
	TObjectPtr<UTextBlock> ResolutionText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ModeText;

	UPROPERTY()
	TObjectPtr<UWidget> ResolutionArrows;

	UPROPERTY()
	TObjectPtr<UWidget> ModeArrows;

	/** 잠겼을 때 이유 */
	UPROPERTY()
	TObjectPtr<UTextBlock> NoteText;

	UPROPERTY()
	TObjectPtr<UButton> ApplyButton;

	UPROPERTY()
	TObjectPtr<UBorder> ApplyFrame;

	UPROPERTY()
	TObjectPtr<UTextBlock> ApplyLabel;

	UPROPERTY()
	TObjectPtr<UWidget> ConfirmRow;

	UPROPERTY()
	TObjectPtr<UTextBlock> ConfirmText;
};

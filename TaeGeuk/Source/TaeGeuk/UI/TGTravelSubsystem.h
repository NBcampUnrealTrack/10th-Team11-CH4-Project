#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TGTravelSubsystem.generated.h"

class STGTravelScreen;
class UFont;
class UMaterialInstanceDynamic;
class UTexture2D;

/**
 * 레벨 이동 연출 (11/16 QA 5단계) — OpenLevel 대신 UTGTravelSubsystem::Travel을 부름
 * 떠나기: 가운데서 먹이 번져 화면을 덮고 갈 곳 이름과 먹 원이 떠오름 (배경음은 줄어듦)
 * 불러오기: 실행 파일에서는 같은 그림의 로딩 화면이 먹 원을 돌림 (MoviePlayer, 에디터 PIE는 덮은 그림에서 멈춤)
 * 도착: 주변(월드 파티션 · 스트리밍 레벨 · 텍스처 · 셰이더)이 준비될 때까지 덮어 두었다가 가운데부터 먹이 걷힘
 * 덮개는 뷰포트에 바로 얹은 Slate 위젯이라 레벨이 바뀌어도 남음 (UMG 위젯은 레벨이 바뀌면 지워짐)
 */
UCLASS()
class TAEGEUK_API UTGTravelSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	/** 레벨 이동 (OpenLevel과 같은 레벨 이름: 짧은 이름 또는 /Game/... 경로). 이미 옮기는 중이면 false */
	static bool Travel(const UObject* WorldContextObject, FName Level);
	static bool TravelToWorld(const UObject* WorldContextObject, const TSoftObjectPtr<UWorld>& Level);

	/** 레벨 이동 (블루프린트용) */
	UFUNCTION(BlueprintCallable, Category = "UI|Travel")
	bool TravelTo(FName Level);

	/** 떠나기 · 불러오기 · 도착 연출 중인지 */
	UFUNCTION(BlueprintPure, Category = "UI|Travel")
	bool IsTravelling() const { return Phase != EPhase::Idle; }

	/** 덮개 가운데 장소 이름 (레벨 이름으로 정함, 메인 메뉴 등은 빈 글) */
	static FText GetPlaceName(const FString& Level);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	virtual void Tick(float DeltaTime) override;
	virtual ETickableTickType GetTickableTickType() const override
	{
		return HasAnyFlags(RF_ClassDefaultObject) ? ETickableTickType::Never : ETickableTickType::Conditional;
	}
	virtual bool IsTickable() const override { return Phase != EPhase::Idle; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

private:
	enum class EPhase : uint8
	{
		Idle,
		/** 먹이 번져 덮는 중 */
		Leaving,
		/** OpenLevel을 불렀고 새 레벨을 기다림 */
		Loading,
		/** 새 레벨에 왔고 주변이 준비되기를 기다림 (덮은 채) */
		Arriving,
		/** 먹이 걷히는 중 */
		Revealing
	};

	void StartLeaving(UWorld* World, const FString& Level);
	void StartLoading();
	void HandlePostLoadMap(UWorld* LoadedWorld);
	void StartRevealing(const TCHAR* Reason);
	void Finish();

	/** 새 레벨 주변이 다 그려질 준비가 됐는지 (아니면 Waiting에 기다리는 것) */
	bool IsWorldReady(UWorld* World, double Elapsed, FString& Waiting) const;

	/** 지금 단계의 그림 값을 덮개에 넣음 */
	void ApplyLook(double Elapsed);

	/** 내 플레이어의 이동 · 시점 입력을 막거나 풂 (덮인 동안) */
	void BlockPlayerInput(UWorld* World, bool bBlock);

	void LoadResources();
	void RemoveScreen();

	EPhase Phase = EPhase::Idle;
	double PhaseStart = 0.0;
	/** 먹 원이 도는 기준 시각 (덮개와 로딩 화면이 같은 각도로 이어지게) */
	double Epoch = 0.0;
	/** 준비된 뒤 조금 더 덮어 두는 기준 시각 (-1 = 아직 준비 안 됨) */
	double ReadyAt = -1.0;
	double LastWaitLog = 0.0;

	FString TargetLevel;
	FText PlaceName;
	bool bInputBlocked = false;

	TSharedPtr<STGTravelScreen> Screen;
	FDelegateHandle PostLoadMapHandle;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> InkMaterial;

	UPROPERTY()
	TObjectPtr<UTexture2D> RingTexture;

	UPROPERTY()
	TObjectPtr<UFont> TitleFont;
};

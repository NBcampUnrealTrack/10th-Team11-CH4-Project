#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TGInkAwakeningFX.generated.h"

class ATGPlayerCharacter;
class ACameraActor;
class UPostProcessComponent;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UUserWidget;
class UPrimitiveComponent;
class UAudioComponent;
class UVolumeTexture;
class UNiagaraSimCache;
class UTextureRenderTargetVolume;
class UTextureRenderTarget2D;
class USceneCaptureComponent2D;

/**
 * R 각성 도입 연출
 * 실제 플레이어 스켈레톤 · 카메라 · R 각성 상태 이벤트를 받아 재생함
 * 확정한 연출의 실행 옵션은 InkFlag()에 고정해 둠
 */
UCLASS(ClassGroup = Effects, meta = (BlueprintSpawnableComponent))

class TAEGEUK_API UTGInkAwakeningFX : public UActorComponent
{
	GENERATED_BODY()
public:
	UTGInkAwakeningFX();
	virtual void BeginPlay() override;
	virtual void TickComponent(float Dt, ELevelTick Tick, FActorComponentTickFunction* Fn) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UFUNCTION()
	void OnAwakening(bool bEnabled);
	UFUNCTION(BlueprintCallable, Category = "InkStudy")
	static bool ImportVolumeCache(const FString& Filename, int32 Size, int32 Count);
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	float SequenceTime = -1;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	bool bPlaying = false;

private:
	UPROPERTY()
	TObjectPtr<ATGPlayerCharacter> Player = nullptr;
	UPROPERTY()
	TObjectPtr<APlayerController> Controller = nullptr;
	UPROPERTY()
	TObjectPtr<ACameraActor> Camera = nullptr;
	UPROPERTY()
	TObjectPtr<AActor> PreviousView = nullptr;
	UPROPERTY()
	TObjectPtr<UPostProcessComponent> Post = nullptr;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Flow = nullptr;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Clouds = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PostMID = nullptr;
	// 굴절이 화면 가장자리 밖을 읽을 때 쓰는 캐릭터 없는 배경 캡처 (QInkBackgroundCapture 옵션)
	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> InkBackgroundCapture = nullptr;
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> InkBackgroundTarget = nullptr;
	float InkBackgroundPreviousTime = -1.f;
	void UpdateInkBackground();
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FlowMID = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CloudMID = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PetalMID = nullptr;
	UPROPERTY()
	TObjectPtr<UNiagaraComponent> Petal = nullptr;
	UPROPERTY()
	TObjectPtr<UNiagaraComponent> FluidStudy = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FluidMID = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DropletMID = nullptr;
	UPROPERTY()
	TObjectPtr<UNiagaraSimCache> FluidDebugCache = nullptr;
	UPROPERTY()
	TObjectPtr<UTextureRenderTargetVolume> InkDensityRT = nullptr;
	UPROPERTY()
	TObjectPtr<UTextureRenderTargetVolume> InkColorRT = nullptr;
	UPROPERTY()
	TObjectPtr<UTextureRenderTargetVolume> InkDyeA = nullptr;
	UPROPERTY()
	TObjectPtr<UTextureRenderTargetVolume> InkDyeB = nullptr;
	bool bInkDyeSwap = false;
	bool bInkDyeStatsDone = false;
	bool bFluidDebugDone = false;
	int32 FluidDebugStage = 0;
	float FluidProbeTime = 0;
	FVector FluidProbeCore = FVector::ZeroVector;
	UPROPERTY()
	TObjectPtr<UAudioComponent> RVoice = nullptr;
	UPROPERTY()
	TArray<TObjectPtr<UVolumeTexture>> VolumeFrames;
	UPROPERTY()
	TArray<TObjectPtr<UUserWidget>> Widgets;
	TArray<float> WidgetOpacity;

	struct FStencilState
	{
		TWeakObjectPtr<UPrimitiveComponent> Part;
		bool bEnabled = false;
		int32 Value = 0;
	};

	TArray<FStencilState> Stencils;

	struct FActorState
	{
		TWeakObjectPtr<AActor> Actor;
		float Dilation = 1;
	};

	TArray<FActorState> Suspended;
	FVector SavedEye = FVector::ZeroVector;
	FVector InkOrigin = FVector::ZeroVector;
	FVector PressureOrigin = FVector::ZeroVector;
	bool bPressureReleased = false;
	FRotator SavedRotation = FRotator::ZeroRotator;
	float SavedFOV = 90;
	bool bHeadHiddenForShot = false;
	bool bHeadWasHidden = false;

	struct FVisibilityState
	{
		TWeakObjectPtr<UPrimitiveComponent> Part;
		bool bVisible = true;
	};

	TArray<FVisibilityState> CloseupParts;

	struct FInkMote
	{
		FVector Origin, Direction;
		float Birth = 0, Seed = 0;
		bool bSpawned = false;
	};

	TArray<FInkMote> InkMotes;
	FVector MotePosition(const FInkMote& M, float Time) const;
	void DrawClouds();
	void SetCloseupVisibility(bool bClose);
	void Finish();
	void DrawFlow();
	void AdvanceInk(float TargetTime, const FVector& Hand);
	void AdvanceInkDetails(float TargetTime, const FVector& Hand);
	void DrawInkDetails();

	struct FInkDetail
	{
		FVector Position, Velocity;
		float Seed = 0, Birth = 0;
	};

	TArray<FInkDetail> InkDetails;
	float DetailSimTime = 0;

	struct FInkParcel
	{
		FVector Position, Velocity;
		float Radius = 6, Seed = 0;
	};

	TArray<FInkParcel> InkParcels;
	bool bInkBurstReleased = false;
	float InkSimTime = 0, InkSurfaceMaxMs = 0;
	int32 InkSurfaceMaxVertices = 0;
	void SetAwakenTone(float Amount);
};

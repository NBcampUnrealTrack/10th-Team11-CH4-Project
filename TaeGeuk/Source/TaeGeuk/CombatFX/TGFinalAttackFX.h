#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TGFinalAttackFX.generated.h"
class ATGPlayerCharacter;
class AEnemyCharacter;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class ACameraActor;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UPrimitiveComponent;
class USoundBase;
class UMaterialInterface;

namespace FinalFX
{
	struct FMesh;
}
class UStaticMeshComponent;
class UAnimMontage;
class UPointLightComponent;
class UNiagaraComponent;

struct FFinalStencil
{
	TWeakObjectPtr<UPrimitiveComponent> Part;
	bool bEnabled = false;
	int32 Value = 0;
};

struct FFinalBladeSample
{
	FVector Base, Tip;
	float Time = 0;
};

struct FFinalIntake
{
	FVector Source, Control;
	bool bEmitted = false;
};

struct FFinalHit
{
	FVector Position;
	float Time = 0;
};

struct FFinalGroundPass
{
	FVector Surface;
	float Distance;
	float ReachedAt;
	bool bValid;
};

/**
 * 각성 파이널 연출
 * 실제 파이널 입력과 몽타주 노티파이를 지켜보며 재생하는 독립 연출 컴포넌트
 * 확정한 연출 설정은 멤버 기본값으로 둠
 */
UCLASS(ClassGroup = Effects, meta = (BlueprintSpawnableComponent))

class TAEGEUK_API UTGFinalAttackFX : public UActorComponent
{
	GENERATED_BODY()
public:
	UTGFinalAttackFX();
	virtual void BeginPlay() override;
	virtual void TickComponent(float Dt, ELevelTick Tick, FActorComponentTickFunction* Fn) override;
	UFUNCTION(BlueprintCallable)
	void PrimeAwakened();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	float Age = -1;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	int32 ConfirmedHits = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	int32 CurrentVertices = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	int32 IntakeActive = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	int32 IntakeAbsorbed = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	bool bPlaying = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	bool bFinished = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	float MaximumBuildMs = 0;
	// 연출 설정 (켤 기능 · 머티리얼 · 소리)
	bool bPiercingWave = true;
	bool bGrandCut = true;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> BrushCutMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> LayeredCutMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> SweptStrokeMaterial;
	bool bFlameWave = true;
	bool bScreenSweep = true;
	bool bGroundSeal = true;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> CutPressurePost;
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> ContactVariations;
	UPROPERTY()
	TObjectPtr<USoundBase> LaunchSound;
	UPROPERTY()
	TObjectPtr<USoundBase> ContactSound;

	void GetBladeForReview(FVector& Base, FVector& Tip) const
	{
		Blade(Base, Tip);
	}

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
	TObjectPtr<UProceduralMeshComponent> Surface = nullptr;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Pressure = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> InkMID = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PressureMID = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PostMID = nullptr;
	UPROPERTY()
	TObjectPtr<UPostProcessComponent> Post = nullptr;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sword = nullptr;
	UPROPERTY()
	TObjectPtr<UAnimMontage> Montage = nullptr;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> BladeLight = nullptr;
	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> InkBackgroundCapture = nullptr;
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> InkBackgroundTarget = nullptr;
	TArray<FFinalStencil> Stencils;
	bool bCameraOnly = false;
	void UpdateInkBackground();
	UPROPERTY()
	TObjectPtr<UNiagaraComponent> Petal = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PetalMID = nullptr;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DeathMaterials;
	TArray<float> DeathTimes;
	FVector Origin, Forward, Right, SavedEye;
	FVector FieldAnchor, FieldAxis, FieldAcross;
	FRotator SavedRotation;
	float SavedFOV = 80;
	float VisualTime = 0;
	bool bHUDHidden = false;
	bool bPreviousFinalState = false;
	TMap<TWeakObjectPtr<AEnemyCharacter>, float> Health;
	TArray<FFinalBladeSample> BladeSamples;
	TArray<FFinalHit> Hits;
	TArray<FFinalIntake> Intake;
	bool bWaveRequested = false;
	bool bWaveReleased = false;
	FVector WaveTip = FVector::ZeroVector;
	float ReleaseAge = 0.f;
	float LastTravel = 0.f;
	TSet<TWeakObjectPtr<AActor>> Pierced;
	TArray<FFinalHit> WaveContacts;
	TArray<FFinalGroundPass> GroundPass;
	void RequestWave();
	void LockScreenTargets();
	void TickScreenSweep(float Flight);
	void HitLockedTarget(AActor* Target, const FVector& Contact, float Travel, bool bBlade);
	float FoldDistance(const FVector& Location) const;
	TArray<TWeakObjectPtr<AActor>> LockedTargets;
	float FoldScale = 1.f;
	void TickPiercingWave();
	FVector WavePoint(float Travel, float Across) const;
	float WaveSpan(float Travel) const;
	void BuildPiercingWave(FinalFX::FMesh& Mesh) const;
	void BuildGrandCut(FinalFX::FMesh& Mesh) const;
	void BuildSweptStroke(FinalFX::FMesh& Mesh, float Flight) const;
	void BuildBrushCut(FinalFX::FMesh& Mesh, float Flight) const;
	void Start();
	void Stop();
	void AnimateCamera();
	void Rebuild();
	void Blade(FVector& Base, FVector& Tip) const;
};

#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TGQCombatFX.generated.h"
class ATGPlayerCharacter;
class AEnemyCharacter;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UNiagaraSystem;
class UPoseableMeshComponent;
class USoundBase;

struct FInkBladeSample
{
	FVector Base, Tip;
	float Time = 0;
	int32 Stroke = 0;
};

struct FInkPressurePulse
{
	FVector Origin, Forward;
	float Born = 0, Radius = 0;
};

struct FInkPigmentFlake
{
	FVector Origin, Velocity, Axis;
	float Born = 0, Length = 0, Width = 0;
	int32 Seed = 0;
};

/**
 * Q 발도 연출
 * UTGCombatFXSubsystem이 플레이어에 붙이고, Q 쿨타임이 시작되면 재생함
 */
UCLASS(ClassGroup = Effects, meta = (BlueprintSpawnableComponent))

class TAEGEUK_API UTGQCombatFX : public UActorComponent
{
	GENERATED_BODY()
public:
	UTGQCombatFX();
	virtual void BeginPlay() override;
	virtual void TickComponent(float Dt, ELevelTick Tick, FActorComponentTickFunction* Fn) override;
	UFUNCTION()
	void SkillStarted(uint8 Slot, float Remaining, float Total);
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UMaterialInterface> StrokeMaterial = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UNiagaraSystem> ContactSystem = nullptr;
	/** 각성 Q에만 기본 발도 소리(플레이어 DrawSwordSound)와 같은 시작점에 겹치는 소리 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<USoundBase> AwakenedLayerSound;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	int32 ConfirmedImpacts = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	int32 SwordSamples = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	float TravelledCm = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	float Age = -1;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	bool bAwakened = false;

private:
	UPROPERTY()
	TObjectPtr<ATGPlayerCharacter> Player = nullptr;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sword = nullptr;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Surface = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MID = nullptr;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> BrushSurface = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BrushMID = nullptr;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> PressureSurface = nullptr;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PressureMID = nullptr;
	TArray<FInkPressurePulse> PressurePulses;
	TArray<FInkBladeSample> BladeHistory;
	TArray<FInkPigmentFlake> PigmentFlakes;
	void RebuildBrush();
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DustMaterials;
	UPROPERTY()
	TArray<TObjectPtr<UPoseableMeshComponent>> Echoes;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> EchoMaterials;
	TArray<float> EchoBirths;
	TArray<float> DustBirths;
	TMap<TWeakObjectPtr<AEnemyCharacter>, float> Health;
	TArray<FVector> V;
	TArray<FVector2D> UV, Meta;
	TArray<int32> Indices;
	FVector LastBase, LastTip, LastRoot, Direction;
	bool bHaveSample = false, bDirty = false;
	void Blade(FVector& Base, FVector& Tip) const;
	void Quad(FVector A, FVector B, FVector C, FVector D, float Born, float Role, float U0 = 0, float U1 = 1);
	void Impact(AEnemyCharacter* Enemy);
};

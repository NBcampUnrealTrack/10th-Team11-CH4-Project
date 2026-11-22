#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TGFreeInkSlash.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;
class UTGInkArcReference;
class USoundBase;

UCLASS(Blueprintable)
class TGINKSLASH_API ATGFreeInkSlash : public AActor
{
	GENERATED_BODY()
public:
	ATGFreeInkSlash();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ink Slash")
	bool bPlayOnBegin = true;
	/** 넓은 붓 비율로 그릴지 여부 */
	bool bUseWideBrush = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ink Slash", meta = (ClampMin = "0.05", ClampMax = "4.0"))
	float PlayRate = 1.f;
	UFUNCTION(BlueprintCallable, Category = "Ink Slash")
	void PlaySlash();

	bool HasBrush() const
	{
		return Material != nullptr;
	}

	bool IsBladeStrokeAlive() const
	{
		return !Guide.IsEmpty();
	}

	void PrepareBladeBrush(bool bAwake);
	TDelegate<bool(const FVector&, float, FHitResult&)> TraceGround;
	void BeginBladeStroke(const FVector& Edge, const FVector& Motion, const FVector& Radial, const FQuat& Rotation, float BladeLength,
		int32 Stage, bool bAwake, float CutOffset, bool bLastCutInSection);
	void AdvanceBladeStroke(
		float WorldDt, const FVector& Edge, const FVector& Radial, const FQuat& Rotation, bool bGuideThisFrame, float CutOffset);
	void AddAwakeContact(const FVector& HitPoint);
	void FinishBladeStroke();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UTGInkArcReference> InkArcReference;
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> ReferenceSwings;
	bool bDirectedReference = false;
	bool bPreviewAwakeTake = false;
	bool UsesReferenceArc() const;
	UPROPERTY(VisibleAnywhere, Category = "Ink Slash")
	TObjectPtr<UProceduralMeshComponent> Brush;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Material;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> OpeningMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> SwordWindMaterial;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> OpeningBrush;
	bool bOpeningCut = false;
	int32 WideCutStage = 1;
	bool bFinishingStroke = false;
	bool bReturnStroke = false;
	float OpeningAge = -1.f, OpeningLead = 0.f;
	FVector OpeningPivot, OpeningDirection, OpeningAcross;
	FVector ControlNear = FVector::ZeroVector, ControlFar = FVector::ZeroVector, StrokeEnd = FVector::ZeroVector;
	FVector WaveTravel = FVector::ZeroVector;
	FVector SeamAxis = FVector::RightVector, SeamAcross = FVector::UpVector;
	float SeamBack = 180.f, SeamFront = 300.f;

	struct FGroundPoint
	{
		FVector Center = FVector::ZeroVector, Normal = FVector::UpVector;
		float Strength = 0.f;
	};

	FGroundPoint GroundTrace[9];
	void LatchBrushArc(const FVector& Edge, const FVector& Radial);
	void LatchCutPlane(const FVector& Edge);
	void DrawAwakeSeam();
	FVector ReleaseCurve(float T) const;

	struct FInkContact
	{
		FVector Point;
		float Time;
	};

	TArray<FInkContact> StrokeContacts;
	void MaskInkAtContacts(const TArray<FVector>& Vertices, TArray<FLinearColor>& Colors) const;
	void AdvanceOpeningCut(float Dt, const FVector& Edge, const FVector& Radial, bool bCanEmit, float CutOffset);
	void DrawOpeningCut();
	float Elapsed = 0.f;

	struct FBladeKey
	{
		float U;
		FVector Center, Direction, Across;
		float Born, Pressure;
	};

	TArray<FBladeKey> Guide;
	float BrushScale = 1.f;
	float BladeRadius = 1.f, TravelDistance = 0.f, LastCutOffset = 0.f, UnloadAt = .074f;
	FVector LastRadial = FVector::ForwardVector;
	FQuat LastRotation = FQuat::Identity;
	FVector2D LastScreenTravel = FVector2D::ZeroVector;
	float TurnTime = -1.f, TurnDistance = 0.f;
	bool bReleased = false, bAwakeBrush = false;
	FBladeKey SampleGuide(float U) const;
	void DrawStroke(float Time);
};

#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Engine/DataAsset.h"
#include "TGInkArcReference.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

USTRUCT(BlueprintType)
struct FTGInkArcShape
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere)
	TArray<FVector> Points;
	UPROPERTY(EditAnywhere)
	TArray<int32> Triangles;
	UPROPERTY(EditAnywhere)
	TArray<FVector2D> UV;
	UPROPERTY(EditAnywhere)
	TArray<FLinearColor> Colors;
};

USTRUCT(BlueprintType)
struct FTGInkArcLayer
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere)
	int32 Shape = 0;
	UPROPERTY(EditAnywhere)
	int32 Sort = 0;
	UPROPERTY(EditAnywhere)
	int32 SpriteMode = 0;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UMaterialInterface> Material;
};

USTRUCT(BlueprintType)
struct FTGInkArcSample
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere)
	int32 Slot = 0;
	UPROPERTY(EditAnywhere)
	FVector Position = FVector::ZeroVector;
	UPROPERTY(EditAnywhere)
	FQuat Orientation = FQuat::Identity;
	UPROPERTY(EditAnywhere)
	FVector Size = FVector::OneVector;
	UPROPERTY(EditAnywhere)
	FLinearColor Tint = FLinearColor::White;
	UPROPERTY(EditAnywhere)
	FLinearColor Dynamic0 = FLinearColor::Black;
	UPROPERTY(EditAnywhere)
	FLinearColor Dynamic1 = FLinearColor::Black;
	UPROPERTY(EditAnywhere)
	FVector Velocity = FVector::ZeroVector;
	UPROPERTY(EditAnywhere)
	float RollDegrees = 0.f;
	UPROPERTY(EditAnywhere)
	float AtlasCell = 0.f;
};

USTRUCT(BlueprintType)
struct FTGInkArcFrame
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere)
	TArray<FTGInkArcSample> Samples;
};

UCLASS(BlueprintType)
class TGINKSLASH_API UTGInkArcTake : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere)
	TArray<FTGInkArcShape> Shapes;
	UPROPERTY(EditAnywhere)
	TArray<FTGInkArcLayer> Slots;
	UPROPERTY(EditAnywhere)
	TArray<FTGInkArcFrame> Frames;
	UPROPERTY(EditAnywhere)
	float FrameRate = 60.f;
};

UCLASS()
class TGINKSLASH_API UTGInkArcReference : public USceneComponent
{
	GENERATED_BODY()
public:
	bool LoadTake();
	void ShowFrame(float Age, bool bNormalInk);
	void ResetTake();

private:
	UPROPERTY()
	TObjectPtr<UTGInkArcTake> Take;
	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Parts;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
	TBitArray<> Active;
};

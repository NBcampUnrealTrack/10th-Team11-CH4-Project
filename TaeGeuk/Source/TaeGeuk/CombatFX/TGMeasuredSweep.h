#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;
struct FTGBasicInkStrokeField;

struct FTGBladePose
{
	FVector Root;
	FVector Tip;
	FQuat Rotation = FQuat::Identity;
};

struct FTGBladeImprint
{
	FTGBladePose Pose;
	double Born;
	float Life;
	float Distance;
	int32 Stroke;
	int32 Stage;
	bool bAwake;
};

// 단면 하나가 관측한 칼 자세 하나, 휘두름이 끝난 뒤에는 불투명도만 남음
class FTGMeasuredSweep
{
public:
	int32 Observe(
		const FTGBladePose& Pose, int32 Stage, bool bAwake, bool bWindow, float DeltaTime, FTGBasicInkStrokeField& Ink, bool bShed = true);
	void End();
	void Draw(UProceduralMeshComponent& Mesh, float DeltaTime, bool bDrawBody = true);
	void Reset(UProceduralMeshComponent& Mesh);

	FVector Step() const
	{
		return LastStep;
	}

	FVector Tangent() const
	{
		return LastDirection;
	}

private:
	TArray<FTGBladeImprint> Marks;
	FTGBladePose Previous{};
	FVector LastStep = FVector::ZeroVector;
	FVector LastDirection = FVector::ZeroVector;
	double Clock = 0.;
	double LastHot = -1.;
	int32 LastStage = INDEX_NONE;
	int32 Stroke = 0;
	float NextFracture = 0.f;
	int32 FractureIndex = 0;
	bool bPreviousWindow = false;
	bool bPainting = false;
};

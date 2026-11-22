#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

// 놓는 순간 경로를 잡아 둠, 조절점 · 퍼짐 · 나이는 월드 공간 값
struct FTGInkGesture
{
	FVector Knots[7];
	FVector Up = FVector::UpVector;
	FVector Out = FVector::ForwardVector;
	FVector Drift = FVector::ZeroVector;
	float Width = 1.f;
	float Life = .25f;
	float Age = 0.f;
	float Roll = 0.f;
	float Strength = 1.f;
	float Seed = 0.f;
	int32 Layer = 0;
	bool bAwake = false;
};

struct FTGBasicInkStrokeField
{
	void Ground(const FVector& From, const FVector& Mid, const FVector& To, const FVector& Normal, int32 Stage, bool bAwake);
	int32 Tear(const FVector& Point, const FVector& Tangent, const FVector& Radial, int32 Stage, bool bAwake, int32 Seed);
	void Contact(const FVector& Point, const FVector& Direction, const FVector& View, int32 Stage, bool bAwake);
	void Tick(UProceduralMeshComponent& Mesh, float DeltaSeconds);
	void Clear(UProceduralMeshComponent& Mesh);

private:
	TArray<FTGInkGesture> Gestures;
	void Add(const FTGInkGesture& Gesture);
};

#include "TGInkArcReference.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

bool UTGInkArcReference::LoadTake()
{
	Take = LoadObject<UTGInkArcTake>(nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/InkArc/DA_InkArc01.DA_InkArc01"));
	if (!Take || Take->Frames.IsEmpty() || Take->Slots.IsEmpty())
	{
		return false;
	}
	for (const FTGInkArcLayer& Layer : Take->Slots)
	{
		if (!Layer.Material || !Take->Shapes.IsValidIndex(Layer.Shape))
		{
			return false;
		}
	}
	for (const FTGInkArcLayer& Layer : Take->Slots)
	{
		const FTGInkArcShape& Shape = Take->Shapes[Layer.Shape];
		auto* Part = NewObject<UProceduralMeshComponent>(GetOwner());
		Part->SetupAttachment(this);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCastShadow(false);
		Part->SetTranslucentSortPriority(Layer.Sort);
		auto* MID = UMaterialInstanceDynamic::Create(Layer.Material, Part);
		Part->SetMaterial(0, MID);
		Part->CreateMeshSection_LinearColor(0, Shape.Points, Shape.Triangles, {}, Shape.UV, Shape.Colors, {}, false, false);
		Part->SetVisibility(false);
		Part->RegisterComponent();
		Part->PrecachePSOs();
		Parts.Add(Part);
		Materials.Add(MID);
	}
	Active.Init(false, Parts.Num());
	return true;
}

void UTGInkArcReference::ResetTake()
{
	for (TConstSetBitIterator<> It(Active); It; ++It)
	{
		Parts[It.GetIndex()]->SetVisibility(false);
	}
	Active.Init(false, Parts.Num());
}

void UTGInkArcReference::ShowFrame(float Age, bool bNormalInk)
{
	const int32 Frame = 1 + FMath::FloorToInt(Age * Take->FrameRate + .0001f);
	if (!Take->Frames.IsValidIndex(Frame))
	{
		ResetTake();
		return;
	}
	TBitArray<> Next(false, Parts.Num());
	const auto* PC = GetWorld()->GetFirstPlayerController();
	const auto* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
	for (const FTGInkArcSample& S : Take->Frames[Frame].Samples)
	{
		if (!Parts.IsValidIndex(S.Slot))
		{
			continue;
		}
		Next[S.Slot] = true;
		auto* Part = Parts[S.Slot].Get();
		const int32 Mode = Take->Slots[S.Slot].SpriteMode;
		Part->SetRelativeTransform(FTransform(S.Orientation, S.Position, S.Size));
		if (Mode && Camera)
		{
			const FVector Normal = (Camera->GetCameraLocation() - Part->GetComponentLocation()).GetSafeNormal();
			FVector Up = Camera->GetCameraRotation().RotateVector(FVector::UpVector);
			if (Mode == 2 && !S.Velocity.IsNearlyZero())
			{
				Up = GetComponentTransform().TransformVector(S.Velocity);
			}
			const FQuat Facing = FRotationMatrix::MakeFromZY(Normal, Up).ToQuat();
			Part->SetWorldRotation(FQuat(Normal, FMath::DegreesToRadians(S.RollDegrees)) * Facing);
		}
		auto* Mat = Materials[S.Slot].Get();
		FLinearColor Tint = S.Tint;
		if (bNormalInk)
		{
			// 원본의 청록 발광은 빼고 검은 번짐과 좁은 하이라이트만 남김
			const float Value = FMath::Min(3.4f, Tint.GetLuminance() * .52f);
			Tint = FLinearColor(Value, Value, Value, Mode ? Tint.A * .42f : Tint.A);
		}
		Mat->SetVectorParameterValue(TEXT("Tint"), Tint);
		Mat->SetVectorParameterValue(TEXT("Dynamic0"), S.Dynamic0);
		Mat->SetVectorParameterValue(TEXT("Dynamic1"), S.Dynamic1);
		Mat->SetScalarParameterValue(TEXT("Cell"), S.AtlasCell);
		Mat->SetScalarParameterValue(TEXT("Age"), Age);
		if (!Active[S.Slot])
		{
			Part->SetVisibility(true);
		}
	}
	for (TConstSetBitIterator<> It(Active); It; ++It)
	{
		if (!Next[It.GetIndex()])
		{
			Parts[It.GetIndex()]->SetVisibility(false);
		}
	}
	Active = MoveTemp(Next);
}

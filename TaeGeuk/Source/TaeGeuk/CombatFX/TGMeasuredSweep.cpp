#include "CombatFX/TGMeasuredSweep.h"
#include "ProceduralMeshComponent.h"
#include "CombatFX/TGBasicInkStroke.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

namespace
{
	float ImprintLife(int32 Stage, bool bAwake)
	{
		// 앞 타는 다음 되돌림 전에 걷히고 막타는 마른 가장자리를 더 길게 남김
		const float Seconds[] = {.285f, .303f, .345f, .269f, .405f};
		return Seconds[FMath::Clamp(Stage - 1, 0, 4)] * (bAwake ? 1.16f : 1.f);
	}

	// 안료는 기록된 자세의 반지름 방향으로 퍼지고, 지금 쥔 칼에는 늘림을 넣지 않음
	float BrushReach(float Length, int32 Stage, bool bAwake)
	{
		constexpr float Throw[] = {.58f, .68f, .82f, .53f, 1.28f};
		return Length * Throw[Stage - 1] * (bAwake ? 1.15f : 1.f);
	}

	FTGBladePose Between(const FTGBladePose& A, const FTGBladePose& B, float Blend)
	{
		if (Blend >= 1.f)
		{
			return B;
		}
		const FVector AxisA = A.Tip - A.Root, AxisB = B.Tip - B.Root;
		const FQuat Rotation = FQuat::Slerp(A.Rotation, B.Rotation, Blend).GetNormalized();
		const FVector Along = Rotation.RotateVector(A.Rotation.UnrotateVector(AxisA.GetSafeNormal()));
		const FVector Root = FMath::Lerp(A.Root, B.Root, Blend);
		return {Root, Root + Along * FMath::Lerp(AxisA.Size(), AxisB.Size(), double(Blend)), Rotation};
	}
}

void FTGMeasuredSweep::End()
{
	LastStage = INDEX_NONE;
	LastHot = -1.;
	bPainting = false;
	bPreviousWindow = false;
	LastDirection = FVector::ZeroVector;
	LastStep = FVector::ZeroVector;
}

int32 FTGMeasuredSweep::Observe(
	const FTGBladePose& Pose, int32 Stage, bool bAwake, bool bWindow, float Dt, FTGBasicInkStrokeField& Ink, bool bShed)
{
	int32 Chips = 0;
	const int32 Mode = Stage + (bAwake ? 10 : 0);
	if (LastStage != Mode)
	{
		End();
		Previous = Pose;
		LastStage = Mode;
		bPreviousWindow = bWindow;
		return 0;
	}
	const FVector Motion = Pose.Tip - Previous.Tip;
	const float Length = FVector::Distance(Pose.Tip, Pose.Root);
	const float Step = Motion.Size();
	const FVector Dir = Motion.GetSafeNormal();
	// 180도 베기는 코등이가 멈춰 있어도 칼끝이 칼 길이 두 배만큼 움직이므로
	// 최고 속도 표본을 버리지 않고 코등이에서 끊김을 찾음
	const float GuardStep = FVector::Distance(Pose.Root, Previous.Root);
	const bool bContinuous = GuardStep < FMath::Max(185.f, Length * 2.f) && Dt > 0.f && Dt < .12f;
	const bool bMoving = bContinuous && Step > FMath::Max(.6f, Dt * (bPainting ? 95.f : 215.f));
	LastStep = bWindow && bPreviousWindow && bMoving ? Motion : FVector::ZeroVector;
	const bool bReversed = bMoving && bPainting && FVector::DotProduct(Dir, LastDirection) < -.20;
	if (bPainting && (!bWindow || !bMoving || bReversed))
	{
		// 놓으면 꼬리부터 빠짐, 빠른 휘두름의 단면이 거의 같은 프레임에 한꺼번에 끊기지 않게 함
		if (!Marks.IsEmpty())
		{
			const float Total = FMath::Max(1.f, Marks.Last().Distance);
			for (int32 I = Marks.Num() - 1; I >= 0 && Marks[I].Stroke == Stroke; --I)
			{
				FTGBladeImprint& Mark = Marks[I];
				const float FromTail = FMath::SmoothStep(0.f, 1.f, Mark.Distance / Total);
				const float DryTime = FMath::Lerp(.093f, Stage == 5 ? .278f : .222f, FromTail) * (bAwake ? 1.10f : 1.f);
				Mark.Life = FMath::Min(Mark.Life, float(Clock - Mark.Born) + DryTime);
			}
		}
	}
	if (bWindow && bPreviousWindow && bMoving)
	{
		const float Life = ImprintLife(Stage, bAwake);
		if (!bPainting || bReversed || Marks.IsEmpty())
		{
			++Stroke;
			NextFracture = 22.f;
			FractureIndex = 0;
			Marks.Add({Previous, Clock - FMath::Min(Dt, .04f), Life, 0.f, Stroke, Stage, bAwake});
		}
		const float Run = Marks.Last().Distance + Step;
		// 찢긴 붓털 뭉치를 베기 안에 놓고 따로 날아가게 함
		// 자세는 칼끝 사이 직선이 아니라 실제로 도는 칼을 따라 보간함
		while (bShed && NextFracture <= Run)
		{
			const float T = FMath::Clamp((NextFracture - Marks.Last().Distance) / Step, 0.f, 1.f);
			const FTGBladePose At = Between(Previous, Pose, T);
			const FTGBladePose Before = Between(Previous, Pose, FMath::Max(0.f, T - .025f));
			FVector LocalMotion = (At.Tip - Before.Tip).GetSafeNormal();
			if (LocalMotion.IsNearlyZero())
			{
				LocalMotion = Dir;
			}
			FRandomStream R(Stroke * 6271 + FractureIndex * 743 + Stage * 929);
			const float BladeLength = FVector::Distance(At.Tip, At.Root);
			const FVector Radial = (At.Tip - At.Root).GetSafeNormal();
			const float Load = FMath::SmoothStep(12.f, 105.f, NextFracture);
			const FVector Origin = FMath::Lerp(At.Root, At.Tip, R.FRandRange(.70f, .99f)) +
				Radial * (BrushReach(BladeLength, Stage, bAwake) * Load * R.FRandRange(.14f, .61f));
			Chips += Ink.Tear(Origin, LocalMotion, Radial, Stage, bAwake, R.GetCurrentSeed());
			++FractureIndex;
			NextFracture += R.FRandRange(48.f, 78.f) * (Stage == 5 ? .83f : 1.f);
		}
		Marks.Add({Pose, Clock, Life, Run, Stroke, Stage, bAwake});
		bPainting = true;
		LastHot = Clock;
	}
	else
	{
		bPainting = false;
	}
	if (bMoving)
	{
		LastDirection = Dir;
	}
	bPreviousWindow = bWindow;
	Previous = Pose;
	return Chips;
}

void FTGMeasuredSweep::Reset(UProceduralMeshComponent& Mesh)
{
	End();
	Marks.Reset();
	if (Mesh.GetNumSections())
	{
		Mesh.ClearAllMeshSections();
	}
	Mesh.SetRenderCustomDepth(false);
}

void FTGMeasuredSweep::Draw(UProceduralMeshComponent& Mesh, float Dt, bool bDrawBody)
{
	Marks.RemoveAll([this](const FTGBladeImprint& M) { return Clock - M.Born >= M.Life; });
	TArray<FVector> Positions;
	TArray<int32> Faces;
	TArray<FVector2D> UV, AgeTravel;
	TArray<FLinearColor> Color;
	bool bStencil = !Marks.IsEmpty() && Marks.Last().bAwake;
	for (int32 First = 0; bDrawBody && First < Marks.Num();)
	{
		int32 Last = First;
		while (Last + 1 < Marks.Num() && Marks[Last + 1].Stroke == Marks[First].Stroke)
		{
			++Last;
		}
		if (First == Last)
		{
			First = Last + 1;
			continue;
		}
		const FTGBladeImprint& Head = Marks[Last];
		const float Reach = Head.Distance - Marks[First].Distance;
		const float Widths[] = {.83f, .89f, .95f, .80f, .98f};
		const float Span = FMath::Min(.99f, Widths[Head.Stage - 1] * (Head.bAwake ? 1.045f : 1.f));
		bStencil |= Head.bAwake;
		const int32 Base = Positions.Num();
		auto Row = [&](const FTGBladePose& Pose, float Along, double Born, float RowLife, const FVector& Direction, float Speed)
		{
			const float Seconds = float(Clock - Born);
			const float Age = FMath::Clamp(Seconds / RowLife, 0.f, 1.f);
			const float U = FMath::Clamp((Along - Marks[First].Distance) / FMath::Max(.01f, Reach), 0.f, 1.f);
			const float Pressure = FMath::Lerp(.24f, 1.f, FMath::SmoothStep(0.f, .28f, U)) * (1.f - .31f * Age);
			// 앞 가장자리는 칼에 붙여 두고 지난 바깥 테두리는 한 점으로 좁아짐
			const FVector Inside = FMath::Lerp(Pose.Tip, Pose.Root, Span * Pressure);
			// 젖은 앞면은 칼에 그대로 붙고, 안료가 떨어지면서 안쪽 · 바깥쪽 윤곽이 월드 공간에서 따로 물러남
			const float Release = FMath::SmoothStep(.085f, .72f, Age);
			const float Grain = Along * .027f + Head.Stage * 5.31f;
			const FVector Radial = (Pose.Tip - Pose.Root).GetSafeNormal();
			const FVector Normal = FVector::VectorPlaneProject(Pose.Rotation.GetForwardVector(), Radial).GetSafeNormal();
			const float OuterLift = FMath::PerlinNoise1D(Grain) * 22.f;
			const float InnerLift = FMath::PerlinNoise1D(Grain * 1.39f + 4.12f) * 19.f;
			const FVector Inner = Inside + Radial * (InnerLift * Release);
			const float LoadSpeed = FMath::SmoothStep(350.f, 2300.f, Speed);
			const float Lag = FMath::SmoothStep(0.f, .049f, Seconds);
			const float Load = FMath::SmoothStep(12.f, 105.f, Along);
			const float Brush = BrushReach(FVector::Distance(Pose.Tip, Pose.Root), Head.Stage, Head.bAwake);
			const float Lift = Brush * Lag * Load * (1.f - .32f * Age) * (.88f + .12f * LoadSpeed);
			const float Slip = Lag * Load * LoadSpeed;
			const FVector Outer = Pose.Tip + Radial * (Lift + OuterLift * Release) + Normal * (3.f * FMath::Sin(Grain) * Release) +
				Direction * (Brush * .14f * Slip);
			// 가는 바깥 실이 칼끝이 지나간 방향으로 떨어져 나감, 두 가장자리는 지금 칼과 멈춘 되돌림 근처에서 만남
			const float Uncurl = Slip * FMath::SmoothStep(.012f, .10f, Seconds);
			const float Seam = .77f + .045f * FMath::PerlinNoise1D(Grain * .42f);
			const FVector Split = FMath::Lerp(Outer, FMath::Lerp(Inner, Outer, Seam), Uncurl) + Direction * (Brush * .15f * Uncurl) +
				Normal * (Brush * .026f * Uncurl);
			const float HalfWidth = (2.1f + 3.6f * LoadSpeed) * (Head.bAwake ? 1.2f : 1.f) * Uncurl;
			const int32 Start = Positions.Num();
			Positions.Append({Inner, Outer, Split - Radial * HalfWidth, Split + Radial * HalfWidth});
			for (int32 Edge = 0; Edge < 4; ++Edge)
			{
				UV.Add({U, float(Edge)});
				AgeTravel.Add({Age, Along * .009f});
				Color.Add(FLinearColor(
					Head.bAwake ? 1.f : 0.f, Head.Stage / 5.f, FMath::Clamp(Seconds, 0.f, 1.f), FMath::Clamp(Reach / 25.f, 0.f, 1.f)));
			}
			if (Start > Base)
			{
				Faces.Append({Start - 4, Start - 3, Start + 1, Start - 4, Start + 1, Start});
				Faces.Append({Start - 2, Start - 1, Start + 3, Start - 2, Start + 3, Start + 2});
			}
		};
		for (int32 I = First + 1; I <= Last; ++I)
		{
			const FTGBladeImprint& A = Marks[I - 1];
			const FTGBladeImprint& B = Marks[I];
			const float Distance = B.Distance - A.Distance;
			const float Speed = Distance / FMath::Max(.001f, float(B.Born - A.Born));
			const int32 Steps = FMath::Clamp(FMath::CeilToInt(Distance / 7.f), 1, 30);
			FTGBladePose Before = A.Pose;
			for (int32 J = 1; J <= Steps; ++J)
			{
				const float T = float(J) / Steps;
				const FTGBladePose At = Between(A.Pose, B.Pose, T);
				const FVector Direction = (At.Tip - Before.Tip).GetSafeNormal();
				if (I == First + 1 && J == 1)
				{
					Row(A.Pose, A.Distance, A.Born, A.Life, Direction, Speed);
				}
				Row(At, FMath::Lerp(A.Distance, B.Distance, T), FMath::Lerp(A.Born, B.Born, double(T)), FMath::Lerp(A.Life, B.Life, T),
					Direction, Speed);
				Before = At;
			}
		}
		if (bPainting && Last == Marks.Num() - 1 && Head.Born == Clock && FParse::Param(FCommandLine::Get(), TEXT("BAAudit")))
		{
			const FVector Front = Positions[Positions.Num() - 3], Inner = Positions[Positions.Num() - 4];
			const float Error = FVector::Distance(Front, Previous.Tip);
			const float Align = FVector::DotProduct((Front - Inner).GetSafeNormal(), (Previous.Tip - Previous.Root).GetSafeNormal());
			UE_LOG(LogTemp, Display, TEXT("BA8_EDGE stage=%d tip_cm=%.4f axis=%.5f span=%.1f run=%.1f"), Head.Stage, Error, Align,
				FVector::Distance(Inner, Front), Reach);
		}
		First = Last + 1;
	}
	if (Faces.Num())
	{
		Mesh.CreateMeshSection_LinearColor(0, Positions, Faces, {}, UV, AgeTravel, {}, {}, Color, {}, false);
	}
	else if (Mesh.GetNumSections())
	{
		Mesh.ClearAllMeshSections();
	}
	// 가는 칼날 선은 늦은 반투명 패스에서 그려 빠르게 움직일 때 옛 자세의 색이 실제 칼 위에 남지 않게 함
	Positions.Reset();
	Faces.Reset();
	UV.Reset();
	Color.Reset();
	const APlayerController* PC = Mesh.GetWorld() ? Mesh.GetWorld()->GetFirstPlayerController() : nullptr;
	const APlayerCameraManager* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
	if (Camera && LastStage != INDEX_NONE && Clock - LastHot < .038 && LastHot >= 0.)
	{
		const FVector Along = (Previous.Tip - Previous.Root).GetSafeNormal();
		const FVector ToCamera = (Camera->GetCameraLocation() - Previous.Tip).GetSafeNormal();
		const FVector Across = FVector::CrossProduct(Along, ToCamera).GetSafeNormal();
		const float Glow = 1.f - FMath::SmoothStep(0.f, .038f, float(Clock - LastHot));
		const bool bAwake = LastStage > 10;
		const float Weight = (LastStage % 10) / 5.f;
		const FVector Lift = ToCamera * .85f;
		for (int32 I = 0; I < 9; ++I)
		{
			const float U = I / 8.f;
			const FVector Blade = FMath::Lerp(Previous.Root, Previous.Tip, .17f + .83f * U) + Lift;
			const float Thickness = (1.7f + 1.6f * Weight + .8f * bAwake) * (.12f + .88f * FMath::Sin(PI * FMath::Pow(U, .78f)));
			const int32 Base = Positions.Num();
			Positions.Add(Blade - Across * Thickness);
			Positions.Add(Blade + Across * Thickness);
			UV.Add({U, 0.f});
			UV.Add({U, 1.f});
			const FLinearColor Tint(bAwake ? 1.f : 0.f, 0.f, Glow, 1.f);
			Color.Add(Tint);
			Color.Add(Tint);
			if (I)
			{
				Faces.Append({Base - 2, Base - 1, Base + 1, Base - 2, Base + 1, Base});
			}
		}
		// 젖은 앞면을 마지막 몇 자세에 걸쳐 이어 그려 베는 면이 카메라와 거의 나란해도 실제 무기 뒤로 사라지게 함
		if (bDrawBody && bPainting && Marks.Num() >= 2 && Marks.Last().Stroke == Marks[Marks.Num() - 2].Stroke)
		{
			int32 First = Marks.Num() - 2;
			while (First > 0 && Marks[First - 1].Stroke == Stroke && Clock - Marks[First - 1].Born <= .023)
			{
				--First;
			}
			const float Start = Marks[First].Distance, Range = FMath::Max(1.f, Marks.Last().Distance - Start);
			const int32 StartVertex = Positions.Num();
			for (int32 I = First; I < Marks.Num() - 1; ++I)
			{
				const FTGBladeImprint& A = Marks[I];
				const FTGBladeImprint& B = Marks[I + 1];
				const int32 Steps = FMath::Clamp(FMath::CeilToInt((B.Distance - A.Distance) / 8.f), 1, 20);
				for (int32 J = (I == First ? 0 : 1); J <= Steps; ++J)
				{
					const float T = float(J) / Steps, U = (FMath::Lerp(A.Distance, B.Distance, T) - Start) / Range;
					const FTGBladePose Pose = Between(A.Pose, B.Pose, T);
					const float Width = (.22f + .32f * Weight) * FMath::SmoothStep(0.f, .55f, U);
					const int32 Base = Positions.Num();
					Positions.Add(FMath::Lerp(Pose.Tip, Pose.Root, Width) + Lift);
					Positions.Add(Pose.Tip + Lift);
					UV.Add({U, 0.f});
					UV.Add({U, 1.f});
					const FLinearColor Tint(bAwake ? 1.f : 0.f, 1.f, Glow, 1.f);
					Color.Add(Tint);
					Color.Add(Tint);
					if (Base > StartVertex)
					{
						Faces.Append({Base - 2, Base - 1, Base + 1, Base - 2, Base + 1, Base});
					}
				}
			}
		}
	}
	if (Faces.Num())
	{
		Mesh.CreateMeshSection_LinearColor(1, Positions, Faces, {}, UV, Color, {}, false);
	}
	else if (Mesh.GetNumSections() > 1)
	{
		Mesh.ClearMeshSection(1);
	}
	Mesh.SetRenderCustomDepth(bStencil);
	Clock += Dt;
}

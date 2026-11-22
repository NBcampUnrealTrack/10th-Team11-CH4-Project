#include "CombatFX/TGBasicInkStroke.h"
#include "ProceduralMeshComponent.h"

namespace
{
	FVector CurveAt(const FTGInkGesture& Stroke, float U)
	{
		const int32 Offset = U < .5f ? 0 : 3;
		const float T = FMath::Clamp(U * 2.f - Offset / 3, 0.f, 1.f);
		const float V = 1.f - T;
		const FVector* P = &Stroke.Knots[Offset];
		return P[0] * (V * V * V) + P[1] * (3.f * V * V * T) + P[2] * (3.f * V * T * T) + P[3] * (T * T * T);
	}

	// 2차 곡선을 3차 곡선 둘로 나눠 써서 이음매의 접선을 맞춤
	void SimpleCurve(FTGInkGesture& G, const FVector& A, const FVector& B, const FVector& C)
	{
		const FVector AB = (A + B) * .5, BC = (B + C) * .5, Mid = (AB + BC) * .5;
		G.Knots[0] = A;
		G.Knots[1] = FMath::Lerp(A, AB, 2. / 3.);
		G.Knots[2] = FMath::Lerp(Mid, AB, 2. / 3.);
		G.Knots[3] = Mid;
		G.Knots[4] = FMath::Lerp(Mid, BC, 2. / 3.);
		G.Knots[5] = FMath::Lerp(C, BC, 2. / 3.);
		G.Knots[6] = C;
	}
}

void FTGBasicInkStrokeField::Add(const FTGInkGesture& G)
{
	if (Gestures.Num() >= 96)
	{
		Gestures.RemoveAt(0, 1, EAllowShrinking::No);
	}
	Gestures.Add(G);
}

void FTGBasicInkStrokeField::Ground(const FVector& A, const FVector& M, const FVector& B, const FVector& Normal, int32 Stage, bool bAwake)
{
	FTGInkGesture G;
	G.Layer = 3;
	G.bAwake = bAwake;
	G.Width = (Stage == 5 ? 64.f : (Stage == 3 ? 48.f : 23.f)) * (bAwake ? 1.19f : 1.f);
	G.Life = Stage == 5 ? .73f : .42f;
	G.Out = Normal;
	G.Up = FVector::CrossProduct(Normal, (B - A).GetSafeNormal()).GetSafeNormal();
	G.Strength = Stage >= 3 ? .89f : .62f;
	G.Seed = FMath::Frac(.37f * Stage);
	// 표본 가운데 점을 보간하고 보이는 붓은 맞는 표면 위에 둠
	SimpleCurve(G, A, 2. * M - (A + B) * .5, B);
	Add(G);
}

int32 FTGBasicInkStrokeField::Tear(
	const FVector& Point, const FVector& Tangent, const FVector& Radial, int32 Stage, bool bAwake, int32 Seed)
{
	FRandomStream R(Seed);
	const FVector Fan = FVector::VectorPlaneProject(Radial, Tangent).GetSafeNormal();
	if (Fan.IsNearlyZero())
	{
		return 0;
	}
	const FVector Normal = FVector::CrossProduct(Tangent, Fan);
	const float Scale = (bAwake ? 1.23f : 1.12f) * (Stage == 5 ? 1.31f : 1.f);
	const int32 Count = R.RandRange(2, 4);
	const float Side = R.FRand() > .28f ? 1.f : -1.f;
	for (int32 I = 0; I < Count; ++I)
	{
		const float Size = (I == 0 ? 1.f : R.FRandRange(.27f, .58f)) * Scale;
		const FVector Origin = Point + Fan * (Side * I * R.FRandRange(2.f, 5.f));
		const FVector Flow = (Tangent * .85f + Fan * Side * R.FRandRange(.09f, .55f)).GetSafeNormal();
		const float Length = R.FRandRange(11.f, 29.f) * Size;
		FTGInkGesture G;
		G.Layer = 4;
		G.bAwake = bAwake;
		G.Seed = R.FRand();
		G.Up = Fan;
		G.Out = Normal;
		G.Age = -R.FRandRange(.098f, .143f) * (bAwake ? 1.13f : 1.f);
		G.Life = R.FRandRange(.15f, .29f) + (Stage == 5 ? .065f : 0.f);
		G.Width = R.FRandRange(2.8f, 6.5f) * Size;
		G.Roll = R.FRandRange(-.42f, .42f);
		G.Drift = Flow * R.FRandRange(11.f, 48.f) + Fan * Side * R.FRandRange(7.f, 28.f) + Normal * R.FRandRange(-12.f, 12.f);
		SimpleCurve(G, Origin - Flow * Length * .76f, Origin + Fan * Side * Length * .17f, Origin + Flow * Length * .24f);
		Add(G);
	}
	return Count;
}

void FTGBasicInkStrokeField::Contact(const FVector& Point, const FVector& Direction, const FVector& View, int32 Stage, bool bAwake)
{
	FVector Axis = FVector::VectorPlaneProject(Direction, View).GetSafeNormal();
	if (Axis.IsNearlyZero())
	{
		Axis = FVector::CrossProduct(View, FVector::UpVector).GetSafeNormal();
	}
	const FVector Cross = FVector::CrossProduct(View, Axis).GetSafeNormal();
	const float Scale = (Stage == 5 ? 1.66f : (Stage >= 3 ? 1.23f : .94f)) * (bAwake ? 1.12f : 1.f);
	FTGInkGesture Stamp;
	Stamp.Layer = 5;
	Stamp.Up = Cross;
	Stamp.Out = View;
	SimpleCurve(Stamp, Point, Point + Axis * 3.f, Point + Axis * 6.f);
	Stamp.Width = (Stage == 5 ? 29.f : 25.f) * Scale;
	Stamp.Life = Stage == 5 ? .174f : .132f;
	Stamp.bAwake = bAwake;
	Stamp.Seed = FMath::Frac(.381966f * Stage);
	Add(Stamp);
	FTGInkGesture PointLight = Stamp;
	PointLight.Layer = 6;
	PointLight.Width = 24.f * Scale;
	PointLight.Life = .077f;
	Add(PointLight);

	// 빠져나가는 획 하나가 접촉점에서 자란 뒤 끝 쪽으로 빠짐
	FTGInkGesture Exit;
	Exit.Layer = 7;
	Exit.Up = Cross;
	Exit.Out = View;
	Exit.Seed = Stamp.Seed;
	Exit.bAwake = bAwake;
	Exit.Width = (Stage == 5 ? 4.5f : 3.5f) * Scale * (bAwake ? .82f : 1.f);
	Exit.Life = bAwake ? (Stage == 5 ? .18f : .115f) : (Stage == 5 ? .10f : .083f);
	const float Reach = (Stage == 5 ? 47.f : 35.f) * Scale * (bAwake ? 1.45f : 1.f);
	SimpleCurve(Exit, Point - Axis * Reach * .24f - View * 3.f, Point + Axis * Reach * .42f - View * 3.f,
		Point + Axis * Reach + Cross * Reach * .055f - View * 3.f);
	Add(Exit);
	FRandomStream R(9011 * Stage + (bAwake ? 61 : 1));
	const int32 Count = Stage == 5 ? 7 : 4;
	for (int32 I = 0; I < Count; ++I)
	{
		FTGInkGesture G;
		const bool bBackwash = I == Count - 1;
		const float Lateral = R.FRandRange(-.72f, .82f);
		const FVector Flow = ((bBackwash ? -Axis : Axis) + Cross * Lateral).GetSafeNormal();
		const float Size = R.FRandRange(.54f, 1.19f) * Scale;
		const FVector Origin = Point + Flow * R.FRandRange(6.f, 22.f) * Scale;
		G.Layer = 4;
		G.Up = Cross;
		G.Out = View;
		G.bAwake = bAwake;
		G.Seed = R.FRand();
		G.Width = R.FRandRange(2.9f, 6.9f) * Size;
		G.Life = R.FRandRange(.17f, .31f);
		G.Age = -R.FRandRange(.028f, .059f);
		G.Roll = R.FRandRange(-.33f, .33f);
		G.Drift = Flow * (R.FRandRange(37.f, 126.f) * Scale);
		SimpleCurve(G, Origin, Origin + Flow * 14.f * Size + Cross * Lateral * 8.f, Origin + Flow * R.FRandRange(15.f, 31.f) * Size);
		Add(G);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("BAAudit")))
	{
		UE_LOG(LogTemp, Display, TEXT("BA9_CONTACT stage=%d awake=%d"), Stage, int32(bAwake));
	}
}

void FTGBasicInkStrokeField::Clear(UProceduralMeshComponent& Mesh)
{
	Gestures.Reset();
	if (Mesh.GetNumSections())
	{
		Mesh.ClearAllMeshSections();
	}
	Mesh.SetRenderCustomDepth(false);
}

void FTGBasicInkStrokeField::Tick(UProceduralMeshComponent& Mesh, float Dt)
{
	for (FTGInkGesture& G : Gestures)
	{
		G.Age += Dt;
	}
	Gestures.RemoveAll([](const FTGInkGesture& G) { return G.Age >= G.Life; });
	if (Gestures.IsEmpty())
	{
		if (Mesh.GetNumSections())
		{
			Clear(Mesh);
		}
		return;
	}
	TArray<FVector> Verts;
	TArray<int32> Tri;
	TArray<FVector2D> Tex, Meta;
	TArray<FLinearColor> Colors;
	constexpr int32 MaxSteps = 36, Rows = 4;
	int32 MaxVerts = 0;
	for (const FTGInkGesture& G : Gestures)
	{
		if (G.Age > 0.f)
		{
			MaxVerts += (G.Layer == 5 || G.Layer == 6) ? 4 : ((G.Layer == 4 ? 5 : MaxSteps) + 1) * Rows;
		}
	}
	Verts.Reserve(MaxVerts);
	Tex.Reserve(MaxVerts);
	Meta.Reserve(MaxVerts);
	Colors.Reserve(MaxVerts);
	Tri.Reserve(MaxVerts * 5);
	bool bAwake = false;
	for (const FTGInkGesture& G : Gestures)
	{
		if (G.Age <= 0.f)
		{
			continue;
		}
		bAwake |= G.bAwake;
		const float Age = FMath::Clamp(G.Age / G.Life, 0.f, 1.f);
		// 찍는 범위는 실제 접촉점에서 멀어지며 커지고 젖은 윤곽은 머티리얼에서 깎여 나감
		if (G.Layer == 5 || G.Layer == 6)
		{
			const float Reach = 1.f - FMath::Pow(1.f - FMath::Clamp(Age / .31f, 0.f, 1.f), 2.7f);
			const FVector Axis = (G.Knots[1] - G.Knots[0]).GetSafeNormal();
			const FVector Start = G.Knots[0] - Axis * G.Width * (.47f + .20f * Reach);
			const FVector End = G.Knots[0] + Axis * G.Width * (1.63f + 1.53f * Reach);
			const FVector Wing = G.Up * G.Width * (.48f + .48f * Reach);
			const int32 Base = Verts.Num();
			Verts.Append({Start - Wing, Start + Wing, End - Wing, End + Wing});
			Tex.Append({{0.f, 0.f}, {0.f, 1.f}, {1.f, 0.f}, {1.f, 1.f}});
			for (int32 I = 0; I < 4; ++I)
			{
				Meta.Add({Age, float(G.Layer)});
				Colors.Add(FLinearColor(G.bAwake ? 1.f : 0.f, G.Seed, G.Strength, 1.f));
			}
			Tri.Append({Base, Base + 1, Base + 3, Base, Base + 3, Base + 2});
			continue;
		}
		const bool bGround = G.Layer == 3;
		const bool bSpeck = G.Layer == 4;
		const int32 Steps = bSpeck ? 5 : MaxSteps;
		const float Rise = G.Layer == 7 ? .29f : (bGround ? .57f : .53f);
		const float Head = bSpeck ? 1.f : 1.f - FMath::Pow(1.f - FMath::Min(1.f, Age / Rise), 2.4f);
		const float Tail = bSpeck ? 0.f : (bGround ? .36f : .91f) * FMath::SmoothStep(.21f, 1.f, Age);
		const int32 Base = Verts.Num();
		for (int32 I = 0; I <= Steps; ++I)
		{
			const float U = float(I) / Steps, S = FMath::Lerp(Tail, Head, U);
			const FVector Tangent = (CurveAt(G, FMath::Min(1.f, S + .005f)) - CurveAt(G, FMath::Max(0.f, S - .005f))).GetSafeNormal();
			FVector Across = FVector::VectorPlaneProject(G.Up, Tangent).GetSafeNormal();
			if (Across.IsNearlyZero())
			{
				Across = FVector::CrossProduct(Tangent, G.Out).GetSafeNormal();
			}
			const float Arch = FMath::Sin(PI * S);
			Across = FQuat(Tangent, G.Roll * (S - .29f) + G.Roll * .36f * Arch).RotateVector(Across);
			const FVector Normal = FVector::CrossProduct(Tangent, Across).GetSafeNormal();
			const float Pulse = FMath::Pow(FMath::Max(0.f, FMath::Sin(PI * U)), .68f);
			const float Width = G.Width * (.075f + .925f * Pulse) * (.82f + .18f * Arch) * (1.f - .41f * Age);
			const FVector Center = bSpeck
				? CurveAt(G, S) + G.Drift * (1.f - FMath::Exp(-2.4f * Age)) - FVector::UpVector * (15.f * Age * Age)
				: CurveAt(G, S) + G.Drift * (Age * Age) * (.39f + .61f * S);
			for (int32 J = 0; J < Rows; ++J)
			{
				const float Y = float(J) / (Rows - 1), L = 2.f * Y - 1.f;
				const double Fold = bGround ? 0. : (1. - L * L) * Width * .27 * (.4 + Arch) * FMath::Sin(PI * (S + .19f));
				Verts.Add(Center + Across * (Width * L) + Normal * Fold);
				Tex.Add(FVector2D(U, Y));
				Meta.Add(FVector2D(Age, G.Layer));
				Colors.Add(FLinearColor(G.bAwake ? 1.f : 0.f, G.Seed, G.Strength, 1.f));
				if (I && J)
				{
					const int32 N = Base + Rows * I + J;
					Tri.Append({N - Rows - 1, N - Rows, N, N - Rows - 1, N, N - 1});
				}
			}
		}
	}
	if (Tri.IsEmpty())
	{
		Mesh.ClearAllMeshSections();
		return;
	}
	Mesh.CreateMeshSection_LinearColor(0, Verts, Tri, {}, Tex, Meta, {}, {}, Colors, {}, false);
	Mesh.SetRenderCustomDepth(bAwake);
}

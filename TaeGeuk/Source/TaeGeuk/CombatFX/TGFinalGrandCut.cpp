#include "CombatFX/TGFinalAttackFX.h"
#include "CombatFX/TGFinalInkMesh.h"
#include "Camera/CameraActor.h"

namespace
{
	float Ramp(float Begin, float End, float Value)
	{
		return FMath::SmoothStep(Begin, End, Value);
	}

	template <typename Edge>
	void Brush(FinalFX::FMesh& Mesh, int32 Segments, float Born, float Role, Edge EdgeAt)
	{
		FVector Lower, Upper;
		EdgeAt(0.f, Lower, Upper);
		for (int32 Index = 1; Index <= Segments; ++Index)
		{
			const float U = float(Index) / Segments;
			FVector NextLower, NextUpper;
			EdgeAt(U, NextLower, NextUpper);
			Mesh.Quad(Lower, NextLower, NextUpper, Upper, Born, Role, float(Index - 1) / Segments, U);
			Lower = NextLower;
			Upper = NextUpper;
		}
	}
}

void UTGFinalAttackFX::BuildGrandCut(FinalFX::FMesh& Mesh) const
{
	const float Flight = Age - ReleaseAge, Born = VisualTime - .02f;
	const float Travel = LastTravel;
	const FVector Up = FVector::UpVector;
	const FVector ToEye = (Camera->GetActorLocation() - WaveTip).GetSafeNormal();
	const FVector Normal = FVector::CrossProduct(Forward, ToEye).GetSafeNormal();
	const FVector Vertical = Normal.Z < 0 ? -Normal : Normal;
	const float FadeOut = 1.f - Ramp(.66f, .88f, Flight);
	const float Width = FadeOut * (.13f + .87f * Ramp(0, 160, Travel));

	if (SweptStrokeMaterial)
	{
		BuildSweptStroke(Mesh, Flight);
	}
	else if (BrushCutMaterial)
	{
		BuildBrushCut(Mesh, Flight);
	}
	else if (Width > 0)
	{
		// 칼끝에서 베는 날이 열리고, 뒤쪽 두 모서리는 날이 쓸고 간 평면 위에 머묾
		Brush(Mesh, 100, Born, 16.25f,
			[&](float U, FVector& Lo, FVector& Hi)
			{
				const float A = 2 * U - 1, Envelope = FMath::Pow(FMath::Max(0.f, FMath::Sin(PI * U)), .65f);
				const float Grain = 1.f + .06f * FMath::Sin(37 * U) + .035f * FMath::Sin(91 * U);
				const FVector Edge = WavePoint(Travel, A);
				const FVector Bevel = (Up * .78f + Forward * .62f) * Width * Envelope * Grain;
				const float WetMass = .48f + .52f * FMath::Sin(PI * U);
				Lo = Edge - Bevel * (33 * WetMass);
				Hi = Edge + Bevel * (26 * WetMass);
			});

		// 그 날에 붙은 긴 먹 칼자국 하나가 꼬리 쪽에서 떨어져 나감
		const float Length = FMath::Min(Travel, 935.f) * (.98f - .39f * Ramp(.50f, .86f, Flight));
		auto Spine = [&](float U)
		{
			const float D = Travel - Length * (1 - U);
			const float Bow = FMath::Sin(PI * U) * Width;
			return WavePoint(D, 0.f) + Up * (11.f * Bow) + Right * (13.f * Bow);
		};
		auto Nib = [&](float U) { return FMath::Pow(FMath::Max(0.f, FMath::Sin(PI * U)), .63f) * (.57f + .80f * U) * Width; };
		if (LayeredCutMaterial)
		{
			// 압력 면은 베는 평면에서 떼어 내되, 닿는 선 자체는 WavePoint 위에 둠
			Brush(Mesh, 104, Born, 22.25f,
				[&](float U, FVector& Lo, FVector& Hi)
				{
					const float Load = Width * FMath::Pow(FMath::Max(0.f, FMath::Sin(PI * U)), .8f);
					const FVector Edge = WavePoint(Travel, 2 * U - 1);
					Hi = Edge + (Forward * 16.f + Up * 13.f) * Load;
					Lo = Hi - (Forward * 31.f + Up * (10.f + 5.f * FMath::Sin(9.f * U))) * Load;
				});
			// 긁힌 가는 먹줄이 젖은 어깨에서 벗겨졌다가 같은 점으로 다시 모임
			for (int32 K = 0; K < 5; ++K)
			{
				const float Start = .025f + .059f * K, End = .74f + .047f * K;
				const float Side = K % 2 == 0 ? 1.f : -1.f;
				Brush(Mesh, 58, Born, 23.25f,
					[&](float T, FVector& Lo, FVector& Hi)
					{
						const float U = FMath::Lerp(Start, End, T), Peel = FMath::Sin(PI * T);
						const float Travelled = Travel - Length * (1 - U);
						const float Across = Side * (.06f + .048f * K) * Peel;
						const FVector P = WavePoint(Travelled, Across) + Up * (Peel * (7.f + K * 3.f)) +
							Vertical * (Side * Nib(U) * (25.f + K * 5.f) + Width * Peel * FMath::Sin(T * 12.f + K) * 3.f);
						const FVector Thick = Vertical * (Peel * Width * (2.1f + K * .70f));
						Lo = P - Thick;
						Hi = P + Thick;
					});
			}
		}
		Brush(Mesh, 112, Born, 17.25f,
			[&](float U, FVector& Lo, FVector& Hi)
			{
				const FVector Center = Spine(U);
				const float W = Nib(U);
				Lo = Center - Vertical * (W * (74 + 9 * FMath::Sin(11 * U)));
				Hi = Center + Vertical * (W * (49 + 7 * FMath::Sin(14 * U)));
			});

		// 마른 붓 섬유가 제각각 길이로 떨어져 나가고, 모두 같은 움직이는 날에 쓸려 감
		for (int32 K = 0; K < 15; ++K)
		{
			const float Seed = FMath::Frac((K + .4f) * .618034f);
			const float U0 = .12f + .64f * Seed, U1 = U0 + .065f + .105f * FMath::Frac(K * .41421f + .17f);
			const float Sign = (K % 3 == 0) ? -1.f : 1.f;
			Brush(Mesh, 22, Born, 18.25f,
				[&](float T, FVector& Lo, FVector& Hi)
				{
					const float U = FMath::Lerp(U0, U1, T);
					const float S = FMath::Sin(PI * T);
					const FVector Center = Spine(U) + Vertical * (Sign * Nib(U) * (18.f + Seed * 29.f + T * 6.f)) +
						Right * (Sign * Width * T * (8.f + Seed * 9.f));
					const float W = FMath::Max(0.f, S) * (1.3f + Seed * 2.8f) * Width;
					Lo = Center - Vertical * W;
					Hi = Center + Vertical * W;
				});
		}
	}

	// 움직이는 전선 뒤로 좁게 끊긴 바닥 갈라짐과 눈 알갱이가 하나씩 튀어 오름
	for (int32 I = 1; I < GroundPass.Num(); ++I)
	{
		const auto& A = GroundPass[I - 1];
		const auto& B = GroundPass[I];
		const float Since = Age - B.ReachedAt;
		if (!A.bValid || !B.bValid || B.ReachedAt < 0 || Since > .50f)
		{
			continue;
		}
		const float Fade = 1 - Ramp(.13f, .50f, Since);
		const float U0 = (I - 1.f) / (GroundPass.Num() - 1), U1 = float(I) / (GroundPass.Num() - 1);
		const FVector W0 = Right * (4 + 4 * FMath::Sin(2.1f * I)) * Fade;
		const FVector W1 = Right * (4 + 4 * FMath::Sin(2.1f * (I + 1))) * Fade;
		Mesh.Quad(A.Surface - W0, B.Surface - W1, B.Surface + W1, A.Surface + W0, VisualTime - FMath::Max(.002f, Since), 20.25f, U0, U1);
		for (int J = 0; J < 7; ++J)
		{
			const float Seed = FMath::Frac((I * 7 + J + .3f) * .618034f);
			const float Lag = Since - .012f - .04f * Seed;
			if (Lag < 0 || Lag > .32f)
			{
				continue;
			}
			const float Side = J % 2 == 0 ? 1.f : -1.f;
			const FVector Vel = Forward * (65 + Seed * 145) + Right * (Side * (45 + 180 * Seed)) + Up * (75 + 125 * Seed);
			const FVector P = FMath::Lerp(A.Surface, B.Surface, Seed) + Vel * Lag - Up * (385 * Lag * Lag);
			const float Scale = (1 - Ramp(.14f, .32f, Lag)) * (1.2f + Seed * 4.8f);
			const FVector Grain = Right * Scale + Up * Scale * .5f, Cross = Up * Scale * .82f;
			Mesh.Quad(P - Grain - Cross, P + Grain - Cross, P + Grain + Cross, P - Grain + Cross, Born, 19.25f);
		}
	}

	// 실제 피해가 들어갈 때마다 안료가 진행 방향으로 튀어 나감
	for (const FFinalHit& Hit : WaveContacts)
	{
		// 쓸고 가는 획(SweptStroke)은 적중 반응을 자체로 그림
		if (SweptStrokeMaterial)
		{
			continue;
		}
		const float Elapsed = Age - Hit.Time;
		if (Elapsed < 0 || Elapsed > .23f)
		{
			continue;
		}
		const float Fade = 1 - Ramp(.055f, .23f, Elapsed);
		if (Elapsed < .080f && !BrushCutMaterial)
		{
			const float Open = Ramp(0, .025f, Elapsed), Shut = 1 - Ramp(.035f, .080f, Elapsed);
			const FVector Exit = Hit.Position + Forward * (25 + Open * 67);
			const FVector Stroke = Forward * (32 + Open * 57) + Up * 7;
			const FVector Edge = Vertical * (6 * Shut);
			Mesh.Quad(Exit - Stroke - Edge, Exit + Stroke - Edge, Exit + Stroke + Edge, Exit - Stroke + Edge, Born, 15.25f);
		}
		const int32 Specks = BrushCutMaterial ? 8 : 12;
		for (int32 K = 0; K < Specks; ++K)
		{
			const float Seed = FMath::Frac(.27f + K * .618034f), Phase = K * 2.39996f;
			const FVector Spread = Right * FMath::Cos(Phase) + Up * FMath::Sin(Phase);
			const FVector Vel = Forward * (420 + Seed * 790) + Spread * (85 + Seed * 195);
			const FVector P = Hit.Position + Vel * Elapsed - Up * (155 * Elapsed * Elapsed);
			const FVector Axis = Vel.GetSafeNormal();
			const FVector Side = FVector::CrossProduct(Axis, (Camera->GetActorLocation() - P).GetSafeNormal()).GetSafeNormal();
			const float HalfLength = (12 + Seed * 52) * Fade, Thickness = (2.5f + 3.8f * Seed) * Fade;
			Mesh.Quad(P - Axis * HalfLength - Side * Thickness, P + Axis * HalfLength - Side * Thickness,
				P + Axis * HalfLength + Side * Thickness, P - Axis * HalfLength + Side * Thickness, Born, 18.25f);
		}
	}
	if (!SweptStrokeMaterial && Flight < .09f)
	{
		const float Pulse = 1 - Ramp(0, .09f, Flight);
		const FVector Across = FVector::CrossProduct(Up, ToEye).GetSafeNormal();
		const FVector Along = (Across + Up * .09f) * (65 + 38 * (1 - Pulse));
		const FVector Thick = Up * (13 * Pulse);
		Mesh.Quad(WaveTip - Along - Thick, WaveTip + Along - Thick, WaveTip + Along + Thick, WaveTip - Along + Thick, Born, 15.25f);
	}
}

void UTGFinalAttackFX::BuildBrushCut(FinalFX::FMesh& Mesh, float Flight) const
{
	if (Flight >= .86f || LastTravel <= 0)
	{
		return;
	}
	const float Open = Ramp(0, .10f, Flight);
	const float Dry = Ramp(.43f, .86f, Flight);
	const float Length = FMath::Min(LastTravel * .97f, 1015.f) * (1.f - .22f * Dry);
	const float Born = VisualTime - Flight - .001f;
	// 먹을 머금은 획 하나: 앞쪽은 베는 평면을 타고, 먼 끝은 같은 검기가 점점 더 먼저 지나간 위치를 따라감
	// 두 부분의 접선은 매끄럽게 이어짐
	auto Spine = [&](float U)
	{
		const float Return = Ramp(.56f, 1.f, U);
		const float Across = FMath::Lerp(-1.f, .97f, U) * (1.f - .88f * Return);
		const float Distance = LastTravel - Length * Return;
		const float Lift = Open * Return * (12.f + 4.f * Dry);
		return WavePoint(Distance, Across) + FVector::UpVector * Lift;
	};
	// 화면에 투영한 호 길이로 UV를 매겨 비스듬한 컷에서도 마른 붓 무늬 간격을 고르게 함
	constexpr int32 Sections = 128;
	FVector Points[Sections + 1];
	double Arc[Sections + 1]{};
	const FTransform View = Camera->GetActorTransform();
	FVector2D LastProjected;
	for (int32 I = 0; I <= Sections; ++I)
	{
		Points[I] = Spine(float(I) / Sections);
		const FVector Local = View.InverseTransformPositionNoScale(Points[I]);
		const FVector2D Projected = FVector2D(Local.Y, Local.Z) / FMath::Max(10., Local.X);
		if (I)
		{
			Arc[I] = Arc[I - 1] + FVector2D::Distance(Projected, LastProjected);
		}
		LastProjected = Projected;
	}
	FVector PrevLo, PrevHi;
	float PrevU = 0.f;
	for (int32 I = 0; I <= Sections; ++I)
	{
		const float U = Arc[I] / FMath::Max(.00001, Arc[Sections]);
		const FVector P = Points[I];
		const FVector Tangent = (Points[FMath::Min(I + 1, Sections)] - Points[FMath::Max(I - 1, 0)]).GetSafeNormal();
		FVector Cross = FVector::CrossProduct(Tangent, (View.GetLocation() - P).GetSafeNormal()).GetSafeNormal();
		if (Cross.Z < 0)
		{
			Cross = -Cross;
		}
		// 붓끝은 가늘게 시작해 앞점 뒤에서 굵어졌다가 끝에서 들림
		const float Nib = (.10f * FMath::Min(1.f, U / .10f) + .90f * Ramp(0, .32f, U)) * (1.f - .32f * Ramp(.54f, 1.f, U));
		const float Size = (.28f + .72f * Open) * (1.f - .72f * Dry);
		const float Flex = 1.f + .08f * FMath::Sin(12.f * U + Flight * 7.f) + .035f * FMath::Sin(U * 48);
		const float BladeFace = .69f + .31f * Ramp(.12f, .49f, U);
		const FVector Lo = P - Cross * (Size * Nib * Flex * 42.f);
		const FVector Hi = P + Cross * (Size * Nib * BladeFace * (1.f + .09f * FMath::Sin(9 * U)) * 40.f);
		if (I)
		{
			float Spark = 0.f;
			const FVector Mid = (P + Points[I - 1]) * .5;
			for (const auto& Hit : WaveContacts)
			{
				const float Life = Age - Hit.Time;
				if (Life < 0 || Life >= .10f)
				{
					continue;
				}
				const float Near = 1.f - Ramp(10, 136, FVector::Dist(Mid, Hit.Position));
				Spark = FMath::Max(Spark, Near * (1.f - Ramp(.012f, .10f, Life)));
			}
			Mesh.Quad(PrevLo, Lo, Hi, PrevHi, Born, 21.02f + .75f * Spark, PrevU, U);
		}
		PrevLo = Lo;
		PrevHi = Hi;
		PrevU = U;
	}
}

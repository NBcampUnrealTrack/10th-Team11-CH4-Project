#include "CombatFX/TGFinalAttackFX.h"
#include "CombatFX/TGFinalInkMesh.h"
#include "Camera/CameraActor.h"

namespace
{
	template <class SpineFunction>
	void BuildFlameSheet(
		FinalFX::FMesh& Mesh, SpineFunction Spine, FVector Forward, FVector Right, float Born, float Flight, float Open, bool bUnderside)
	{
		const float Fade = 1.f - FMath::SmoothStep(.42f, .88f, Flight);
		const float Lift = Open * Fade;
		if (Lift <= 0.f)
		{
			return;
		}
		const int32 Start = Mesh.V.Num();
		constexpr int32 Segments = 84, Rows = 10;
		const FVector Up = FVector::UpVector;
		for (int32 I = 0; I <= Segments; ++I)
		{
			const float U = float(I) / Segments;
			const float Edge = FMath::Pow(FMath::Max(0.f, FMath::Sin(PI * U)), .55f);
			const float Crest = .53f + .47f * FMath::Square(FMath::Sin(U * 10.f - Flight * 11.f + .6f));
			const float Branch = .5f + .5f * FMath::Sin(U * 25.f - Flight * 17.f);
			const float Height = (bUnderside ? 61.f : (163.f + 106.f * Crest + 46.f * Branch)) * Lift * Edge;
			const FVector Root = Spine(U);
			for (int32 J = 0; J <= Rows; ++J)
			{
				const float V = float(J) / Rows;
				const float Fold = V * V;
				FVector Position = Root;
				Position += Up * ((bUnderside ? -1.f : 1.f) * Height * (V - .075f));
				Position -= Forward * (Height * (.24f * V + .91f * Fold));
				Position += Right * (Height * (.18f * V + .24f * Fold * FMath::Sin(U * 15.f - Flight * 10.f + V * 3.8f)));
				Mesh.V.Add(Position);
				Mesh.UV.Add(FVector2D(U, V));
				Mesh.Meta.Add(FVector2D(Born, bUnderside ? 29.25f : 28.25f));
				if (I && J)
				{
					const int32 N = Start + I * (Rows + 1) + J, P = N - Rows - 1;
					Mesh.I.Append({P - 1, N - 1, N, P - 1, N, P});
				}
			}
		}
	}
}

void UTGFinalAttackFX::BuildSweptStroke(FinalFX::FMesh& Mesh, float Flight) const
{
	const FVector Up = FVector::UpVector;
	const float Born = VisualTime - Flight - .001f;
	const float Travel = LastTravel;
	const float Open = 1.f - FMath::Exp(-Flight * (bFlameWave ? 35.f : 20.f));
	const float Dry = FMath::SmoothStep(.33f, .82f, Flight);
	const float Width = Open * (1.f - .55f * Dry);
	const float Trail = FMath::Min(Travel, bFlameWave ? 1530.f : 1170.f) * (1.f - (bFlameWave ? .12f : .34f) * Dry);

	// 획 모양은 지나가는 베기의 나이로 정함
	// 마른 끝은 베기가 더 먼저 지나간 위치를, 먹을 머금은 끝은 판정 호(WavePoint)를 따라감
	auto Spine = [&](float U)
	{
		const float Lag = 1.f - FMath::SmoothStep(0.f, .38f, U);
		const float Across = .58f - 1.45f * FMath::SmoothStep(.20f, 1.f, U);
		const float Distance = Travel - Trail * Lag;
		const FVector Position = WavePoint(Distance, Across);
		const float Shoulder = FMath::Sin(PI * U) * (1.f - FMath::SmoothStep(.27f, .45f, U));
		// 비어 있는 뒤쪽 어깨를 평평하게 눌러, 양의 기울기와 원근 때문에
		// 획이 대상에 닿기 전 두 번째 꼭대기가 생기지 않게 함
		const float FarCant = WaveSpan(Distance) * (.145f * Across + .10f * Across * Across);
		const float Layback = FMath::SmoothStep(.20f, .53f, Across) * FarCant;
		return Position + Up * (Width * (7.f * Shoulder - 15.f * Lag - Layback));
	};

	if (bFlameWave)
	{
		BuildFlameSheet(Mesh, Spine, Forward, Right, Born, Flight, Open, false);
		BuildFlameSheet(Mesh, Spine, Forward, Right, Born, Flight, Open, true);
	}
	if (Flight > 0 && Flight < .85f)
	{
		// 평면이 아닌 인덱스 면 하나. 위쪽 섬유일수록 압력 전선을 늦게 지나
		// 그 끌림 차이로 붓에 실제 접힘이 생김
		constexpr int32 LengthSteps = 100, DepthSteps = 10;
		const int32 First = Mesh.V.Num();
		for (int32 I = 0; I <= LengthSteps; ++I)
		{
			const float U = float(I) / LengthSteps;
			const float Belly = FMath::Sin(PI * U);
			const FVector Center = Spine(U);
			const float NibLift = 1.f - .52f * FMath::SmoothStep(.68f, .98f, U);
			const float Load = (bFlameWave ? 1.48f : 1.f) * Width * NibLift * (.17f + .83f * FMath::Pow(FMath::Max(Belly, 0.f), .63f));
			const FVector Tilt = Up + Right * (.12f + .42f * U) - Forward * (.16f + .23f * U);
			for (int32 J = 0; J <= DepthSteps; ++J)
			{
				const float V = float(J) / DepthSteps;
				const float Across = 1.f - 2.f * V;
				const float Bow = -Across * Across * Belly;
				const FVector Fold = Forward * (Bow * 27.f - Across * Across * 22.f) + Right * (Bow * 15.f) + Up * (Bow * 6.f);
				Mesh.V.Add(Center + (Tilt * (Across * (72.f + 33.f * U)) + Fold) * Load);
				Mesh.UV.Add(FVector2D(U, V));
				Mesh.Meta.Add(FVector2D(Born, 24.25f));
				if (I && J)
				{
					const int32 N = First + I * (DepthSteps + 1) + J;
					const int32 P = N - DepthSteps - 1;
					Mesh.I.Append({P - 1, N - 1, N, P - 1, N, P});
				}
			}
		}

		// 흰 칼자국은 칼끝에서 한 번 그어진 뒤 안료에 덮임
		// 계속 남는 네온 윤곽선이 되지 않도록 꼬리 쪽부터 먼저 들림
		if (Flight < .37f)
		{
			FVector PrevLo = FVector::ZeroVector, PrevHi = FVector::ZeroVector;
			for (int32 I = 0; I <= 72; ++I)
			{
				const float U = float(I) / 72.f;
				const FVector P = Spine(U) + Up * (Width * (4.f + 9.f * FMath::Sin(U * PI))) - Right * (Width * 3.5f);
				const float Wet = FMath::Pow(FMath::Max(0.f, FMath::Sin(PI * U)), .56f);
				const FVector Half = Up * ((bFlameWave ? 1.9f : 1.f) * Wet * (.6f + 2.8f * (1.f - FMath::SmoothStep(.024f, .19f, Flight))));
				if (I)
				{
					Mesh.Quad(PrevLo, P - Half, P + Half, PrevHi, Born, 25.25f, float(I - 1) / 72.f, U);
				}
				PrevLo = P - Half;
				PrevHi = P + Half;
			}
		}
	}

	if (bFlameWave)
	{
		// 다 탄 불티는 생길 때의 진행 지점에 월드 좌표로 남음
		// 각자 속도를 가지므로 검기 머리가 빠져나가도 멈춰 보이지 않음
		for (int32 K = 0; K < 79; ++K)
		{
			const float Seed = FMath::Frac((K + .37f) * .618034f);
			const float Start = .018f + K * .00605f;
			const float Life = Flight - Start;
			const float Duration = .16f + .24f * Seed;
			if (Life < 0.f || Life >= Duration)
			{
				continue;
			}
			const float D = FMath::Min(1370.f, Start * 2750.f + 122.f * (1.f - FMath::Exp(-18.f * Start)));
			const float Across = FMath::Lerp(-.73f, .62f, FMath::Frac(K * .414214f + .21f));
			const FVector BirthPoint = WavePoint(D, Across);
			const float Phase = K * 2.39996f;
			const FVector Vel = Forward * (145.f + Seed * 480.f) + Right * (210.f * FMath::Sin(Phase)) + Up * (220.f + Seed * 530.f);
			const FVector P = BirthPoint + Vel * Life - Up * (Life * Life * 420.f);
			const FVector Axis = (Vel - Up * (Life * 840.f)).GetSafeNormal();
			const FVector Cross = FVector::CrossProduct(Axis, (Camera->GetActorLocation() - P).GetSafeNormal()).GetSafeNormal();
			const float F = FMath::Sin(PI * Life / Duration);
			const FVector Long = Axis * ((3.f + Seed * 17.f) * F), Wide = Cross * ((1.f + Seed * 1.65f) * F);
			Mesh.Quad(P - Long - Wide, P + Long - Wide, P + Long + Wide, P - Long + Wide, VisualTime - Life - .001f, 30.25f);
		}
	}
	// 맞은 몸마다 보이는 쪽에 짧고 비스듬한 관통 출구 자국을 그림
	// 메시 분할과 상관없이 실제 충돌 시각 · 위치를 씀
	for (const FFinalHit& Hit : WaveContacts)
	{
		const float Elapsed = Age - Hit.Time;
		if (Elapsed < 0 || Elapsed >= .12f)
		{
			continue;
		}
		const float OpenHit = FMath::SmoothStep(0.f, .041f, Elapsed);
		const FVector Axis = (Forward - Right * .46f + Up * .22f).GetSafeNormal();
		const FVector ToEye = (Camera->GetActorLocation() - Hit.Position).GetSafeNormal();
		const FVector N = FVector::CrossProduct(Axis, ToEye).GetSafeNormal();
		const FVector OriginOnBody = Hit.Position + ToEye * 39.f;
		const FVector Start = OriginOnBody - Axis * (22.f + 7.f * OpenHit);
		const FVector End = OriginOnBody + Axis * (20.f + 80.f * OpenHit);
		const float Fade = 1.f - FMath::SmoothStep(.035f, .145f, Elapsed);
		for (int32 I = 0; I < 18; ++I)
		{
			auto Edge = [&](float U, float Side)
			{
				const float WidthOnBody = FMath::Pow(FMath::Max(0.f, FMath::Sin(PI * U)), .7f);
				return FMath::Lerp(Start, End, U) + N * (WidthOnBody * (Side * 3.8f * Fade + 3.f * U));
			};
			const float A = I / 18.f, B = (I + 1) / 18.f;
			Mesh.Quad(Edge(A, -1), Edge(B, -1), Edge(B, 1), Edge(A, 1), VisualTime - Elapsed - .001f, 26.25f, A, B);
		}
		for (int32 K = 0; K < 8; ++K)
		{
			const float Seed = FMath::Frac((K + .25f) * .618034f);
			const float Angle = K * 2.39996f;
			const FVector Velocity =
				Axis * (180.f + 590.f * Seed) + (Right * FMath::Cos(Angle) + Up * FMath::Sin(Angle)) * (78.f + Seed * 225.f);
			const FVector Direction = Velocity.GetSafeNormal();
			const FVector P = OriginOnBody + Axis * (9.f + 20.f * Seed) + Velocity * Elapsed - Up * (95.f * Elapsed * Elapsed);
			const FVector Len = Direction * FMath::Min(6.f + 22.f * Seed, Elapsed * 340.f + 2.f) * Fade;
			const FVector Thick = FVector::CrossProduct(Direction, ToEye).GetSafeNormal() * (1.3f + 1.9f * Seed) * Fade;
			Mesh.Quad(P - Len - Thick, P + Len - Thick, P + Len + Thick, P - Len + Thick, VisualTime - Elapsed - .001f, 27.25f);
		}
	}
}

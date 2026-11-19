#include "CombatFX/TGFinalAttackFX.h"
#include "CombatFX/TGFinalInkMesh.h"
#include "TGPlayerCharacter.h"
#include "CheonmaHealthComponent.h"
#include "Enemy/EnemyCharacter.h"
#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float WaveSpeed = 1420.f;
	constexpr float MaxTravel = 1370.f;
	constexpr float ContactThickness = 10.f;

	float Smooth(float A, float B, float Value)
	{
		const float T = FMath::Clamp((Value - A) / (B - A), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}
}

void UTGFinalAttackFX::RequestWave()
{
	if (bPlaying && !bWaveReleased)
	{
		bWaveRequested = true;
	}
}

float UTGFinalAttackFX::WaveSpan(float Travel) const
{
	if (bGrandCut)
	{
		return FMath::Lerp(1.f, 445.f, 1.f - FMath::Exp(-Travel / 114.f));
	}
	return FMath::Lerp(1.f, 335.f, 1.f - FMath::Exp(-Travel / 106.f));
}

FVector UTGFinalAttackFX::WavePoint(float Travel, float Across) const
{
	// 검기는 칼끝에서 자라 나와 발도 축 위로 내려앉음
	const float Settle = Smooth(0.f, 295.f, Travel);
	FVector Center = WaveTip + Forward * Travel;
	Center -= Right * (FVector::DotProduct(WaveTip - Origin, Right) * Settle);
	Center.Z = FMath::Lerp(WaveTip.Z, Origin.Z + 98.f, Settle);
	const float Span = WaveSpan(Travel);
	if (bGrandCut)
	{
		const float Sweep = FMath::Min(Travel * .45f, Span * .38f) * (-Across * Across + .48f * Across);
		const float Cant = Span * (.145f * Across + .10f * Across * Across);
		return Center + Right * (Span * Across) + Forward * Sweep + FVector::UpVector * Cant;
	}
	const float Bend = (-.78f * FMath::Square(Across) + .18f * Across) * Span;
	const float Lift = (.20f * Across + .145f * Across * Across + .06f * FMath::Sin(PI * Across)) * Span;
	return Center + Right * (Across * Span) + Forward * Bend + FVector::UpVector * Lift;
}

void UTGFinalAttackFX::TickPiercingWave()
{
	if (bWaveRequested)
	{
		bWaveRequested = false;
		bWaveReleased = true;
		FVector Base;
		Blade(Base, WaveTip);
		ReleaseAge = Age;
		if (bGrandCut)
		{
			GroundPass.Reset();
			FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(GrandCutGround), false, Player);
			for (int32 I = 0; I < 26; ++I)
			{
				const float D = 22.f + I * 50.f;
				const FVector Mid = WavePoint(D, 0.f);
				FHitResult Ground;
				const bool bFloor =
					GetWorld()->LineTraceSingleByObjectType(Ground, Mid + FVector::UpVector * 80, Mid - FVector::UpVector * 200,
						FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllStaticObjects), GroundQuery) &&
					Ground.ImpactNormal.Z > .60;
				GroundPass.Add({Ground.ImpactPoint + FVector::UpVector * 2, D, -1.f, bFloor});
			}
		}
		if (LaunchSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, LaunchSound, WaveTip);
		}
		UE_LOG(LogTemp, Display, TEXT("INK_WAVE_LAUNCH age=%.6f xyz=%s"), Age, *WaveTip.ToString());
	}
	if (!bWaveReleased)
	{
		return;
	}
	const float Flight = Age - ReleaseAge;
	if (bScreenSweep)
	{
		TickScreenSweep(Flight);
	}
	if (LastTravel >= MaxTravel)
	{
		return;
	}
	float Distance = bGrandCut ? 1680.f * Flight + 89.f * (1.f - FMath::Exp(-Flight * 14.f)) : Flight * WaveSpeed;
	if (bFlameWave)
	{
		Distance = 2750.f * Flight + 122.f * (1.f - FMath::Exp(-18.f * Flight));
	}
	const float Travel = FMath::Clamp(Distance, 0.f, MaxTravel);
	const FVector Start = WavePoint(LastTravel, 0.f);
	const FVector End = WavePoint(Travel, 0.f);
	TArray<FOverlapResult> Nearby;
	const FVector HalfExtent(
		(Travel - LastTravel) * .5f + (bGrandCut ? 575.f : 260.f), WaveSpan(Travel) + 180.f, bGrandCut ? 245.f : 170.f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(FinalInkWave), false, Player);
	GetWorld()->OverlapMultiByObjectType(Nearby, (Start + End) * .5f, Forward.Rotation().Quaternion(),
		FCollisionObjectQueryParams::AllDynamicObjects, FCollisionShape::MakeBox(HalfExtent), Query);
	for (const FOverlapResult& Item : Nearby)
	{
		AActor* Target = Item.GetActor();
		if (!Target || Pierced.Contains(Target))
		{
			continue;
		}
		if (bScreenSweep && !LockedTargets.Contains(Target))
		{
			continue;
		}
		if (!Target->IsA<AEnemyCharacter>() && !Target->FindComponentByClass<UCheonmaHealthComponent>())
		{
			continue;
		}
		FVector Body, Bounds;
		Target->GetActorBounds(true, Body, Bounds);
		float Radius = FMath::Min(Bounds.X, Bounds.Y), HalfHeight = Bounds.Z;
		if (auto* Capsule = Target->FindComponentByClass<UCapsuleComponent>())
		{
			Body = Capsule->GetComponentLocation();
			Radius = Capsule->GetScaledCapsuleRadius();
			HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		}
		// 메시와 같은 휜 날을 따라 검사하고, 프레임이 길어도 빠지지 않게 잘게 나눠 봄
		const int Steps = FMath::Max(1, FMath::CeilToInt((Travel - LastTravel) / 12.f));
		for (int Step = 0; Step <= Steps; ++Step)
		{
			const float D = FMath::Lerp(LastTravel, Travel, float(Step) / Steps);
			const FVector Center = WavePoint(D, 0.f);
			const float U = FMath::Clamp(FVector::DotProduct(Body - Center, Right) / WaveSpan(D), -1., 1.);
			const FVector Contact = WavePoint(D, U);
			const float FloorDistance = FMath::Max(0., FMath::Abs(Contact.Z - Body.Z) - FMath::Max(0.f, HalfHeight - Radius));
			const float SeparationSq = FVector::DistSquared2D(Contact, Body) + FMath::Square(FloorDistance);
			if (SeparationSq > FMath::Square(Radius + ContactThickness))
			{
				continue;
			}
			Pierced.Add(Target);
			if (bScreenSweep)
			{
				HitLockedTarget(Target, Contact, D, true);
				break;
			}
			if (Player->DamageFinalTarget(Target))
			{
				const int32 Count = WaveContacts.Num();
				const bool bHasVariation = bGrandCut && !ContactVariations.IsEmpty();
				const int32 Variation = bHasVariation ? Count % ContactVariations.Num() : INDEX_NONE;
				USoundBase* Cue = bHasVariation ? ContactVariations[Variation].Get() : ContactSound.Get();
				const float Gain = bGrandCut ? (Count == 0 ? .92f : .75f) : .79f;
				if (Cue)
				{
					UGameplayStatics::PlaySoundAtLocation(this, Cue, Contact, Gain);
				}
				if (bGrandCut)
				{
					UE_LOG(LogTemp, Display, TEXT("GRAND_CONTACT age=%.6f clip=%s"), Age, *GetNameSafe(Cue));
				}
				WaveContacts.Add({Contact, Age});
				UE_LOG(LogTemp, Display, TEXT("INK_WAVE_HIT age=%.6f travel=%.2f gain=%.2f target=%s xyz=%s"), Age, D, Gain,
					*Target->GetName(), *Contact.ToString());
			}
			break;
		}
	}
	LastTravel = Travel;
	for (auto& Ground : GroundPass)
	{
		if (Ground.bValid && Ground.ReachedAt < 0 && Travel >= Ground.Distance)
		{
			Ground.ReachedAt = Age;
		}
	}
}

void UTGFinalAttackFX::BuildPiercingWave(FinalFX::FMesh& Mesh) const
{
	if (!bWaveReleased)
	{
		return;
	}
	if (bGrandCut)
	{
		BuildGrandCut(Mesh);
		return;
	}
	// UV1은 반정밀도이므로 불투명도 곡선이 매 프레임 양수 나이를 받도록 생성 시각을 0.02초 앞당김
	const float Born = VisualTime - .02f;
	auto Accent = [&](const FVector& Point, float Elapsed, float Duration, float Size)
	{
		if (Elapsed < 0 || Elapsed >= Duration)
		{
			return;
		}
		const FVector ToEye = (Camera->GetActorLocation() - Point).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, ToEye).GetSafeNormal();
		const float Remaining = 1 - Smooth(0, Duration, Elapsed);
		const FVector Center = Point + ToEye * 3;
		const FVector Long = Side * (Size * (1 + .48f * (1 - Remaining))) + FVector::UpVector * (Size * .13f);
		const FVector Short = FVector::UpVector * (Size * .34f) - Side * (Size * .07f);
		const FVector Thick = FVector::UpVector * (Size * .1f * Remaining);
		Mesh.Quad(Center - Long - Thick, Center + Long - Thick, Center + Long + Thick, Center - Long + Thick, Born, 15.25f);
		const FVector Narrow = Side * (Size * .044f * Remaining);
		Mesh.Quad(Center - Short - Narrow, Center + Short - Narrow, Center + Short + Narrow, Center - Short + Narrow, Born, 15.25f);
	};
	Accent(WaveTip, Age - ReleaseAge, .078f, 45.f);
	for (const FFinalHit& Hit : WaveContacts)
	{
		Accent(Hit.Position, Age - Hit.Time, .073f, 31.f);
	}
	if (LastTravel >= MaxTravel)
	{
		return;
	}
	const float Travel = LastTravel;
	const float Strength = (.4f + .6f * Smooth(0, 130, Travel)) * (1.f - Smooth(1130, MaxTravel, Travel));
	const FVector Up = FVector::UpVector;
	// 젖은 등줄기 하나가 앞날을 이루고, 찢긴 안료 줄기가 거기서 뒤로 흘러나옴
	auto Edge = [&](float U, float Side)
	{
		const float A = U * 2.f - 1.f;
		const float Profile = FMath::Pow(FMath::Max(0.f, FMath::Sin(U * PI)), .64f);
		const float Grain = .89f + .07f * FMath::Sin(U * 49.f + Side) + .04f * FMath::Sin(U * 113.f + 2.f * Side);
		const FVector Cross = (Up * .87f + Forward * .49f).GetSafeNormal();
		return WavePoint(Travel, A) + Cross * (Side * Profile * Grain * 44.f * Strength);
	};
	for (int I = 0; I < 96; ++I)
	{
		const float A = float(I) / 96, B = float(I + 1) / 96;
		Mesh.Quad(Edge(A, -1), Edge(B, -1), Edge(B, 1), Edge(A, 1), Born, 1.25f, A, B);
	}
	const float Peel = Smooth(5, 180, Travel);
	for (int Strand = 0; Strand < 29 && Peel > 0; ++Strand)
	{
		const float Seed = FMath::Frac((Strand + .5f) * .618034f);
		const float A = (Seed - .5f) * 1.94f;
		const float Length = FMath::Min(Travel * .83f, (30.f + 130.f * Seed) * Peel);
		auto Point = [&](float T)
		{
			const float Curl = T * T * (.037f + .08f * Seed) * (A < 0 ? -1.f : 1.f);
			return WavePoint(Travel - Length * T, FMath::Clamp(A + Curl, -1.f, 1.f)) +
				Up * (FMath::Sin(PI * T) * (3.f + Seed * 10.f) + (Strand % 2 ? 1 : -1) * 6.f * Peel);
		};
		for (int I = 0; I < 6; ++I)
		{
			const float T0 = float(I) / 6, T1 = float(I + 1) / 6;
			const FVector P0 = Point(T0), P1 = Point(T1);
			const FVector Axis =
				FVector::CrossProduct((P1 - P0).GetSafeNormal(), (Camera->GetActorLocation() - P0).GetSafeNormal()).GetSafeNormal();
			const float Weight = (2.f + Seed * 5.f) * Strength;
			const FVector W0 = Axis * (Weight * (1 - T0)), W1 = Axis * (Weight * (1 - T1));
			Mesh.Quad(P0 - W0, P1 - W1, P1 + W1, P0 + W0, Born, 10.25f, T0, T1);
		}
	}
}

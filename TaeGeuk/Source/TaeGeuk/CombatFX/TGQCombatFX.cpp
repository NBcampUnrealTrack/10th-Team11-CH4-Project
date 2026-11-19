// Q 발도 연출
#include "CombatFX/TGQCombatFX.h"
#include "Camera/PlayerCameraManager.h"
#include "TGPlayerCharacter.h"
#include "Enemy/EnemyCharacter.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

static bool ReadBool(UObject* O, const TCHAR* Name)
{
	auto* P = FindFProperty<FBoolProperty>(O->GetClass(), Name);
	return P && P->GetPropertyValue_InContainer(O);
}

UTGQCombatFX::UTGQCombatFX()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UTGQCombatFX::BeginPlay()
{
	Super::BeginPlay();
	Player = Cast<ATGPlayerCharacter>(GetOwner());
	if (!Player)
	{
		return;
	}
	AddTickPrerequisiteActor(Player);
	AddTickPrerequisiteComponent(Player->GetMesh());
	TArray<UStaticMeshComponent*> Meshes;
	Player->GetComponents(Meshes);
	for (auto* M : Meshes)
	{
		if (M->GetName().Contains(TEXT("chinese_sword")))
		{
			Sword = M;
		}
	}
	Surface = NewObject<UProceduralMeshComponent>(Player, TEXT("Q_LiveBladeSweep"));
	Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Surface->SetCastShadow(false);
	Surface->SetAbsolute(true, true, true);
	Surface->RegisterComponent();
	Surface->SetWorldTransform(FTransform::Identity);
	StrokeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/QPlay/M_QImpact_V12.M_QImpact_V12"));
	MID = UMaterialInstanceDynamic::Create(StrokeMaterial, this);
	Surface->SetMaterial(0, MID);
	BrushSurface = NewObject<UProceduralMeshComponent>(Player, TEXT("Q_CurvedInkBrush"));
	BrushSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BrushSurface->SetCastShadow(false);
	BrushSurface->SetAbsolute(true, true, true);
	BrushSurface->RegisterComponent();
	BrushSurface->SetWorldTransform(FTransform::Identity);
	BrushMID =
		UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/QPlay/M_QBrush_V12.M_QBrush_V12")), this);
	BrushSurface->SetMaterial(0, BrushMID);
	PressureSurface = NewObject<UProceduralMeshComponent>(Player, TEXT("Q_OpenPressureFolds"));
	PressureSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PressureSurface->SetCastShadow(false);
	PressureSurface->SetAbsolute(true, true, true);
	PressureSurface->RegisterComponent();
	PressureSurface->SetWorldTransform(FTransform::Identity);
	PressureMID = UMaterialInstanceDynamic::Create(
		LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/QPlay/M_QPressure_V12.M_QPressure_V12")), this);
	PressureSurface->SetMaterial(0, PressureMID);
	if (!ContactSystem)
	{
		ContactSystem = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/QPlay/NS_HitDust.NS_HitDust"));
	}
	if (!AwakenedLayerSound)
	{
		AwakenedLayerSound =
			LoadObject<USoundBase>(nullptr, TEXT("/Game/Taegeuk/Audio/Player/Skill/SW_Skill_Q_AwakeLayer.SW_Skill_Q_AwakeLayer"));
	}
	Player->OnSkillCooldownChanged.AddDynamic(this, &UTGQCombatFX::SkillStarted);
}

void UTGQCombatFX::Blade(FVector& Base, FVector& Tip) const
{
	Base = Player->GetMesh()->GetSocketLocation(TEXT("hand_r"));
	Tip = Player->GetMesh()->GetSocketLocation(TEXT("Weapon_r"));
	if (Sword && Sword->GetStaticMesh())
	{
		const FBox B = Sword->GetStaticMesh()->GetBoundingBox();
		FVector A = B.GetCenter(), C = A;
		const FVector Ext = B.GetSize();
		int32 Axis = Ext.X > Ext.Y ? (Ext.X > Ext.Z ? 0 : 2) : (Ext.Y > Ext.Z ? 1 : 2);
		A[Axis] = B.Min[Axis];
		C[Axis] = B.Max[Axis];
		A = Sword->GetComponentTransform().TransformPosition(A);
		C = Sword->GetComponentTransform().TransformPosition(C);
		Tip = FVector::DistSquared(A, Base) > FVector::DistSquared(C, Base) ? A : C;
	}
	if (FVector::DistSquared(Base, Tip) < 400)
	{
		Tip = Base + Player->GetActorRightVector() * 115;
	}
	Tip = Base + (Tip - Base) * (bAwakened ? 1.92f : 1.65f);
}

void UTGQCombatFX::Quad(FVector A, FVector B, FVector C, FVector D, float Born, float Role, float U0, float U1)
{
	int32 N = V.Num();
	V.Append({A, B, C, D});
	UV.Append({FVector2D(U0, 0), FVector2D(U1, 0), FVector2D(U1, 1), FVector2D(U0, 1)});
	for (int32 I = 0; I < 4; ++I)
	{
		Meta.Add(FVector2D(Born, Role));
	}
	Indices.Append({N, N + 1, N + 2, N, N + 2, N + 3});
	bDirty = true;
}

void UTGQCombatFX::SkillStarted(uint8 Slot, float Remaining, float Total)
{
	if (Slot != 0 || Remaining < Total - .05f || Age >= 0)
	{
		return;
	}
	V.Reset();
	UV.Reset();
	Meta.Reset();
	Indices.Reset();
	Surface->ClearAllMeshSections();
	Age = 0;
	ConfirmedImpacts = 0;
	SwordSamples = 0;
	TravelledCm = 0;
	bHaveSample = false;
	bAwakened = ReadBool(Player, TEXT("bIsAwakened"));
	if (bAwakened && AwakenedLayerSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, AwakenedLayerSound, Player->GetActorLocation());
	}
	MID->SetScalarParameterValue(TEXT("Awake"), bAwakened ? 1 : 0);
	MID->SetScalarParameterValue(TEXT("Clock"), 0);
	BladeHistory.Reset();
	PigmentFlakes.Reset();
	PressurePulses.Reset();
	BrushSurface->ClearAllMeshSections();
	PressureSurface->ClearAllMeshSections();
	BrushMID->SetScalarParameterValue(TEXT("Awake"), bAwakened ? 1.f : 0.f);
	PressureMID->SetScalarParameterValue(TEXT("Awake"), bAwakened ? 1.f : 0.f);
	LastRoot = Player->GetActorLocation();
	Direction = Player->GetControlRotation().Vector();
	Direction.Z = 0;
	Direction.Normalize();
	Blade(LastBase, LastTip);
	bHaveSample = true;
	for (UPoseableMeshComponent* E : Echoes)
	{
		if (E)
		{
			E->DestroyComponent();
		}
	}
	Echoes.Reset();
	EchoMaterials.Reset();
	EchoBirths.Reset();
	DustMaterials.Reset();
	DustBirths.Reset();
	Health.Reset();
	for (TActorIterator<AEnemyCharacter> It(GetWorld()); It; ++It)
	{
		Health.Add(*It, It->GetHealth());
	}
}

void UTGQCombatFX::Impact(AEnemyCharacter* E)
{
	++ConfirmedImpacts;
	FVector P = E->GetActorLocation() + FVector(0, 0, 20);
	FVector Side = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
	float S = bAwakened ? 1.40f : 1.f;
	FInkPressurePulse Pulse;
	Pulse.Origin = P;
	Pulse.Forward = Direction;
	Pulse.Born = Age;
	Pulse.Radius = bAwakened ? 310.f : 230.f;
	PressurePulses.Add(Pulse);
	// 게임의 실제 180도 회전 전후 모두 읽히도록 월드에 고정한 베기 자국
	// 양끝이 가늘어지는 휜 베기 하나. 가는 하이라이트는 먹 몸통보다 먼저 사라짐
	for (int32 Layer = 0; Layer < 4; ++Layer)
	{
		const FVector Along = (Side + FVector(0, 0, .24f)).GetSafeNormal();
		const FVector Across = FVector::CrossProduct(Direction, Along).GetSafeNormal();
		const float L = (Layer == 0 ? 275.f : (Layer == 1 ? 245.f : (Layer == 2 ? 210.f : 310.f))) * S;
		for (int32 J = 0; J < 44; ++J)
		{
			float U0 = J / 44.f, U1 = (J + 1) / 44.f;
			auto Center = [&](float U)
			{
				return P + Along * ((U - .5f) * 2 * L) +
					Across * (FMath::Sin(U * PI) * (Layer < 2 ? 36.f : -22.f) * S + ((Layer >= 2 ? Layer - 1.f : 0.f) * 22.f * S)) +
					Direction * (Layer * 2.f);
			};
			float W0 = FMath::Pow(FMath::Max(FMath::Sin(U0 * PI), 0.f), .7f) *
				(Layer == 0 ? 30.f : (Layer == 1 ? 2.8f : (Layer == 2 ? 9.f : 1.4f))) * S;
			float W1 = FMath::Pow(FMath::Max(FMath::Sin(U1 * PI), 0.f), .7f) *
				(Layer == 0 ? 30.f : (Layer == 1 ? 2.8f : (Layer == 2 ? 9.f : 1.4f))) * S;
			Quad(Center(U0) - Across * W0, Center(U1) - Across * W1, Center(U1) + Across * W1, Center(U0) + Across * W0, Age,
				Layer == 0 ? 3 : (Layer == 1 ? 5 : (Layer == 2 ? 6 : 7)), U0, U1);
		}
	}
	FRandomStream R(412 + ConfirmedImpacts * 31);
	for (int32 I = 0; I < (bAwakened ? 38 : 26); ++I)
	{
		float A = R.FRandRange(0, 2 * PI), Radius = R.FRandRange(35, 210) * S;
		FVector Along = (Side * FMath::Cos(A) + FVector::UpVector * FMath::Sin(A));
		FVector C = P + Along * Radius + Direction * R.FRandRange(-22, 22);
		FVector T = FVector::CrossProduct(Direction, Along);
		float Len = R.FRandRange(12, 47) * S, Width = R.FRandRange(.7f, 2.8f);
		Quad(C - Along * Len - T * Width, C + Along * Len - T * Width, C + Along * Len + T * Width, C - Along * Len + T * Width,
			Age + .008f * (I % 3), 4);
	}
	// 방향이 있는 먹 조각이 확정된 베기 자리에서 바깥으로 날아감
	FRandomStream Spray(7901 + ConfirmedImpacts * 89);
	for (int32 I = 0; I < (bAwakened ? 30 : 18); ++I)
	{
		FVector Out = (Side * Spray.FRandRange(-1.f, 1.f) + FVector::UpVector * Spray.FRandRange(-.4f, .65f) +
			Direction * Spray.FRandRange(-.22f, .22f))
						  .GetSafeNormal();
		FInkPigmentFlake Flake;
		Flake.Born = Age;
		Flake.Seed = 100 + I;
		Flake.Axis = Out;
		Flake.Origin = P + Out * Spray.FRandRange(8.f, 36.f);
		Flake.Velocity = Out * Spray.FRandRange(430.f, 910.f) * S;
		Flake.Length = Spray.FRandRange(12.f, 34.f) * S;
		Flake.Width = Spray.FRandRange(.8f, 3.f);
		PigmentFlakes.Add(Flake);
	}
	if (ContactSystem)
	{
		auto* N = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ContactSystem, E->GetActorLocation() - FVector(0, 0, 84),
			Direction.Rotation(), FVector(S), true, true, ENCPoolMethod::None, true);
		if (N)
		{
			auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/QPlay/M_HitDust.M_HitDust"));
			auto* DM = UMaterialInstanceDynamic::Create(Base, this);
			DM->SetScalarParameterValue(TEXT("Phase"), 0);
			DM->SetScalarParameterValue(TEXT("Awake"), bAwakened ? 1.f : 0.f);
			N->SetVariableMaterial(TEXT("User.QMaterial"), DM);
			DustMaterials.Add(DM);
			DustBirths.Add(Age);
			FTimerHandle H;
			TWeakObjectPtr<UNiagaraComponent> Weak = N;
			GetWorld()->GetTimerManager().SetTimer(
				H,
				[Weak]()
				{
					if (Weak.IsValid())
					{
						Weak->DestroyComponent();
					}
				},
				.65f, false);
		}
	}
}

void UTGQCombatFX::TickComponent(float Dt, ELevelTick Tick, FActorComponentTickFunction* Fn)
{
	Super::TickComponent(Dt, Tick, Fn);
	if (!Player || !MID || Age < 0)
	{
		return;
	}
	Age += Dt;
	MID->SetScalarParameterValue(TEXT("Clock"), Age);
	for (int32 I = 0; I < DustMaterials.Num(); ++I)
	{
		DustMaterials[I]->SetScalarParameterValue(TEXT("Phase"), Age - DustBirths[I]);
	}
	if (Age < .15f && Echoes.Num() < 3 && Age > .025f + Echoes.Num() * .043f)
	{
		auto* E = NewObject<UPoseableMeshComponent>(Player);
		E->SetSkeletalMesh(Player->GetMesh()->GetSkeletalMeshAsset());
		E->SetWorldTransform(Player->GetMesh()->GetComponentTransform());
		E->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		E->SetCastShadow(false);
		E->RegisterComponent();
		E->CopyPoseFromSkeletalComponent(Player->GetMesh());
		auto* M = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/QPlay/M_QEcho.M_QEcho")), this);
		M->SetScalarParameterValue(TEXT("Phase"), 0);
		M->SetScalarParameterValue(TEXT("Awake"), bAwakened ? 1 : 0);
		for (int32 I = 0; I < E->GetNumMaterials(); ++I)
		{
			E->SetMaterial(I, M);
		}
		Echoes.Add(E);
		EchoMaterials.Add(M);
		EchoBirths.Add(Age);
	}
	for (int32 I = 0; I < Echoes.Num(); ++I)
	{
		float T = Age - EchoBirths[I];
		EchoMaterials[I]->SetScalarParameterValue(TEXT("Phase"), T);
		if (T > .20f && Echoes[I])
		{
			Echoes[I]->DestroyComponent();
			Echoes[I] = nullptr;
		}
	}
	// 궤적은 발도와 빠른 후속 동작에서만 남기고 회수 동작 동안에는 남기지 않음
	if (Age < .57f)
	{
		FVector Base, Tip;
		Blade(Base, Tip);
		const FVector Root = Player->GetActorLocation();
		TravelledCm += FVector::Dist2D(Root, LastRoot);
		const bool bCutWindow = Age < .17f || (Age > .30f && Age < .53f);
		if (bCutWindow)
		{
			FInkBladeSample S;
			S.Base = Base;
			S.Tip = Tip;
			S.Time = Age;
			S.Stroke = Age < .2f ? 0 : 1;
			BladeHistory.Add(S);
			++SwordSamples;
			if (SwordSamples % 2 == 0)
			{
				FRandomStream Rand(5101 + SwordSamples * 79);
				const FVector Tangent = (Tip - LastTip).GetSafeNormal();
				const FVector BladeAxis = (Tip - Base).GetSafeNormal();
				for (int32 K = 0; K < (bAwakened ? 5 : 3); ++K)
				{
					FInkPigmentFlake P;
					P.Born = Age;
					P.Seed = SwordSamples + K;
					P.Axis = (Tangent * .9f + BladeAxis * .1f).GetSafeNormal();
					const float Edge = K == 0 ? .08f : .31f;
					P.Origin = Tip - (Tip - Base) * Edge;
					P.Velocity = Tangent * Rand.FRandRange(170, 420) + BladeAxis * (K == 0 ? 1 : -1) * Rand.FRandRange(50, 130) +
						FVector::UpVector * Rand.FRandRange(-12, 18);
					P.Length = Rand.FRandRange(7.f, 22.f);
					P.Width = Rand.FRandRange(.7f, 2.5f);
					PigmentFlakes.Add(P);
				}
			}
		}
		LastBase = Base;
		LastTip = Tip;
		LastRoot = Root;
	}
	BladeHistory.RemoveAll([&](const FInkBladeSample& S) { return Age - S.Time > (S.Stroke == 0 ? .12f : (bAwakened ? .25f : .21f)); });
	PigmentFlakes.RemoveAll([&](const FInkPigmentFlake& P) { return Age - P.Born > .26f; });
	PressurePulses.RemoveAll([&](const FInkPressurePulse& P) { return Age - P.Born > .30f; });
	PressureMID->SetScalarParameterValue(TEXT("Clock"), Age);
	BrushMID->SetScalarParameterValue(TEXT("Clock"), Age);
	RebuildBrush();
	if (Age < .65f)
	{
		for (auto& Item : Health)
		{
			if (auto* E = Item.Key.Get())
			{
				float H = E->GetHealth();
				if (H < Item.Value - .1f)
				{
					Impact(E);
				}
				Item.Value = H;
			}
		}
	}
	if (bDirty)
	{
		Surface->CreateMeshSection_LinearColor(0, V, Indices, TArray<FVector>(), UV, Meta, TArray<FVector2D>(), TArray<FVector2D>(),
			TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
		bDirty = false;
	}
	if (Age > 1.2f)
	{
		Surface->ClearAllMeshSections();
		BrushSurface->ClearAllMeshSections();
		PressureSurface->ClearAllMeshSections();
		BladeHistory.Reset();
		PressurePulses.Reset();
		Age = -1;
	}
}

void UTGQCombatFX::RebuildBrush()
{
	if (BladeHistory.Num() < 2 && PigmentFlakes.IsEmpty() && PressurePulses.IsEmpty())
	{
		BrushSurface->ClearAllMeshSections();
		PressureSurface->ClearAllMeshSections();
		return;
	}
	TArray<FVector> Points, PressurePoints;
	TArray<FVector2D> Tex, Data, PressureTex, PressureData;
	TArray<int32> Faces, PressureFaces;
	const FVector Eye = UGameplayStatics::GetPlayerCameraManager(this, 0)->GetCameraLocation();
	auto Curve = [](const FVector& A, const FVector& B, const FVector& C, const FVector& D, float T)
	{
		const double U = T, U2 = U * U, U3 = U2 * U;
		return (A * FMath::Pow(1. - U, 3.) + B * (3 * U3 - 6 * U2 + 4) + C * (-3 * U3 + 3 * U2 + 3 * U + 1) + D * U3) / 6.;
	};
	for (int32 Layer = 0; Layer < 6; ++Layer)
	{
		for (int32 I = 0; I < BladeHistory.Num() - 1; ++I)
		{
			const auto& B = BladeHistory[I];
			const auto& C = BladeHistory[I + 1];
			if (B.Stroke != C.Stroke)
			{
				continue;
			}
			int32 First = I, Last = I + 1;
			while (First > 0 && BladeHistory[First - 1].Stroke == B.Stroke)
			{
				--First;
			}
			while (Last + 1 < BladeHistory.Num() && BladeHistory[Last + 1].Stroke == B.Stroke)
			{
				++Last;
			}
			const auto& A = BladeHistory[FMath::Max(I - 1, First)];
			const auto& D = BladeHistory[FMath::Min(I + 2, Last)];
			const float Duration = FMath::Max(BladeHistory[Last].Time - BladeHistory[First].Time, .016f);
			int32 Steps = FMath::Clamp(FMath::CeilToInt(FVector::Dist(B.Tip, C.Tip) / 10.f), 5, 24);
			auto Pair = [&](float T, FVector& Inner, FVector& Outer, float& U, float& Birth)
			{
				const FVector Base = Curve(A.Base, B.Base, C.Base, D.Base, T);
				const FVector Tip = Curve(A.Tip, B.Tip, C.Tip, D.Tip, T);
				const FVector Blade = Tip - Base;
				Birth = FMath::Lerp(B.Time, C.Time, T);
				U = FMath::Clamp((Birth - BladeHistory[First].Time) / Duration, 0.f, 1.f);
				float Pressure = FMath::Pow(FMath::Max(FMath::Sin(PI * U), 0.f), .72f) * (.90f + .10f * FMath::Sin(U * 8.f));
				const FVector Tangent = (Curve(A.Tip, B.Tip, C.Tip, D.Tip, FMath::Min(T + .02f, 1.f)) -
					Curve(A.Tip, B.Tip, C.Tip, D.Tip, FMath::Max(T - .02f, 0.f)))
											.GetSafeNormal();
				FVector Facing = FVector::CrossProduct(Tangent, (Eye - Tip).GetSafeNormal()).GetSafeNormal();
				if (FVector::DotProduct(Facing, Blade) < 0)
				{
					Facing = -Facing;
				}
				const FVector Across = (Blade.GetSafeNormal() * .25f + Facing * .75f).GetSafeNormal();
				const float Outset[6] = {-.12f, .07f, .20f, -.33f, .34f, .09f};
				const float Breadth[6] = {B.Stroke == 0 ? .23f : .40f, .060f, .020f, .085f, .018f, .47f};
				const FVector Center =
					Tip + Blade * Outset[Layer] + Facing * (Layer == 0 ? 0.f : FMath::Sin(U * (7.f + Layer) + Layer) * 9.f * Pressure);
				const float Width = Pressure * Blade.Length() * Breadth[Layer] * (bAwakened ? 1.12f : 1.f);
				Inner = Center - Across * Width;
				Outer = Center + Across * Width;
			};
			for (int32 J = 0; J < Steps; ++J)
			{
				FVector A0, A1, B0, B1;
				float U0, U1, T0, T1;
				Pair(float(J) / Steps, A0, A1, U0, T0);
				Pair(float(J + 1) / Steps, B0, B1, U1, T1);
				auto& Pts = Layer == 5 ? PressurePoints : Points;
				auto& Tx = Layer == 5 ? PressureTex : Tex;
				auto& Dat = Layer == 5 ? PressureData : Data;
				auto& Idx = Layer == 5 ? PressureFaces : Faces;
				int32 N = Pts.Num();
				Pts.Append({A0, B0, B1, A1});
				Tx.Append({FVector2D(U0, 0), FVector2D(U1, 0), FVector2D(U1, 1), FVector2D(U0, 1)});
				Dat.Append({FVector2D(T0, Layer + B.Stroke * 8), FVector2D(T1, Layer + B.Stroke * 8), FVector2D(T1, Layer + B.Stroke * 8),
					FVector2D(T0, Layer + B.Stroke * 8)});
				Idx.Append({N, N + 1, N + 2, N, N + 2, N + 3});
			}
		}
	}
	for (const auto& P : PigmentFlakes)
	{
		const float T = Age - P.Born;
		const FVector Center = P.Origin + P.Velocity * T - FVector::UpVector * (T * T * 50.f);
		const FVector Along = P.Axis * P.Length;
		const FVector Across = FVector::CrossProduct(P.Axis, (Eye - Center).GetSafeNormal()).GetSafeNormal() * P.Width;
		int32 N = Points.Num();
		Points.Append({Center - Along - Across, Center + Along - Across, Center + Along + Across, Center - Along + Across});
		Tex.Append({FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1)});
		for (int32 J = 0; J < 4; ++J)
		{
			Data.Add(FVector2D(P.Born, 32 + P.Seed));
		}
		Faces.Append({N, N + 1, N + 2, N, N + 2, N + 3});
	}
	// 적중 압력파는 체력 감소가 확인됐을 때만 생김
	for (const auto& Pulse : PressurePulses)
	{
		const float T = Age - Pulse.Born;
		const float Expand = 1 - FMath::Exp(-T * 21.f);
		const FVector Side = FVector::CrossProduct(FVector::UpVector, (Eye - Pulse.Origin).GetSafeNormal()).GetSafeNormal();
		const FVector Up = FVector::CrossProduct((Eye - Pulse.Origin).GetSafeNormal(), Side).GetSafeNormal();
		const float Radius = Pulse.Radius * (.22f + .96f * Expand);
		int32 N = PressurePoints.Num();
		PressurePoints.Append({Pulse.Origin - Side * Radius - Up * Radius * .62f, Pulse.Origin + Side * Radius - Up * Radius * .62f,
			Pulse.Origin + Side * Radius + Up * Radius * .62f, Pulse.Origin - Side * Radius + Up * Radius * .62f});
		PressureTex.Append({FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1)});
		for (int32 J = 0; J < 4; ++J)
		{
			PressureData.Add(FVector2D(Pulse.Born, 24));
		}
		PressureFaces.Append({N, N + 1, N + 2, N, N + 2, N + 3});
	}
	if (PressurePoints.IsEmpty())
	{
		PressureSurface->ClearAllMeshSections();
	}
	else
	{
		PressureSurface->CreateMeshSection_LinearColor(0, PressurePoints, PressureFaces, TArray<FVector>(), PressureTex, PressureData,
			TArray<FVector2D>(), TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
	}
	if (Points.IsEmpty())
	{
		BrushSurface->ClearAllMeshSections();
		return;
	}
	BrushSurface->CreateMeshSection_LinearColor(0, Points, Faces, TArray<FVector>(), Tex, Data, TArray<FVector2D>(), TArray<FVector2D>(),
		TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
}

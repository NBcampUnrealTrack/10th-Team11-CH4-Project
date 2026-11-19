// 각성 파이널 연출
#include "CombatFX/TGFinalAttackFX.h"
#include "TGPlayerCharacter.h"
#include "Enemy/EnemyCharacter.h"
#include "UI/TGHUD.h"
#include "UI/TGHUDWidget.h"
#include "UI/TGNoticeWidget.h"
#include "CombatFX/TGFinalInkMesh.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/GameViewportClient.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "AnimNotifies/AnimNotify_PlayMontageNotify.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Paths.h"
#include "UObject/UnrealType.h"
#include "TimerManager.h"

namespace FinalFX
{
	float Ease(float A, float B, float T)
	{
		float X = FMath::Clamp((T - A) / (B - A), 0.f, 1.f);
		return X * X * (3 - 2 * X);
	}

	bool Bool(UObject* O, const TCHAR* N)
	{
		auto* P = FindFProperty<FBoolProperty>(O->GetClass(), N);
		return P && P->GetPropertyValue_InContainer(O);
	}

	void SetBool(UObject* O, const TCHAR* N, bool V)
	{
		if (auto* P = FindFProperty<FBoolProperty>(O->GetClass(), N))
		{
			P->SetPropertyValue_InContainer(O, V);
		}
	}

	void Float(UObject* O, const TCHAR* N, float V)
	{
		if (auto* P = FindFProperty<FFloatProperty>(O->GetClass(), N))
		{
			P->SetPropertyValue_InContainer(O, V);
		}
	}

	void Object(UObject* O, const TCHAR* N, UObject* V)
	{
		if (auto* P = FindFProperty<FObjectPropertyBase>(O->GetClass(), N))
		{
			P->SetObjectPropertyValue_InContainer(O, V);
		}
	}

}

using namespace FinalFX;

UTGFinalAttackFX::UTGFinalAttackFX()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UTGFinalAttackFX::BeginPlay()
{
	Super::BeginPlay();
	Player = Cast<ATGPlayerCharacter>(GetOwner());
	if (!Player)
	{
		return;
	}
	if (bPiercingWave)
	{
		Player->OnPiercingFinalRelease.BindUObject(this, &UTGFinalAttackFX::RequestWave);
	}
	if (bScreenSweep)
	{
		Player->OnFinalTargetLock.BindUObject(this, &UTGFinalAttackFX::LockScreenTargets);
	}
	AddTickPrerequisiteActor(Player);
	AddTickPrerequisiteComponent(Player->GetMesh());
	Controller = Cast<APlayerController>(Player->GetController());
	auto* Seq = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/FinalReview/AS_Final_Iaido_V6.AS_Final_Iaido_V6"));
	if (Seq)
	{
		Montage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Seq, TEXT("DefaultSlot"), .10f, .18f, 1, 1);
#if WITH_EDITORONLY_DATA
		Montage->AnimNotifyTracks.Add(FAnimNotifyTrack(TEXT("FinalImpact"), FLinearColor::White));
#endif
		auto* Notify = NewObject<UAnimNotify_PlayMontageNotify>(Montage);
		if (auto* P = FindFProperty<FNameProperty>(Notify->GetClass(), TEXT("NotifyName")))
		{
			P->SetPropertyValue_InContainer(Notify, TEXT("FinalAttackHit"));
		}
		FAnimNotifyEvent Event;
		Event.Notify = Notify;
		Event.NotifyName = TEXT("FinalAttackHit");
		Event.MontageTickType = EMontageNotifyTickType::BranchingPoint;
		Event.Link(Montage, 2.4f);
		Montage->Notifies.Add(Event);
		Montage->RefreshCacheData();
		Object(Player, TEXT("FinalAttackMontage"), Montage);
		Float(Player, TEXT("FinalAttackDuration"), 5.8f);
		Object(Player, TEXT("FinalAttackSound"),
			LoadObject<USoundBase>(nullptr, TEXT("/Game/FinalReview/WaveV14/S_Final_HiyukiIntro.S_Final_HiyukiIntro")));
	}
	TArray<UStaticMeshComponent*> Parts;
	Player->GetComponents(Parts);
	for (auto* P : Parts)
	{
		if (P->GetName().Contains(TEXT("chinese_sword")))
		{
			Sword = P;
		}
	}
	auto Make = [&](const TCHAR* Name, UMaterialInterface* Material, TObjectPtr<UProceduralMeshComponent>& Mesh,
					TObjectPtr<UMaterialInstanceDynamic>& MID)
	{
		Mesh = NewObject<UProceduralMeshComponent>(Player, Name);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetAbsolute(true, true, true);
		Mesh->RegisterComponent();
		Mesh->SetWorldTransform(FTransform::Identity);
		MID = UMaterialInstanceDynamic::Create(Material, this);
		Mesh->SetMaterial(0, MID);
	};
	if (bGrandCut && !SweptStrokeMaterial)
	{
		SweptStrokeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FinalReview/WaveV16/M_FlameWave.M_FlameWave"));
	}
	if (bGrandCut && !CutPressurePost)
	{
		CutPressurePost = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FinalReview/WaveV20/M_InkCurrent.M_InkCurrent"));
	}
	const TCHAR* InkPath =
		bPiercingWave ? TEXT("/Game/FinalReview/WaveV11/M_WaveInk.M_WaveInk") : TEXT("/Game/FinalReview/M_Final_Ink_V10.M_Final_Ink_V10");
	auto* SurfaceMaterial = BrushCutMaterial.Get();
	if (SweptStrokeMaterial)
	{
		SurfaceMaterial = SweptStrokeMaterial.Get();
	}
	if (!SurfaceMaterial)
	{
		SurfaceMaterial = LayeredCutMaterial.Get();
	}
	if (!SurfaceMaterial)
	{
		SurfaceMaterial =
			LoadObject<UMaterialInterface>(nullptr, bGrandCut ? TEXT("/Game/FinalReview/WaveV12/M_GrandInk.M_GrandInk") : InkPath);
	}
	Make(TEXT("Final_InkWorld"), SurfaceMaterial, Surface, InkMID);
	Make(TEXT("Final_AirFolds"),
		LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FinalReview/M_Final_Pressure_V10.M_Final_Pressure_V10")), Pressure,
		PressureMID);
	Post = NewObject<UPostProcessComponent>(Player, TEXT("Final_CinematicPost"));
	Post->bUnbound = true;
	Post->Priority = 250;
	Post->bEnabled = false;
	Post->RegisterComponent();
	UMaterialInterface* PostMaterial = CutPressurePost.Get();
	if (!PostMaterial)
	{
		PostMaterial = LoadObject<UMaterialInterface>(nullptr,
			bPiercingWave ? TEXT("/Game/FinalReview/WaveV11/M_WavePost.M_WavePost")
						  : TEXT("/Game/FinalReview/M_Final_Post_V10.M_Final_Post_V10"));
	}
	PostMID = UMaterialInstanceDynamic::Create(PostMaterial, this);
	Post->Settings.AddBlendable(PostMID, 1);
	BladeLight = NewObject<UPointLightComponent>(Player, TEXT("Final_BladeBounce"));
	BladeLight->SetMobility(EComponentMobility::Movable);
	BladeLight->SetCastShadows(false);
	BladeLight->SetIntensity(0);
	BladeLight->SetAttenuationRadius(360);
	BladeLight->RegisterComponent();
	Petal = NewObject<UNiagaraComponent>(Player, TEXT("Final_HeldPetal"));
	Petal->SetAsset(
		LoadObject<UNiagaraSystem>(nullptr, TEXT("/TGQDrawFX/Awakening/Niagara/NS_SingleCherryPetal_V6.NS_SingleCherryPetal_V6")));
	Petal->SetAutoActivate(false);
	Petal->RegisterComponent();
	Petal->SetVisibility(false);
	PetalMID = UMaterialInstanceDynamic::Create(
		LoadObject<UMaterialInterface>(nullptr, TEXT("/TGQDrawFX/Awakening/Materials/M_CherryPetal_V6.M_CherryPetal_V6")), this);
	Petal->SetVariableMaterial(TEXT("User.QMaterial"), PetalMID);
}

void UTGFinalAttackFX::PrimeAwakened()
{
	if (Post)
	{
		Post->bEnabled = true;
		PostMID->SetScalarParameterValue(TEXT("SequenceTime"), -1);
	}
}

void UTGFinalAttackFX::Blade(FVector& Base, FVector& Tip) const
{
	Base = Player->GetMesh()->GetSocketLocation(TEXT("hand_r"));
	Tip = Base + FVector::UpVector * 100;
	if (Sword && Sword->GetStaticMesh())
	{
		const FBox B = Sword->GetStaticMesh()->GetBoundingBox();
		FVector A = B.GetCenter(), C = A, E = B.GetSize();
		int32 Axis = E.X > E.Y ? (E.X > E.Z ? 0 : 2) : (E.Y > E.Z ? 1 : 2);
		A[Axis] = B.Min[Axis];
		C[Axis] = B.Max[Axis];
		A = Sword->GetComponentTransform().TransformPosition(A);
		C = Sword->GetComponentTransform().TransformPosition(C);
		Tip = FVector::DistSquared(A, Base) > FVector::DistSquared(C, Base) ? A : C;
	}
}

void UTGFinalAttackFX::Start()
{
	bCameraOnly = false;
	Stencils.Reset();
	auto Protect = [&](UPrimitiveComponent* Part, int Value)
	{
		if (!Part)
		{
			return;
		}
		Stencils.Add({Part, Part->bRenderCustomDepth != 0, Part->CustomDepthStencilValue});
		Part->SetRenderCustomDepth(true);
		Part->SetCustomDepthStencilValue(Value);
	};
	TArray<UPrimitiveComponent*> Parts;
	Player->GetComponents(Parts);
	for (auto* Part : Parts)
	{
		if (Part != Surface && Part != Pressure && Part != Petal)
		{
			Protect(Part, 7);
		}
	}
	for (TActorIterator<AEnemyCharacter> It(GetWorld()); It; ++It)
	{
		Protect(It->GetMesh(), 8);
	}
	Surface->SetRenderCustomDepth(false);

	bWaveRequested = false;
	bWaveReleased = false;
	LastTravel = 0;
	Pierced.Reset();
	WaveContacts.Reset();
	bPlaying = true;
	bFinished = false;
	bHUDHidden = false;
	Age = 0;
	ConfirmedHits = 0;
	IntakeActive = 0;
	IntakeAbsorbed = 0;
	Intake.Reset();
	Intake.SetNum(0);
	BladeSamples.Reset();
	Hits.Reset();
	Health.Reset();
	DeathMaterials.Reset();
	DeathTimes.Reset();
	for (TActorIterator<AEnemyCharacter> It(GetWorld()); It; ++It)
	{
		Health.Add(*It, It->GetHealth());
	}
	Origin = Player->GetActorLocation() - FVector(0, 0, 92);
	Forward = Player->GetActorForwardVector();
	Right = Player->GetActorRightVector();
	if (bGroundSeal)
	{
		const auto& Floor = Player->GetCharacterMovement()->CurrentFloor;
		const bool bGrounded = Floor.IsWalkableFloor();
		const FVector FloorNormal = bGrounded ? Floor.HitResult.ImpactNormal.GetSafeNormal() : FVector::UpVector;
		const FVector Contact = bGrounded ? FVector::PointPlaneProject(Origin, Floor.HitResult.ImpactPoint, FloorNormal) : Origin;
		PostMID->SetVectorParameterValue(TEXT("GroundCenter"), FLinearColor(Contact));
		PostMID->SetVectorParameterValue(TEXT("GroundNormal"), FLinearColor(bGrounded ? FloorNormal : FVector::ZeroVector));
		UE_LOG(LogTemp, Display, TEXT("FINAL_SEAL_FLOOR valid=%d center=%s normal=%s"), bGrounded, *Contact.ToString(),
			*FloorNormal.ToString());
	}
	PreviousView = Controller->GetViewTarget();
	SavedEye = Controller->PlayerCameraManager->GetCameraLocation();
	SavedRotation = Controller->PlayerCameraManager->GetCameraRotation();
	SavedFOV = Controller->PlayerCameraManager->GetFOVAngle();
	Camera = GetWorld()->SpawnActor<ACameraActor>(SavedEye, SavedRotation);
	Camera->GetCameraComponent()->SetFieldOfView(SavedFOV);
	Controller->SetViewTarget(Camera);
	Controller->SetIgnoreMoveInput(true);
	Controller->SetIgnoreLookInput(true);
	Player->GetCharacterMovement()->StopMovementImmediately();
	Post->bEnabled = !bCameraOnly;
	Petal->SetForceSolo(true);
	Petal->SetAgeUpdateMode(ENiagaraAgeUpdateMode::DesiredAge);
	Petal->SetSeekDelta(1.f / 60);
	Petal->Activate(true);
	UE_LOG(LogTemp, Display, TEXT("FINAL_PRESENTATION_BEGIN full=5.8 hit_notify=2.4"));
}

void UTGFinalAttackFX::Stop()
{
	for (auto& Entry : Stencils)
	{
		if (auto* Part = Entry.Part.Get())
		{
			Part->SetRenderCustomDepth(Entry.bEnabled);
			Part->SetCustomDepthStencilValue(Entry.Value);
		}
	}
	Stencils.Reset();
	if (InkBackgroundCapture)
	{
		InkBackgroundCapture->DestroyComponent();
		InkBackgroundCapture = nullptr;
	}
	InkBackgroundTarget = nullptr;
	PostMID->SetScalarParameterValue(TEXT("BackgroundReady"), 0);
	bPlaying = false;
	bFinished = true;
	Controller->SetViewTarget(PreviousView);
	Controller->SetIgnoreMoveInput(false);
	Controller->SetIgnoreLookInput(false);
	if (Camera)
	{
		Camera->Destroy();
	}
	Camera = nullptr;
	if (auto* HUD = Cast<ATGHUD>(Controller->GetHUD()))
	{
		if (auto* Widget = HUD->GetHUDWidget())
		{
			Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
	Post->bEnabled = false;
	BladeLight->SetIntensity(0);
	Petal->SetVisibility(false);
	Petal->Deactivate();
	Surface->ClearAllMeshSections();
	Pressure->ClearAllMeshSections();
	UE_LOG(LogTemp, Display, TEXT("FINAL_PRESENTATION_END hits=%d max_mesh_ms=%.3f"), ConfirmedHits, MaximumBuildMs);
}

void UTGFinalAttackFX::AnimateCamera()
{
	const float T = Age;
	const FVector Up = FVector::UpVector;
	FVector Eye = SavedEye, Look;
	float FOV = SavedFOV;
	// 컷 구성: 정면 예비 동작 → 칼 평면을 낮게 비스듬히 보는 시점 → 적 쪽 여파, 카메라 경로는 끊기지 않고 이어짐
	const FVector Front = Origin + Forward * 210 - Right * 250 + Up * 85;
	const FVector Settle = Origin + Forward * 195 - Right * 280 + Up * 90;
	const FVector Side = bScreenSweep ? Origin - Forward * 915 - Right * 470 + Up * 268 : Origin - Forward * 180 - Right * 480 + Up * 80;
	const FVector Pass = bScreenSweep
		? Origin - Forward * 1040 - Right * 480 + Up * 310
		: (bPiercingWave ? Origin - Forward * 130 - Right * 685 + Up * 158 : Origin - Forward * 350 - Right * 540 + Up * 135);
	const FVector Result = bScreenSweep
		? Origin - Forward * 1020 - Right * 420 + Up * 330
		: (bPiercingWave ? Origin - Forward * 210 - Right * 775 + Up * 202 : Origin - Forward * 550 - Right * 600 + Up * 225);
	const FVector CloseLook = Origin + Forward * 5 - Right * 5 + Up * 112;

	struct FKnot
	{
		float Time;
		FVector Pos, Look;
		float Fov;
	};

	const FKnot Keys[] = {{.12f, SavedEye, SavedEye + SavedRotation.Vector() * 450, SavedFOV},
		{.44f, Origin - Forward * 90 - Right * 400 + Up * 115, CloseLook, 58.f}, {.82f, Front, CloseLook, 48.f},
		{1.55f, Settle, CloseLook, 49.f}, {2.25f, Side, Origin + Forward * 240 + Up * 95, bScreenSweep ? 79.f : 72.f},
		{2.60f, Pass, Origin + Forward * (bPiercingWave ? 350 : 300) + Up * 95, bScreenSweep ? 78.f : 67.f},
		{3.15f, Result, Origin + Forward * (bPiercingWave ? 405 : 320) + Up * 100, bScreenSweep ? 76.f : 64.f},
		{4.70f, Result + Right * 25, Origin + Forward * (bPiercingWave ? 405 : 320) + Up * 100, bScreenSweep ? 76.f : 64.f},
		{5.76f, SavedEye, SavedEye + SavedRotation.Vector() * 450, SavedFOV}};
	constexpr int Count = UE_ARRAY_COUNT(Keys);
	auto Velocity = [&](int I, bool bIsLook)
	{
		if (I == 0 || I == Count - 1)
		{
			return FVector::ZeroVector;
		}
		FVector A = bIsLook ? Keys[I - 1].Look : Keys[I - 1].Pos, B = bIsLook ? Keys[I + 1].Look : Keys[I + 1].Pos;
		return (B - A) / (Keys[I + 1].Time - Keys[I - 1].Time) * .52f;
	};
	auto Hermite = [](FVector A, FVector B, FVector VA, FVector VB, float U, float Duration)
	{
		float X = FMath::Clamp(U, 0.f, 1.f), X2 = X * X, X3 = X2 * X;
		return A * (2 * X3 - 3 * X2 + 1) + VA * Duration * (X3 - 2 * X2 + X) + B * (-2 * X3 + 3 * X2) + VB * Duration * (X3 - X2);
	};
	int I = 0;
	while (I < Count - 2 && T > Keys[I + 1].Time)
	{
		++I;
	}
	const auto& A = Keys[I];
	const auto& B = Keys[I + 1];
	float Duration = B.Time - A.Time, U = FMath::Clamp((T - A.Time) / Duration, 0.f, 1.f);
	Eye = Hermite(A.Pos, B.Pos, Velocity(I, false), Velocity(I + 1, false), U, Duration);
	Look = Hermite(A.Look, B.Look, Velocity(I, true), Velocity(I + 1, true), U, Duration);
	FOV = FMath::Lerp(A.Fov, B.Fov, U * U * (3 - 2 * U));
	if (bGrandCut)
	{
		// 베기가 화면을 가로지른 뒤에 카메라를 전장 쪽으로 돌림
		const float Hold = Ease(2.15f, 2.42f, T) * (1 - Ease(2.98f, 3.42f, T));
		Eye += Forward * (45.f * Hold) - Right * (12.f * Hold) - Up * (23.f * Hold);
		Look -= Forward * (5.f * Hold);
		FOV -= 1.2f * Hold;
		const float Recoil = FMath::Max(0.f, T - 2.41666f);
		const float Impulse = (1 - FMath::Exp(-Recoil * 65.f)) * FMath::Exp(-Recoil * 12.f);
		Eye += (-Right * 25.f + Up * 7.f) * Impulse;
	}
	// 적중 흔들림은 변위 0에서 시작해 칼 모양이 흐려지지 않게 함
	if (T >= 2.4f && T < 2.7f)
	{
		float D = T - 2.4f, Shake = FMath::Exp(-D * 23) * 4;
		Eye += Right * FMath::Sin(D * 90) * Shake + Up * FMath::Sin(D * 71) * Shake * .6f;
	}
	if (bGroundSeal)
	{
		const float ShowFloor = Ease(.30f, .92f, T) * (1.f - Ease(1.58f, 2.25f, T));
		Eye += ((Eye - Origin).GetSafeNormal2D() * 158.f + Up * 198.f) * ShowFloor;
		Look = FMath::Lerp(Look, Origin + Forward * 12.f + Up * 37.f, ShowFloor);
		FOV += 5.f * ShowFloor;
	}
	Camera->SetActorLocation(Eye);
	Camera->SetActorRotation((Look - Eye).Rotation());
	Camera->GetCameraComponent()->SetFieldOfView(FOV);
	FVector ChargeBase, ChargeTip;
	Blade(ChargeBase, ChargeTip);
	BladeLight->SetWorldLocation(ChargeBase + Forward * 75 - Right * 100 + Up * 65);
	BladeLight->SetIntensity((bCameraOnly ? 0.f : 14000.f) * Ease(.25f, .7f, VisualTime) * (1 - Ease(1.30f, 1.4f, VisualTime)));
	Petal->SetWorldLocation(Player->GetMesh()->GetSocketLocation(TEXT("head")) + Forward * 30 + Right * 14 +
		Up * (12 + 8 * (1 - Ease(.8f, 1.12f, VisualTime))));
	Petal->SetWorldRotation(FRotator(15, 20, 45));
	Petal->SetWorldScale3D(FVector(2.3f));
	Petal->SetDesiredAge(FMath::Clamp(VisualTime - .65f, .03f, .47f));
	Petal->SetVisibility(false);
	PetalMID->SetScalarParameterValue(TEXT("PetalVisibility"), 1);
	if (!bHUDHidden && VisualTime > .04f)
	{
		if (auto* HUD = Cast<ATGHUD>(Controller->GetHUD()))
		{
			if (auto* Widget = HUD->GetHUDWidget())
			{
				Widget->SetVisibility(ESlateVisibility::Hidden);
			}
		}
		bHUDHidden = true;
	}
	if (bHUDHidden && VisualTime > 3.85f)
	{
		if (auto* HUD = Cast<ATGHUD>(Controller->GetHUD()))
		{
			if (auto* Widget = HUD->GetHUDWidget())
			{
				Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
		}
		bHUDHidden = false;
	}
}

void UTGFinalAttackFX::Rebuild()
{
	const double Begin = FPlatformTime::Seconds();
	FMesh M, P;
	FVector Base, Tip;
	Blade(Base, Tip);
	const FVector Up = FVector::UpVector;
	// R 각성의 맑은 먹 흐름 필드는 복제한 후처리 머티리얼이 실제 칼날에 붙여 그림
	// 그래서 여기서는 반복되는 조각 띠 메시를 만들지 않음
	IntakeActive = 0;
	IntakeAbsorbed = 0;
	if (bCameraOnly)
	{
		Surface->ClearAllMeshSections();
		Pressure->ClearAllMeshSections();
		CurrentVertices = 0;
		return;
	}
	if (Age > .55f && Age < 2.415f)
	{
		const FVector Axis = (Tip - Base).GetSafeNormal(), Anchor = FMath::Lerp(Base, Tip, .5f);
		const FVector Side = FVector::CrossProduct(Axis, (Camera->GetActorLocation() - Anchor).GetSafeNormal()).GetSafeNormal();
		const float Lock = Ease(2.10f, 2.32f, Age), Charge = Ease(.65f, 2.30f, Age);
		const FVector Root = FMath::Lerp(Base, Tip, .13f), End = FMath::Lerp(Base, Tip, .60f + .40f * Charge);
		const float Width = (4.f + Charge * 5.f) * (1 - Lock * .48f);
		for (int K = 0; K < 64; ++K)
		{
			float U0 = K / 64.f, U1 = (K + 1) / 64.f;
			M.Quad(FMath::Lerp(Root, End, U0) - Side * Width, FMath::Lerp(Root, End, U1) - Side * Width,
				FMath::Lerp(Root, End, U1) + Side * Width, FMath::Lerp(Root, End, U0) + Side * Width, 0, 8.25f, U0, U1);
		}
	}
	if (VisualTime >= 1.38f && VisualTime < 1.49f)
	{
		BladeSamples.Add({Base + (Tip - Base) * .22f, Base + (Tip - Base) * 1.35f, VisualTime});
	}
	// 샘플한 칼 자세 사이를 3차 곡선(캣멀롬)으로 이어 꺾인 모서리가 생기지 않게 함
	for (int J = 1; J < BladeSamples.Num(); ++J)
	{
		const auto& A = BladeSamples[J - 1];
		const auto& B = BladeSamples[J];
		if (VisualTime - A.Time > .095f)
		{
			continue;
		}
		auto Curve = [&](float U, bool bIsTip)
		{
			auto Pos = [&](int I)
			{
				const auto& S = BladeSamples[FMath::Clamp(I, 0, BladeSamples.Num() - 1)];
				return bIsTip ? S.Tip : S.Base;
			};
			FVector P0 = Pos(J - 2), P1 = Pos(J - 1), P2 = Pos(J), P3 = Pos(J + 1);
			return .5f * ((2 * P1) + (-P0 + P2) * U + (2 * P0 - 5 * P1 + 4 * P2 - P3) * U * U + (-P0 + 3 * P1 - 3 * P2 + P3) * U * U * U);
		};
		for (int K = 0; K < 8; ++K)
		{
			float U0 = K / 8.f, U1 = (K + 1) / 8.f, V0 = (J - 1 + U0) / (BladeSamples.Num() - 1),
				  V1 = (J - 1 + U1) / (BladeSamples.Num() - 1);
			M.Quad(Curve(U0, false), Curve(U1, false), Curve(U1, true), Curve(U0, true), FMath::Lerp(A.Time, B.Time, (U0 + U1) * .5f),
				9.25f, V0, V1);
		}
	}
	const float D = VisualTime - 1.4f;
	if (bPiercingWave)
	{
		BuildPiercingWave(M);
	}
	if (!bPiercingWave && D >= 0 && D < 1.65f)
	{
		const float Expand = 1 - FMath::Exp(-D * 60), Travel = 80 + FMath::Min(D, .30f) * 6000;
		// 진한 주 칼날과 검은 뒤흔적이 같은 일격 시점에 생김 (가는 테두리용 L==2 값은 2겹 루프라 쓰이지 않음)
		for (int Layer = 0; Layer < 2; ++Layer)
		{
			int L = Layer == 0 ? 1 : (Layer == 1 ? 0 : 2);
			const float Length = (980 - L * 35) * (0.34f + .66f * Expand), Width = L == 0 ? 42.f : (L == 1 ? 62.f : 1.6f);
			FVector Center = Origin + Forward * (Travel + (L == 1 ? 35.f : 0.f)) + Up * (100 + (L == 1 ? -7.f : 0.f));
			auto C = [&](float U)
			{
				float X = (U - .5f) * 2;
				return Center + Right * (X * Length) + Forward * (FMath::Sin(U * PI) * 160) +
					Up * (X * 45 + FMath::Sin(U * PI) * 14 + (L == 2 ? 22.f : 0.f));
			};
			for (int K = 0; K < 128; ++K)
			{
				float U0 = K / 128.f, U1 = (K + 1) / 128.f;
				auto Edge = [&](float U, float Sign)
				{
					float Profile = FMath::Pow(FMath::Max(FMath::Sin(U * PI), 0.f), .76f);
					float Broken = .88f + .06f * FMath::Sin(U * 49 + Sign * 3) + .045f * FMath::Sin(U * 113 + Sign * 7);
					return C(U) + Up * Sign * Profile * Width * Broken;
				};
				M.Quad(Edge(U0, -1), Edge(U1, -1), Edge(U1, 1), Edge(U0, 1), 1.4f, L == 0 ? 1.25f : (L == 1 ? 2.25f : 3.25f), U0, U1);
			}
		}
		// 지나가는 전선 뒤에 잠깐 머무는 갈라진 마른 붓 자국을 남김
		if (D < .30f)
		{
			for (int J = 0; J < 1; ++J)
			{
				FVector Center = Origin + Forward * (240 + D * 800) + Up * (112 + (J ? 14.f : -11.f));
				for (int K = 0; K < 96; ++K)
				{
					float U0 = K / 96.f, U1 = (K + 1) / 96.f;
					auto C = [&](float U)
					{
						float X = (U - .5f) * 2;
						return Center + Right * (X * (900 - J * 100) * (.34f + .66f * Expand)) +
							Forward * FMath::Sin(U * PI) * (130 + J * 20) + Up * (X * 42 + FMath::Sin(U * 13 + J) * 4);
					};
					float Width = (J ? 22.f : 32.f) * (1 - .4f * Ease(.10f, .40f, D));
					M.Quad(C(U0) - Up * Width, C(U1) - Up * Width, C(U1) + Up * Width, C(U0) + Up * Width, 1.4f, 13.25f, U0, U1);
				}
			}
		}
		// 고르지 않게 찢긴 붓털이 같은 베기의 양쪽 가장자리에서 벗겨져 나감
		for (int J = 0; J < 36; ++J)
		{
			float Seed = FMath::Frac(J * .6180339f), U = .07f + .86f * Seed, Side = J % 2 ? 1.f : -1.f;
			float Born = 1.4f + (J % 5) * .004f, A = VisualTime - Born;
			if (A < 0 || A > .42f)
			{
				continue;
			}
			float Peel = Ease(.025f, .16f, A), X = (U - .5f) * 2, Span = 980 * (.34f + .66f * Expand),
				  Profile = FMath::Pow(FMath::Sin(U * PI), .76f);
			FVector At = Origin + Forward * (Travel + FMath::Sin(U * PI) * 160 - A * (450 + Seed * 900)) + Right * (X * Span) +
				Up * (115 + X * 45 + FMath::Sin(U * PI) * 35 + Side * (Profile * 34 + Peel * (14 + Seed * 70)));
			FVector Along = (Right + Up * .055f).GetSafeNormal(), Across = (Up + Forward * .16f).GetSafeNormal();
			float Len = 30 + Seed * 115, Wide = (1 + Seed * 3) * (1 - Peel * .45f);
			for (int K = 0; K < 5; ++K)
			{
				float V0 = K / 5.f, V1 = (K + 1) / 5.f;
				auto C = [&](float V) { return At + Along * (V - .5f) * Len + Across * FMath::Sin(V * PI) * Side * (4 + Peel * 13); };
				float W0 = FMath::Sin(V0 * PI) * Wide, W1 = FMath::Sin(V1 * PI) * Wide;
				M.Quad(C(V0) - Across * W0, C(V1) - Across * W1, C(V1) + Across * W1, C(V0) + Across * W0, Born, 10.25f,
					U + (V0 - .5f) * .1f, U + (V1 - .5f) * .1f);
			}
		}
		// 안료 파편은 폭발처럼 사방으로 퍼지지 않고 지나가는 베기를 따라감
		for (int J = 0; J < 36; ++J)
		{
			float Seed = FMath::Frac(J * .6180339f), Born = 1.4f + (J % 4) * .004f, A = VisualTime - Born;
			if (A < 0 || A > .52f)
			{
				continue;
			}
			float Sign = J % 2 ? 1.f : -1.f;
			FVector Velocity =
				Right * Sign * (280 + Seed * 900) + Forward * (1300 + (J % 5) * 190) + Up * (80 + FMath::Sin(J * 1.4f) * 180);
			FVector At = Origin + Forward * (110 + (J % 9) * 28) + Up * (100 + (J % 11) * 10) + Right * (Sign * (J % 7) * 20) +
				Velocity * A - Up * (140 * A * A);
			FVector Along = Velocity.GetSafeNormal(),
					Across = FVector::CrossProduct(Along, (Camera->GetActorLocation() - At).GetSafeNormal()).GetSafeNormal();
			float Len = (22 + Seed * 85) * (1 - A), Wide = 1.2f + Seed * 4.7f;
			M.Quad(At - Along * Len - Across * Wide, At + Along * Len - Across * Wide, At + Along * Len + Across * Wide,
				At - Along * Len + Across * Wide, Born, 5.25f);
		}
		if (false)
		{
			FVector Center = Origin + Forward * (180 + D * 4900) + Up * 130;
			FVector Side = Right * (460 + Expand * 450), Vert = Up * (235 + Expand * 150);
			P.Quad(Center - Side - Vert, Center + Side - Vert, Center + Side + Vert, Center - Side + Vert, 1.4f, 20);
		}
		for (int J = 0; J < 36; ++J)
		{
			float U0 = J / 60.f, U1 = (J + 1) / 60.f;
			auto C = [&](float U) { return Origin + Forward * (80 + U * 1250) + Right * (FMath::Sin(U * 4) * 22) + Up * 2; };
			float W = 8 * FMath::Sin((U0 + .02f) * PI);
			M.Quad(C(U0) - Right * W, C(U1) - Right * W, C(U1) + Right * W, C(U0) + Right * W, 1.4f, 4.25f, U0, U1);
		}
	}
	for (const auto& Hit : Hits)
	{
		float DHit = VisualTime - Hit.Time;
		if (DHit < 0 || DHit > 2.1f)
		{
			continue;
		}
		for (int J = 0; J < 12; ++J)
		{
			float Born = Hit.Time + (J % 3) * .018f, A = VisualTime - Born;
			if (A < 0 || A > .7f)
			{
				continue;
			}
			float Phase = J * 2.39996f;
			FVector V = Right * FMath::Cos(Phase) * (55 + (J % 4) * 14) + Forward * (160 + (J % 3) * 35) + Up * (25 + (J % 3) * 15);
			FVector C = Hit.Position + V * A - Up * A * A * 70;
			FVector Axis = V.GetSafeNormal(),
					Side = FVector::CrossProduct(Axis, (Camera->GetActorLocation() - C).GetSafeNormal()).GetSafeNormal();
			float L = (7 + (J % 5) * 3) * (1 - Ease(.15f, .7f, A)), W = .5f + (J % 3) * .3f;
			M.Quad(C - Axis * L - Side * W, C + Axis * L - Side * W, C + Axis * L + Side * W, C - Axis * L + Side * W, Born, 6.25f);
		}
		FVector Ground = Hit.Position;
		Ground.Z = Origin.Z + 2;
		M.Quad(Ground - Forward * 88 - Right * 72, Ground + Forward * 88 - Right * 72, Ground + Forward * 88 + Right * 72,
			Ground - Forward * 88 + Right * 72, Hit.Time, 7.25f);
	}
	M.Build(Surface);
	P.Build(Pressure);
	CurrentVertices = M.V.Num() + P.V.Num();
	MaximumBuildMs = FMath::Max(MaximumBuildMs, float((FPlatformTime::Seconds() - Begin) * 1000));
}

void UTGFinalAttackFX::UpdateInkBackground()
{
	if (!Camera || !PostMID || bCameraOnly)
	{
		return;
	}
	constexpr float Overscan = 1.25f;
	if (!InkBackgroundCapture)
	{
		int32 Width = 1920, Height = 1080;
		Controller->GetViewportSize(Width, Height);
		InkBackgroundTarget = NewObject<UTextureRenderTarget2D>(this);
		InkBackgroundTarget->RenderTargetFormat = RTF_RGBA16f;
		InkBackgroundTarget->ClearColor = FLinearColor::Black;
		InkBackgroundTarget->bAutoGenerateMips = false;
		InkBackgroundTarget->InitAutoFormat(
			FMath::Max(16, FMath::RoundToInt(Width * Overscan)), FMath::Max(16, FMath::RoundToInt(Height * Overscan)));
		InkBackgroundTarget->UpdateResourceImmediate(true);
		InkBackgroundCapture = NewObject<USceneCaptureComponent2D>(Player, TEXT("Final_CleanBackground_V10"));
		InkBackgroundCapture->bCaptureEveryFrame = false;
		InkBackgroundCapture->bCaptureOnMovement = false;
		InkBackgroundCapture->bAlwaysPersistRenderingState = true;
		InkBackgroundCapture->CaptureSource = SCS_FinalToneCurveHDR;
		InkBackgroundCapture->TextureTarget = InkBackgroundTarget;
		InkBackgroundCapture->RegisterComponent();
		InkBackgroundCapture->ShowFlags.SetPostProcessMaterial(false);
		InkBackgroundCapture->ShowFlags.SetMotionBlur(false);
		PostMID->SetTextureParameterValue(TEXT("BackgroundScene"), InkBackgroundTarget);
		PostMID->SetScalarParameterValue(TEXT("BackgroundOverscan"), Overscan);
	}
	InkBackgroundCapture->HiddenActors.Reset();
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		InkBackgroundCapture->HiddenActors.Add(*It);
	}
	InkBackgroundCapture->SetWorldLocationAndRotation(Camera->GetActorLocation(), Camera->GetActorRotation());
	InkBackgroundCapture->FOVAngle = FMath::RadiansToDegrees(FMath::Atan(
										 FMath::Tan(FMath::DegreesToRadians(Camera->GetCameraComponent()->FieldOfView * .5f)) * Overscan)) *
		2.f;
	const bool bWasEnabled = Post->bEnabled;
	Post->bEnabled = false;
	InkBackgroundCapture->CaptureScene();
	Post->bEnabled = bWasEnabled;
	PostMID->SetScalarParameterValue(TEXT("BackgroundReady"), 1.f);
}

void UTGFinalAttackFX::TickComponent(float Dt, ELevelTick Tick, FActorComponentTickFunction* Fn)
{
	Super::TickComponent(Dt, Tick, Fn);
	if (!Player || !Controller || !Montage)
	{
		return;
	}
	const bool bFinalState = Bool(Player, TEXT("bIsFinalAttacking"));
	if (!bPlaying && !bPreviousFinalState && bFinalState)
	{
		Start();
	}
	bPreviousFinalState = bFinalState;
	if (!bPlaying)
	{
		return;
	}
	if (auto* Anim = Player->GetMesh()->GetAnimInstance())
	{
		float Pos = Anim->Montage_GetPosition(Montage);
		Age = FMath::Max(Age + Dt, Pos);
	}
	else
	{
		Age += Dt;
	}
	if (bCameraOnly)
	{
		Post->bEnabled = false;
	}
	if (Age < .55f)
	{
		VisualTime = Age / .55f * .36f;
	}
	else if (Age < 1.8f)
	{
		VisualTime = .36f + (Age - .55f) / 1.25f * .76f;
	}
	else if (Age < 2.35f)
	{
		VisualTime = 1.12f + (Age - 1.8f) / .55f * .23f;
	}
	else if (Age < 3.2f)
	{
		VisualTime = Age - 1;
	}
	else if (Age < 5.05f)
	{
		VisualTime = 2.2f + (Age - 3.2f) / 1.85f * 1.3f;
	}
	else
	{
		VisualTime = 3.5f + (Age - 5.05f) / .75f * .7f;
	}
	AnimateCamera();
	InkMID->SetScalarParameterValue(TEXT("Clock"), VisualTime);
	PressureMID->SetScalarParameterValue(TEXT("Clock"), VisualTime);
	PostMID->SetScalarParameterValue(TEXT("SequenceTime"), Age);
	FVector GatherBase, GatherTip;
	Blade(GatherBase, GatherTip);
	FVector Anchor = FMath::Lerp(GatherBase, GatherTip, .55f);
	if (bScreenSweep && !bWaveReleased)
	{
		// 화면 접힘 기준점은 검기가 발사돼 고정되기 전까지 움직이는 칼끝을 따라감
		PostMID->SetVectorParameterValue(TEXT("FoldOrigin"), FLinearColor(GatherTip));
		PostMID->SetVectorParameterValue(TEXT("FoldRight"), FLinearColor(Right));
		PostMID->SetVectorParameterValue(TEXT("FoldForward"), FLinearColor(Forward));
	}
	FVector Axis = (GatherTip - GatherBase).GetSafeNormal2D();
	if (Axis.IsNearlyZero())
	{
		Axis = Right;
	}
	FVector Across = FVector::CrossProduct(FVector::UpVector, Axis).GetSafeNormal();
	if (Age < 2.30f)
	{
		FieldAnchor = Anchor;
		FieldAxis = Axis;
		FieldAcross = Across;
	}
	else
	{
		Anchor = FieldAnchor;
		Axis = FieldAxis;
		Across = FieldAcross;
	}
	PostMID->SetVectorParameterValue(TEXT("AwakenOrigin"), FLinearColor(Anchor - FVector::UpVector * 140 - Across * 12));
	PostMID->SetVectorParameterValue(TEXT("VolumeRight"), FLinearColor(Axis));
	PostMID->SetVectorParameterValue(TEXT("VolumeForward"), FLinearColor(Across));
	PostMID->SetVectorParameterValue(TEXT("HandWorld"), FLinearColor(GatherBase));
	PostMID->SetVectorParameterValue(TEXT("ElbowWorld"), FLinearColor(Player->GetMesh()->GetSocketLocation(TEXT("lowerarm_r"))));
	PostMID->SetVectorParameterValue(TEXT("CoreWorld"), FLinearColor(Anchor));
	PostMID->SetVectorParameterValue(TEXT("CameraWorld"), FLinearColor(Camera->GetActorLocation()));
	if (Age > .40f && Age < (CutPressurePost ? 3.28f : 2.95f))
	{
		UpdateInkBackground();
	}
	if (bPiercingWave)
	{
		TickPiercingWave();
	}
	if (bFlameWave && bWaveReleased && !bCameraOnly)
	{
		const float Flight = Age - ReleaseAge;
		BladeLight->SetWorldLocation(WavePoint(LastTravel, 0.f) + FVector::UpVector * 95.f);
		BladeLight->SetIntensity(51000.f * (1.f - FMath::SmoothStep(.13f, .39f, Flight)));
	}
	if (CutPressurePost && bWaveReleased)
	{
		const FVector Front = WavePoint(LastTravel, 0);
		const FVector Tail = WavePoint(FMath::Max(0.f, LastTravel - 880.f), 0);
		PostMID->SetVectorParameterValue(TEXT("MovingCutFront"), FLinearColor(Front));
		PostMID->SetVectorParameterValue(TEXT("MovingCutTail"), FLinearColor(Tail));
	}
	for (auto& Pair : Health)
	{
		if (Pair.Key.IsValid())
		{
			float HP = Pair.Key->GetHealth();
			if (HP < Pair.Value - .01f)
			{
				++ConfirmedHits;
				Hits.Add({Pair.Key->GetActorLocation() + FVector(0, 0, 18), VisualTime});
				if (HP <= 0)
				{
					auto* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FinalReview/M_Final_DeathInk_V1.M_Final_DeathInk_V1"));
					if (Mat)
					{
						auto* DM = UMaterialInstanceDynamic::Create(Mat, this);
						DeathMaterials.Add(DM);
						DeathTimes.Add(VisualTime);
						auto* Body = Pair.Key->GetMesh();
						for (int I = 0; I < Body->GetNumMaterials(); ++I)
						{
							Body->SetMaterial(I, DM);
						}
					}
				}
				UE_LOG(LogTemp, Display, TEXT("FINAL_CONFIRMED_HIT t=%.4f old=%.2f new=%.2f"), Age, Pair.Value, HP);
			}
			Pair.Value = HP;
		}
	}
	for (int I = 0; I < DeathMaterials.Num(); ++I)
	{
		DeathMaterials[I]->SetScalarParameterValue(TEXT("Dissolve"), Ease(.18f, 1.16f, VisualTime - DeathTimes[I]));
	}
	Rebuild();
	if (Age >= 5.8f)
	{
		Stop();
	}
}

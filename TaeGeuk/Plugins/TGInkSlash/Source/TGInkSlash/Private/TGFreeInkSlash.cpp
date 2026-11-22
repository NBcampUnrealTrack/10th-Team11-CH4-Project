#include "TGFreeInkSlash.h"
#include "TGInkArcReference.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

namespace
{
	float Ease(float A, float B, float X)
	{
		return FMath::SmoothStep(A, B, X);
	}

	constexpr float BladeJoint = .27f;

	float CarryWeight(float U)
	{
		return Ease(.015f, .58f, U);
	}

	float Emission(float U)
	{
		return .018f + .205f * FMath::Pow(U, 1.37f);
	}

	// 마지막에 들기 전 얕게 내려가는 어깨를 둬 획에 뒤꿈치와 끝을 만듦
	FVector Path(float U)
	{
		const float V = 1.f - U;
		return V * V * V * FVector(-305, 6, -99) + 3.f * V * V * U * FVector(-220, -41, 33) + 3.f * V * U * U * FVector(54, 36, 9) +
			U * U * U * FVector(287, 13, 87);
	}

	FVector Tangent(float U)
	{
		return (Path(U + .001f) - Path(U - .001f)).GetSafeNormal();
	}

	FVector CrossStroke(const FVector& Forward)
	{
		return FVector(-Forward.Z, .12f, Forward.X).GetSafeNormal();
	}

	FVector Drift(float U, float Age)
	{
		const float Release = Ease(.027f, .32f, Age);
		const float Drag = FMath::Pow(FMath::Max(0.f, Age - .08f), 1.25f);
		return Tangent(U) * (Release * (9.f + 31.f * U) + 145.f * Drag) +
			FVector(0.f, 15.f * Release * FMath::Sin(4.f * U), -48.f * Drag * (1.f - U));
	}

	struct FInkMesh
	{
		TArray<FVector> Pos;
		TArray<int32> Indices;
		TArray<FVector2D> UV, Meta;
		TArray<FLinearColor> Data;

		void Pair(const FVector& A, const FVector& B, float U, float Age, float Station, int32 Layer, float Seed, bool bConnect,
			int32 WidthSteps = 1, FVector Bow = FVector::ZeroVector)
		{
			const int32 Start = Pos.Num();
			const int32 Stride = WidthSteps + 1;
			const FLinearColor Attr(Layer / 8.f, Seed, 0.f, 1.f);
			for (int32 J = 0; J <= WidthSteps; ++J)
			{
				const float V = float(J) / WidthSteps;
				Pos.Add(FMath::Lerp(A, B, V) + Bow * (4.f * V * (1.f - V)));
				UV.Add({U, V});
				Meta.Add({Age, Station});
				Data.Add(Attr);
				if (bConnect && J > 0)
				{
					const int32 I = Start + J - 1;
					Indices.Append({I - Stride, I + 1 - Stride, I + 1, I - Stride, I + 1, I});
				}
			}
		}

		void Submit(UProceduralMeshComponent* Component) const
		{
			const FProcMeshSection* Current = Component->GetProcMeshSection(0);
			if (!Current || Current->ProcVertexBuffer.Num() != Pos.Num())
			{
				Component->CreateMeshSection_LinearColor(0, Pos, Indices, {}, UV, Meta, {}, {}, Data, {}, false, false);
			}
			else
			{
				Component->UpdateMeshSection_LinearColor(0, Pos, {}, UV, Meta, {}, {}, Data, {}, false);
			}
		}
	};

	struct FStrand
	{
		float Start, End, Offset, Width, Peel, Seed, Depth;
	};

	constexpr FStrand Hair[] = {{.008f, .38f, -.75f, 5.3f, -13.f, .19f, -4.f}, {.15f, .79f, -.59f, 6.3f, -8.f, .71f, 2.f},
		{.09f, .47f, .42f, 3.5f, 12.f, .45f, 3.f}, {.43f, .93f, .62f, 1.65f, 12.f, .82f, 7.f},
		{.01f, .29f, -.93f, 2.65f, -18.f, .29f, -7.f}, {.30f, .67f, -.84f, 2.7f, -16.f, .64f, 5.f}};

	float Breadth(float U)
	{
		return FMath::Pow(FMath::Max(0.f, FMath::Sin(PI * FMath::Pow(U, .62f))), .94f) * (55.f + 13.f * FMath::Sin(6.f * U + .62f));
	}
}

ATGFreeInkSlash::ATGFreeInkSlash()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Brush = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Ink"));
	SetRootComponent(Brush);
	Brush->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Brush->SetGenerateOverlapEvents(false);
	Brush->SetCastShadow(false);
	OpeningBrush = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("OpeningInk"));
	OpeningBrush->SetupAttachment(Brush);
	OpeningBrush->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OpeningBrush->SetGenerateOverlapEvents(false);
	OpeningBrush->SetCastShadow(false);
	OpeningBrush->SetTranslucentSortPriority(3);
}

void ATGFreeInkSlash::BeginPlay()
{
	Super::BeginPlay();
	bDirectedReference = !bPlayOnBegin || FParse::Param(FCommandLine::Get(), TEXT("BAInkArcDirected"));
	bPreviewAwakeTake = bDirectedReference || FParse::Param(FCommandLine::Get(), TEXT("BAInkArc"));
	if (bPreviewAwakeTake || !bPlayOnBegin)
	{
		InkArcReference = NewObject<UTGInkArcReference>(this);
		InkArcReference->SetupAttachment(Brush);
		InkArcReference->RegisterComponent();
		if (!InkArcReference->LoadTake())
		{
			InkArcReference->DestroyComponent();
			InkArcReference = nullptr;
			UE_LOG(LogTemp, Warning, TEXT("Ink arc reference take unavailable; using the built-in ink stroke"));
		}
		if (bDirectedReference)
		{
			for (const TCHAR* Name : {TEXT("Short"), TEXT("Cross"), TEXT("Heavy")})
			{
				const FString Path =
					FString::Printf(TEXT("/Game/Taegeuk/Audio/Player/Combat/BasicAttack/SW_Attack_AwakeBrush_%s.SW_Attack_AwakeBrush_%s"), Name, Name);
				ReferenceSwings.Add(LoadObject<USoundBase>(nullptr, *Path));
			}
		}
	}
	Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/TGInkSlash/M_FreeInkCut.M_FreeInkCut"));
	OpeningMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/TGInkSlash/M_AwakeSilverInk.M_AwakeSilverInk"));
	SwordWindMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/TGInkSlash/M_AwakeSwordWind.M_AwakeSwordWind"));
	if (OpeningMaterial)
	{
		OpeningBrush->SetMaterial(0, OpeningMaterial);
		OpeningDirection = FVector::RightVector;
		OpeningAcross = FVector::UpVector;
		OpeningPivot = FVector::ZeroVector;
		BladeRadius = 87.f;
		ControlNear = OpeningDirection * BladeRadius;
		ControlFar = ControlNear * 2. + FVector::ForwardVector * 100.;
		StrokeEnd = ControlFar + FVector::ForwardVector * 220.;
		DrawOpeningCut();
		OpeningBrush->SetMeshSectionVisible(0, false);
	}
	if (Material)
	{
		Brush->SetMaterial(0, Material);
	}
	if (bPlayOnBegin)
	{
		PlaySlash();
	}
}

void ATGFreeInkSlash::PlaySlash()
{
	Guide.Reset();
	Brush->SetMaterial(0, Material);
	bAwakeBrush = false;
	Elapsed = 0.f;
	Brush->ClearAllMeshSections();
	SetActorTickEnabled(Material != nullptr);
}

namespace
{
	FVector WidthAxis(const FVector& Direction, const FVector& Radial)
	{
		FVector Across = FVector::VectorPlaneProject(Radial, Direction).GetSafeNormal();
		if (Across.IsNearlyZero())
		{
			FVector Unused;
			Direction.FindBestAxisVectors(Across, Unused);
		}
		return Across;
	}

	FVector BankReferenceArc(const FVector& Cut, const FVector& BladeOut, const FVector& View)
	{
		// 접촉 때 한 번만 기울임, 칼끝에서 눈까지의 실제 방향으로 궤도 카메라와 콤보 중 회전을 반영하고 베는 접선은 고정함
		FVector Normal = FVector::CrossProduct(Cut, BladeOut).GetSafeNormal();
		const FVector Projected = FVector::VectorPlaneProject(View, Cut);
		const double Available = Projected.Size();
		if (Available < .02)
		{
			return BladeOut;
		}
		FVector Facing = Projected / Available;
		if (FVector::DotProduct(Facing, Normal) < 0.)
		{
			Facing = -Facing;
		}
		const double Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(Facing, Normal), 0., 1.));
		const double MaxAngle = FMath::Acos(FMath::Min(.84, .44 / Available));
		if (Angle <= MaxAngle)
		{
			return BladeOut;
		}
		Normal = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Normal, Facing), (Angle - MaxAngle) / Angle).RotateVector(Normal);
		return FVector::CrossProduct(Normal, Cut).GetSafeNormal();
	}
}

bool ATGFreeInkSlash::UsesReferenceArc() const
{
	return bUseWideBrush && InkArcReference && (!bAwakeBrush || bPreviewAwakeTake);
}

void ATGFreeInkSlash::PrepareBladeBrush(bool bAwake)
{
	UMaterialInterface* Desired = bAwake && bUseWideBrush ? SwordWindMaterial.Get() : OpeningMaterial.Get();
	if (!Desired || IsBladeStrokeAlive() || OpeningBrush->GetMaterial(0) == Desired)
	{
		return;
	}
	// 붓이 숨어 있는 동안 접촉 격자를 만듦, 적중 프레임에 보이는 구역을 바꾸면 첫 획이 몇 프레임 안 보일 수 있음
	bAwakeBrush = bAwake;
	OpeningAge = -1.f;
	OpeningBrush->SetMaterial(0, Desired);
	// 재사용하는 이음매가 캐릭터 몸 안에서 시작하므로 렌더러가 이전 가림 결과를 써도 처음 퍼짐이 보이게 가림 범위를 넓힘
	OpeningBrush->UpdateOcclusionBoundsSlack(bAwake && bUseWideBrush ? 140.f : 0.f);
	DrawOpeningCut();
	OpeningBrush->SetMeshSectionVisible(0, false);
	OpeningBrush->PrecachePSOs();
}

void ATGFreeInkSlash::BeginBladeStroke(const FVector& Edge, const FVector& Motion, const FVector& Radial, const FQuat& Rotation,
	float BladeLength, int32 Stage, bool bAwake, float CutOffset, bool bLastCutInSection)
{
	FinishBladeStroke();
	PrepareBladeBrush(bAwake);
	UMaterialInterface* WideMaterial = bAwake && bUseWideBrush ? SwordWindMaterial.Get() : OpeningMaterial.Get();
	bOpeningCut = WideMaterial != nullptr;
	WideCutStage = FMath::Clamp(Stage, 1, 5);
	bFinishingStroke = Stage == 5 && bLastCutInSection;
	bReturnStroke = Stage == 4 && bLastCutInSection;
	OpeningAge = -1.f;
	OpeningLead = FMath::Max(0.f, -CutOffset);

	SetActorLocation(Edge);
	const FVector Heading = Motion.GetSafeNormal();
	Guide.Add({0.f, FVector::ZeroVector, Heading, bOpeningCut ? Radial.GetSafeNormal() : WidthAxis(Heading, Radial), 0.f, .12f});
	BladeRadius = FMath::Max(1.f, BladeLength);
	if (bOpeningCut)
	{
		OpeningPivot = FVector::ZeroVector;
		OpeningDirection = Heading;
		OpeningAcross = WidthAxis(Heading, Radial);
	}
	LastRotation = Rotation;
	LastRadial = Radial;
	TravelDistance = 0.f;
	LastScreenTravel = FVector2D::ZeroVector;
	TurnTime = -1.f;
	TurnDistance = 0.f;
	LastCutOffset = CutOffset;
	UnloadAt = Stage == 5 ? .074f : .048f;
	constexpr float Widths[] = {.55f, .57f, .62f, .51f, .75f};
	BrushScale = Widths[FMath::Clamp(Stage, 1, 5) - 1] * FMath::Clamp(BladeLength / 87.f, .55f, 1.55f) * (bAwake ? 1.09f : 1.f);
	PlayRate = Stage == 5 ? 1.50f : 1.77f;
	Elapsed = bOpeningCut ? -GetWorld()->GetDeltaSeconds() : 0.f;
	bReleased = false;
	bAwakeBrush = bAwake;
	Brush->SetTranslucentSortPriority(3);
	Brush->SetCustomDepthStencilValue(9);
	Brush->SetRenderCustomDepth(bAwake);
}

void ATGFreeInkSlash::FinishBladeStroke()
{
	if (InkArcReference)
	{
		InkArcReference->ResetTake();
	}
	SetActorTickEnabled(false);
	Guide.Reset();
	StrokeContacts.Reset();
	Brush->ClearAllMeshSections();
	OpeningBrush->SetMeshSectionVisible(0, false);
	Brush->SetRenderCustomDepth(false);
}

void ATGFreeInkSlash::AdvanceBladeStroke(
	float WorldDt, const FVector& Edge, const FVector& Radial, const FQuat& Rotation, bool bGuideThisFrame, float CutOffset)
{
	if (Guide.IsEmpty())
	{
		return;
	}
	if (bOpeningCut)
	{
		AdvanceOpeningCut(FMath::Max(0.f, WorldDt), Edge, Radial, bGuideThisFrame, CutOffset);
		return;
	}
	const float PreviousTime = Elapsed;
	Elapsed += FMath::Max(0.f, WorldDt) * PlayRate;
	const FVector OldEdge = Guide.Last().Center;
	const FVector NewEdge = Edge - GetActorLocation();
	const FVector OldRoot = OldEdge - LastRadial * BladeRadius;
	const FVector NewRoot = NewEdge - Radial * BladeRadius;
	if (!bGuideThisFrame || FVector::DistSquared(OldRoot, NewRoot) > FMath::Square(185.))
	{
		bReleased = true;
	}
	if (!bReleased && FVector::DistSquared(OldEdge, NewEdge) > .16)
	{
		// 표본 자세 사이는 호 안쪽을 가로지르지 않고 칼의 회전을 되살려 이음, 찍힌 점은 움직이지 않음
		const float Angle = LastRotation.AngularDistance(Rotation);
		const float Arc = FVector::Distance(OldRoot, NewRoot) + Angle * BladeRadius;
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(Arc / 6.f), 1, 64);
		const FVector LocalAxis = LastRotation.UnrotateVector(LastRadial);
		const APlayerController* PC = GetWorld()->GetFirstPlayerController();
		const APlayerCameraManager* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
		FVector2D ScreenStart, ScreenEnd;
		if (PC && PC->ProjectWorldLocationToScreen(GetActorLocation() + OldEdge, ScreenStart) &&
			PC->ProjectWorldLocationToScreen(Edge, ScreenEnd))
		{
			const FVector2D Projected = ScreenEnd - ScreenStart;
			// 칼끝이 화면 쪽을 향한 휘두름은 되돌아가 보일 수 있어 도는 동안 붓을 들었다가 나아가는 칼로 새 먹을 칠함
			if (Projected.SizeSquared() > 4.)
			{
				const FVector2D Dir = Projected.GetSafeNormal();
				if (TurnTime < 0.f && CutOffset < .025f && TravelDistance > BladeRadius * .33f &&
					FVector2D::DotProduct(Dir, LastScreenTravel) < -.45)
				{
					TurnTime = PreviousTime;
					TurnDistance = TravelDistance;
				}
				LastScreenTravel = Dir;
			}
		}
		for (int32 I = 1; I <= Steps; ++I)
		{
			const float T = float(I) / Steps;
			const FVector Axis = FQuat::Slerp(LastRotation, Rotation, T).RotateVector(LocalAxis);
			const FVector Point = I == Steps ? NewEdge : FMath::Lerp(OldRoot, NewRoot, T) + Axis * BladeRadius;
			const FVector Delta = Point - Guide.Last().Center;
			const float Length = Delta.Size();
			if (Length < .01f)
			{
				continue;
			}
			const FVector Dir = Delta / Length;
			FVector Across = WidthAxis(Dir, Axis);
			if (Camera)
			{
				const FVector View = Camera->GetCameraLocation() - (GetActorLocation() + Point);
				FVector Readable = FVector::CrossProduct(View.GetSafeNormal(), Dir).GetSafeNormal();
				if (FVector::DotProduct(Readable, Across) < 0.)
				{
					Readable = -Readable;
				}
				const double Facing = FVector::DotProduct(Across, Readable);
				if (Facing < .82 && !Readable.IsNearlyZero())
				{
					const FVector Depth = (Across - Readable * Facing).GetSafeNormal();
					Across = (.82f * Readable + .57236f * Depth).GetSafeNormal();
				}
			}
			if (FVector::DotProduct(Guide.Last().Across, Across) < 0.)
			{
				Across = -Across;
			}
			TravelDistance += Length;
			const float U = TravelDistance / (TravelDistance + BladeRadius * 1.45f);
			const float Beat = FMath::Lerp(LastCutOffset, CutOffset, T);
			const float Load = .19f + .81f * Ease(-.032f, -.006f, Beat);
			const float Unload = 1.f - .94f * Ease(.014f, UnloadAt, Beat);
			Guide.Add({U, Point, Dir, Across, FMath::Lerp(PreviousTime, Elapsed, T), Load * Unload});
		}
		LastRotation = Rotation;
		LastRadial = Radial;
	}
	LastCutOffset = CutOffset;
	if (bReleased && Elapsed - Guide.Last().Born > .64f)
	{
		FinishBladeStroke();
		return;
	}
	if (Guide.Num() > 1)
	{
		DrawStroke(Elapsed);
	}
}

void ATGFreeInkSlash::AdvanceOpeningCut(float Dt, const FVector& Edge, const FVector& Radial, bool bCanEmit, float CutOffset)
{
	if (OpeningAge < 0.f)
	{
		if (!bCanEmit)
		{
			FinishBladeStroke();
			return;
		}
		const FVector Point = Edge - GetActorLocation();
		const FVector From = Guide.Last().Center;
		const FVector PrevHilt = From - LastRadial * BladeRadius;
		const FVector Hilt = Point - Radial * BladeRadius;
		const FQuat Swing = FQuat::FindBetweenNormals(LastRadial, Radial);
		const float Angle = Swing.GetAngle();
		// 빠른 휘두름에서는 소켓 표본이 현을 이루므로 움직이는 손잡이를 중심으로 칼을 되살려 이음매가 실제 칼끝 접선을 따르게 함
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(Angle / FMath::DegreesToRadians(6.f)), 1, 32);
		for (int32 Step = 1; Step <= Steps; ++Step)
		{
			const float T = float(Step) / Steps;
			const FVector Axis = FQuat::Slerp(FQuat::Identity, Swing, T).RotateVector(LastRadial);
			const FVector Tip = Step == Steps ? Point : FMath::Lerp(PrevHilt, Hilt, T) + Axis * BladeRadius;
			const FVector Travel = Tip - Guide.Last().Center;
			if (Travel.SizeSquared() <= .0001)
			{
				continue;
			}
			TravelDistance += Travel.Size();
			Guide.Add({TravelDistance, Tip, Travel.GetSafeNormal(), Axis, 0.f, 1.f});
		}
		LastRadial = Radial;
		// 역경직이 몽타주를 표식 조금 전에 멈출 수 있어 칼이 베는 구간에 들어오면 짧은 앞섬을 월드 시간으로 이어 감
		Elapsed += Dt;
		if (CutOffset < 0.f && (Elapsed < OpeningLead || CutOffset < -.012f))
		{
			return;
		}
		// Attack4의 두 번째 노티파이는 손목이 꺾이는 때라 되돌아가는 시작을 표본으로 뜬 뒤 방향을 월드 공간에 고정함
		const float MotionAge = FMath::Max(CutOffset, Elapsed - OpeningLead);
		const float ReturnLead = bReturnStroke ? .020f : 0.f;
		if (MotionAge < ReturnLead)
		{
			return;
		}

		OpeningPivot = Guide.Last().Center;
		OpeningDirection = Guide.Last().Direction;
		OpeningAcross = WidthAxis(OpeningDirection, Radial);
		if (TravelDistance > 0.f)
		{
			for (FBladeKey& Key : Guide)
			{
				Key.U /= TravelDistance;
			}
		}
		if (UsesReferenceArc() || (bAwakeBrush && bUseWideBrush))
		{
			LatchCutPlane(Edge);
		}
		else
		{
			LatchBrushArc(Edge, Radial);
		}
		OpeningAge = FMath::Clamp(MotionAge - ReturnLead, 0.f, .028f);
		OpeningBrush->SetMeshSectionVisible(0, true);
		if (FParse::Param(FCommandLine::Get(), TEXT("BAAudit")))
		{
			UE_LOG(LogTemp, Display, TEXT("WIDE_CUT stage=%d last=%d offset=%.4f age=%.4f blade=%.1f"), WideCutStage,
				int32(bFinishingStroke), CutOffset, OpeningAge, BladeRadius);
		}
	}
	else
	{
		OpeningAge += Dt;
	}
	const float Lifetime = (bFinishingStroke ? .51f : .435f) + (bAwakeBrush && bUseWideBrush ? .105f : 0.f);
	if (OpeningAge >= (UsesReferenceArc() && bAwakeBrush ? FMath::Max(Lifetime, 35.f / 60.f) : Lifetime))
	{
		FinishBladeStroke();
		return;
	}
	DrawOpeningCut();
}

void ATGFreeInkSlash::LatchBrushArc(const FVector& Edge, const FVector& Radial)
{
	// 찍힌 먹은 표본 칼 위에 두고, 시점이 바뀌어도 놓인 붓끝은 같은 월드 곡선을 따라감
	const FVector Forward = GetOwner() ? GetOwner()->GetActorForwardVector().GetSafeNormal2D() : Radial.GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	constexpr float ReachBySwing[] = {8.90f, 7.35f, 8.35f, 6.65f, 7.30f, 9.40f};
	const float BaseReach = BladeRadius * ReachBySwing[bFinishingStroke ? 5 : WideCutStage - 1];
	const float SilverScale = bFinishingStroke ? 1.48f : 1.40f;
	const float Reach = BaseReach * (bAwakeBrush ? SilverScale : 1.f);
	// 잰 베는 평면에서 손잡이를 중심으로 호를 이어 감
	// 먼 끝점을 고정하면 베기가 열릴 때 칼끝이 되당겨지므로 가장자리 전체를 따로 옮김
	const float SilverSpan = BaseReach * SilverScale * (bFinishingStroke ? .83f : .74f);
	const float Span = bUseWideBrush ? SilverSpan : Reach * .46f;
	const FVector Sweep = OpeningDirection * Span;
	const FVector Inward = -OpeningAcross * (Span * .29f);
	const FVector RawEnd = Sweep + Inward;
	const auto CrossPlane = [&](const FVector& Offset, float HeightScale)
	{
		return Right * FVector::DotProduct(Offset, Right) + Forward * (.21 * FVector::DotProduct(Offset, Forward)) +
			FVector::UpVector * (Offset.Z * HeightScale);
	};
	const auto FloorAt = [this](const FVector& Center, float Down, FHitResult& Hit)
	{
		if (TraceGround.IsBound())
		{
			return TraceGround.Execute(Center, Down, Hit);
		}
		FCollisionQueryParams Query(SCENE_QUERY_STAT(InkGroundGraze), false, GetOwner());
		return GetWorld()->LineTraceSingleByObjectType(
			Hit, Center + FVector::UpVector * 30., Center - FVector::UpVector * Down, FCollisionObjectQueryParams(ECC_WorldStatic), Query);
	};
	const FVector EndXY = Edge + Forward * (Reach * .415f) + Right * FVector::DotProduct(RawEnd, Right);
	FHitResult EndFloor;
	float HeightBudget = BladeRadius * (bUseWideBrush ? (bFinishingStroke ? 3.35f : 2.95f) : 1.85f);
	if (RawEnd.Z < 0.f && FloorAt(EndXY + FVector::UpVector * BladeRadius, BladeRadius * 4.f, EndFloor) && EndFloor.ImpactNormal.Z > .55f)
	{
		HeightBudget = FMath::Clamp(float(Edge.Z - EndFloor.ImpactPoint.Z - 12.), 5.f, HeightBudget);
	}
	// 세로 곡선 전체를 함께 늘이고 줄임, 마지막 두 점만 따로 묶으면 내려베기 끝이 위로 꺾임
	const double MidHeight = .5 * Sweep.Z + .25 * Inward.Z;
	const double RawHeight = FMath::Max(FMath::Abs(RawEnd.Z), FMath::Abs(MidHeight));
	const float HeightScale = FMath::Min(1.f, HeightBudget / FMath::Max(1.f, float(RawHeight)));
	ControlNear = CrossPlane(Sweep / 3., HeightScale);
	ControlFar = CrossPlane((2. * Sweep + Inward) / 3., HeightScale);
	StrokeEnd = CrossPlane(RawEnd, HeightScale);
	WaveTravel = Forward * (Reach * .415f - FVector::DotProduct(StrokeEnd, Forward));
	const FVector Chord = StrokeEnd.GetSafeNormal();
	// 지나가는 붓끝 아래 실제 바닥을 휘두를 때마다 한 번 잡아 둠, 바닥이 끊기거나 높이 뜬 획은 바닥 자국을 잇지 않음
	for (int32 I = 0; I < UE_ARRAY_COUNT(GroundTrace); ++I)
	{
		const float T = float(I) / (UE_ARRAY_COUNT(GroundTrace) - 1);
		const FVector Station = GetActorLocation() + ReleaseCurve(T) + WaveTravel * (T * CarryWeight(FMath::Lerp(BladeJoint, 1.f, T)));
		FGroundPoint& G = GroundTrace[I];
		G.Strength = 0.f;
		FHitResult Ground;
		if (FloorAt(Station, BladeRadius * 1.68f, Ground) && Ground.ImpactNormal.Z > .65)
		{
			G.Center = Ground.ImpactPoint + Ground.ImpactNormal * 1.8 - GetActorLocation();
			G.Normal = Ground.ImpactNormal;
			G.Strength = 1.f - Ease(.65f, 1.63f, (Station.Z - Ground.ImpactPoint.Z) / BladeRadius);
		}
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("BAAudit")))
	{
		int32 GroundStations = 0;
		for (const FGroundPoint& G : GroundTrace)
		{
			GroundStations += G.Strength > .05f;
		}
		UE_LOG(LogTemp, Display, TEXT("INK_WORLD_PATH stage=%d guided=%.1f forward=%.1f side=%.1f endZ=%.1f graze=%d"), WideCutStage,
			TravelDistance, FVector::DotProduct(StrokeEnd + WaveTravel, Forward), FVector::DotProduct(StrokeEnd, Right), StrokeEnd.Z,
			GroundStations);
		const FVector Bending = (ControlFar - 2. * ControlNear).GetSafeNormal();
		const FVector HiltSide = CrossPlane(-OpeningAcross, HeightScale).GetSafeNormal();
		UE_LOG(LogTemp, Display, TEXT("INK_EDGE_CHECK stage=%d samples=%d endAlignment=%.3f hiltAlignment=%.3f"), WideCutStage, Guide.Num(),
			FVector::DotProduct((StrokeEnd - ControlFar).GetSafeNormal(), Chord), FVector::DotProduct(Bending, HiltSide));
	}
}

FVector ATGFreeInkSlash::ReleaseCurve(float T) const
{
	const float S = 1.f - T;
	return OpeningPivot + ControlNear * (3.f * S * S * T) + ControlFar * (3.f * S * T * T) + StrokeEnd * (T * T * T);
}

void ATGFreeInkSlash::DrawOpeningCut()
{
	if (UsesReferenceArc())
	{
		OpeningBrush->SetVisibility(false);
		const float Speed = bAwakeBrush ? 1.f : (bFinishingStroke ? 1.20f : 1.39f);
		if (OpeningAge >= 0.f)
		{
			InkArcReference->ShowFrame(OpeningAge * Speed, !bAwakeBrush);
		}
		return;
	}
	if (bAwakeBrush && bUseWideBrush)
	{
		DrawAwakeSeam();
		return;
	}
	OpeningBrush->SetVisibility(true);
	// 들어오는 칼이 베는 평면 하나를 정하고, 놓은 뒤에는 손목이 돌아와도 접촉점을 지나 그 평면에 칠함
	FInkMesh Mesh;
	const bool bPriming = OpeningAge < 0.f;

	// 몽타주 내내 같은 먹 가장자리를 씀, 빠른 되돌림은 더 빨리 걷히고 Attack5의 마지막 노티파이는 막타 획을 다 씀
	struct FShape
	{
		float Belly, Tempo;
	};

	constexpr FShape Phrases[] = {{1.61f, 1.f}, {1.27f, 1.22f}, {1.51f, 1.06f}, {1.14f, 1.40f}, {1.23f, 1.22f}, {1.72f, .88f}};
	FShape ShapeForSwing = Phrases[bFinishingStroke ? 5 : WideCutStage - 1];
	if (bAwakeBrush || bUseWideBrush)
	{
		const float Body = bUseWideBrush ? 2.88f : 1.95f;
		const float EndBody = bUseWideBrush ? 3.24f : 2.10f;
		ShapeForSwing.Belly *= bFinishingStroke ? EndBody : Body;
		ShapeForSwing.Tempo *= bFinishingStroke ? .92f : 1.02f;
	}
	constexpr float Joint = BladeJoint;
	constexpr float SweepTime = .126f;
	const float Clock = bPriming ? .55f : OpeningAge * ShapeForSwing.Tempo;
	// 일정하게 느려져 앞 칼끝이 대상을 지나는 것이 보이게 함
	const float Phase = FMath::Clamp(Clock / SweepTime, 0.f, 1.f);
	const float Lead = Joint + (1.f - Joint) * Phase * (1.50f - .50f * Phase);
	const float Load = .76f + .24f * Ease(0.f, .024f, OpeningAge);
	const FVector Carry = WaveTravel * (bPriming ? 0.f : Phase * (1.50f - .50f * Phase));
	// 바닥을 스치는 가파른 내려베기도 뒤쪽이 읽히게 첫 표본의 칼끝 접선을 실제 칼 경로까지 늘임
	const float HeelLength = bUseWideBrush && !bPriming && Guide.Num() > 1 ? BladeRadius * (bFinishingStroke ? 1.95f : 1.53f) : 0.f;
	const float HeelShare = HeelLength / FMath::Max(1.f, TravelDistance + HeelLength);
	const auto GuideU = [=](float U) { return FMath::Clamp((U / Joint - HeelShare) / FMath::Max(.001f, 1.f - HeelShare), 0.f, 1.f); };
	const auto SpineAt = [&](float U) -> FVector
	{
		FVector Deposited;
		if (U <= Joint)
		{
			if (HeelShare > 0.f && U < Joint * HeelShare)
			{
				const float Back = FMath::Clamp(1.f - U / (Joint * HeelShare), 0.f, 1.f);
				const FVector StartAxis = WidthAxis(Guide[1].Direction, Guide[0].Across);
				Deposited = Guide[0].Center - HeelLength * (Guide[1].Direction * Back + StartAxis * (.14f * Back * Back));
			}
			else
			{
				Deposited = !bPriming && TravelDistance > .2f ? SampleGuide(GuideU(U)).Center
															  : OpeningPivot + OpeningDirection * (BladeRadius * .55f * (U / Joint - 1.f));
			}
		}
		else
		{
			Deposited = ReleaseCurve(FMath::Clamp((U - Joint) / (1.f - Joint), 0.f, 1.f));
		}
		return Deposited + Carry * CarryWeight(U);
	};
	const auto AcrossAt = [&](float U, const FVector& Tangent)
	{
		if (U <= Joint && !bPriming && TravelDistance > .2f)
		{
			return WidthAxis(Tangent, SampleGuide(GuideU(U)).Across);
		}
		// 평행 이동으로 칼끝이 처음 칼 방향과 거의 나란히 지나도 날 쪽이 바뀌지 않음
		return FQuat::FindBetweenNormals(OpeningDirection, Tangent).RotateVector(OpeningAcross);
	};
	const float PigmentRate = bUseWideBrush ? .83f : 1.f;
	const auto AgeAt = [Clock, PigmentRate](float U)
	{
		// 드러남 곡선을 뒤집어 구역마다 붓끝이 실제로 지난 때부터 나이를 셈
		const float S = FMath::Clamp((U - Joint) / (1.f - Joint), 0.f, 1.f);
		const float Born = U < Joint ? .044f * (U / Joint - 1.f) : SweepTime * (1.5f - FMath::Sqrt(2.25f - 2.f * S));
		return FMath::Max(0.f, Clock - Born) * PigmentRate;
	};

	// 층마다 같은 베기로 찍힘, 바깥 번짐만 부채꼴로 퍼지고 밝은 가장자리는 안료가 빠지는 동안 등줄기에 남음
	enum
	{
		Wash,
		WetEdge,
		DryFibre,
		OuterWash,
		Droplet,
		GroundGraze
	};

	constexpr int32 PaintOrder[] = {OuterWash, Wash, DryFibre, WetEdge};
	for (const int32 Layer : PaintOrder)
	{
		const float Start = Layer == DryFibre ? .065f : 0.f;
		const float End = FMath::Min(Lead, Layer == DryFibre ? .825f : 1.f);
		constexpr int32 Steps = 96;
		for (int32 I = 0; I <= Steps; ++I)
		{
			const float V = float(I) / Steps, U = FMath::Lerp(Start, End, V);
			const float Age = AgeAt(U);
			const float Drain = Ease(.027f, .154f, Age);
			FVector Center = SpineAt(U);
			const FVector Along = (SpineAt(U + .002f) - SpineAt(U - .002f)).GetSafeNormal();
			const FVector Across = AcrossAt(U, Along);
			const float Shape = FMath::Pow(FMath::Max(0.f, FMath::Sin(PI * U)), .70f);
			const float Point = Ease(0.f, .20f, Lead - U);
			const float Taper = 1.f - .65f * Ease(.48f, .98f, U);
			const float Belly = BladeRadius * ShapeForSwing.Belly * Shape * Load * Point * (.24f + .57f * Ease(.07f, .52f, U)) * Taper;
			const float Width = Belly * (.047f + .953f * FMath::Square(1.f - Drain));
			float Low = -Width * (.71f + .07f * FMath::Sin(13.f * U)), High = .080f * Width;
			if (Layer == OuterWash)
			{
				const float Fan = Ease(.006f, .082f, Age);
				Low = -Belly * (.97f + .47f * Fan);
				High = Belly * (.10f + .08f * Fan);
				if (bAwakeBrush || bUseWideBrush)
				{
					// 묽은 먹은 같은 베기를 따라 뒤쪽부터 벗겨짐
					const float Release = Fan * (1.f - Ease(.15f, .24f, Age));
					Center -= Along * (BladeRadius * .35f * Release * (1.f - U));
					Low -= Belly * .24f * Release;
				}
			}
			else if (Layer == WetEdge)
			{
				const float Wet = 1.f - Ease(.026f, .166f, Age);
				const float Radius = Shape * Point * (.012f + .104f * Wet) * BladeRadius * (bUseWideBrush ? 1.23f : 1.f);
				Center += Across * (Width * (.034f + .024f * FMath::Sin(7.f * U)));
				Low = -Radius;
				High = Radius;
			}
			else if (Layer == DryFibre)
			{
				const float Arc = FMath::Sin(PI * V);
				const float Split = Ease(.025f, .083f, Age) * (1.f - Ease(.113f, .219f, Age));
				// 번짐이 열린 곳에 짧게 찢긴 가장자리가 드러나며 획의 나머지와 같은 곡선에 붙여 둠
				Center -= Across * (Width * .57f + Belly * Split * (.095f + .045f * FMath::Sin(10.f * U)) * Arc);
				const float Radius = BladeRadius * Shape * Point * Arc * (.011f + .024f * Split);
				Low = -Radius;
				High = Radius;
			}
			const bool bBody = Layer == Wash || Layer == OuterWash;
			if (bBody && U > Joint && !bPriming)
			{
				const float Grid = (U - Joint) / (1.f - Joint) * (UE_ARRAY_COUNT(GroundTrace) - 1);
				const int32 K = FMath::Min(int32(Grid), int32(UE_ARRAY_COUNT(GroundTrace)) - 2);
				const auto& A = GroundTrace[K];
				const auto& B = GroundTrace[K + 1];
				if (A.Strength > 0.f && B.Strength > 0.f)
				{
					const float Fraction = Grid - K;
					const FVector N = FMath::Lerp(A.Normal, B.Normal, Fraction).GetSafeNormal();
					const float Room =
						FMath::Max(1.f, float(FVector::DotProduct(Center - FMath::Lerp(A.Center, B.Center, Fraction), N)) - 2.f);
					const float Slope = FVector::DotProduct(Across, N);
					// 늘어진 번짐은 바닥에 닿기 전에 서서히 줄이고 베는 가장자리는 원래 경로를 지킴
					Low /= FMath::Sqrt(1.f + FMath::Square(FMath::Min(0.f, Low * Slope) / Room));
					High /= FMath::Sqrt(1.f + FMath::Square(FMath::Min(0.f, High * Slope) / Room));
				}
			}
			const int32 WidthSteps = bBody ? (bAwakeBrush || bUseWideBrush ? 8 : 4) : 1;
			const FVector Bow = FVector::CrossProduct(Along, Across) * (bBody ? (High - Low) * .055f : 0.f);
			Mesh.Pair(Center + Across * Low, Center + Across * High, U, Clock, Age, Layer, .5f, I > 0, WidthSteps, Bow);
		}
	}
	// 바깥 붓털에서 작은 먹방울이 떨어지며, 떨어지기 전까지 중심이 접선을 따라가 한 획으로 보임
	constexpr float Stations[] = {.19f, .24f, .30f, .39f, .43f, .46f, .55f, .62f, .74f, .77f, .83f, .90f};
	for (int32 I = 0; I < UE_ARRAY_COUNT(Stations); ++I)
	{
		const float U = Stations[I], Seed = FMath::Frac((I + 1) * .618034f);
		const float Age = AgeAt(U);
		const float Fly = Ease(.029f, .143f, Age);
		const float Width = FMath::Sin(PI * U);
		const FVector Along = (SpineAt(U + .001f) - SpineAt(U - .001f)).GetSafeNormal();
		const FVector Across = AcrossAt(U, Along);
		const FVector Center = SpineAt(U) +
			BladeRadius * (Along * Fly * (.25f + .52f * Seed) - Across * Width * (.56f + .22f * Seed + Fly * (.42f + .48f * Seed)));
		const float Scale = BladeRadius * (.58f + .42f * Width) * Ease(0.f, .065f, Lead - U);
		const FVector Long = Along * (Scale * (.029f + .057f * Seed));
		const FVector Short = Across * (Scale * (.014f + .016f * Seed));
		Mesh.Pair(Center - Long - Short, Center - Long + Short, 0.f, Clock, Age, Droplet, Seed, false);
		Mesh.Pair(Center + Long - Short, Center + Long + Short, 1.f, Clock, Age, Droplet, Seed, true);
	}
	// 바닥의 옅은 흔들림은 위 가장자리가 지난 직후 드러나고, 바닥이 없어도 구역 짜임은 그대로 둠
	for (int32 I = 1; I < UE_ARRAY_COUNT(GroundTrace); ++I)
	{
		const FGroundPoint& A = GroundTrace[I - 1];
		const FGroundPoint& B = GroundTrace[I];
		const FVector GroundSide =
			FVector::CrossProduct((A.Normal + B.Normal).GetSafeNormal(), (B.Center - A.Center).GetSafeNormal()).GetSafeNormal();
		for (int32 J = 0; J <= 8; ++J)
		{
			const float T = J / 8.f, S = (I - 1 + T) / (UE_ARRAY_COUNT(GroundTrace) - 1);
			const float U = Joint + (1.f - Joint) * S;
			const float Strength = bPriming || A.Strength <= 0.f || B.Strength <= 0.f ? 0.f : FMath::Lerp(A.Strength, B.Strength, T);
			const float R = Strength * BladeRadius * .185f * FMath::Sin(PI * S) * Ease(0.f, .06f, Lead - U);
			const FVector Center = FMath::Lerp(A.Center, B.Center, T);
			Mesh.Pair(Center - GroundSide * R, Center + GroundSide * R, S, Clock, AgeAt(U), GroundGraze, .5f, J > 0);
		}
	}
	if (!StrokeContacts.IsEmpty())
	{
		MaskInkAtContacts(Mesh.Pos, Mesh.Data);
	}
	Mesh.Submit(OpeningBrush);
}

void ATGFreeInkSlash::LatchCutPlane(const FVector& Edge)
{
	// 칼끝 이동의 마지막 부분만 맞춤, 앞쪽 손목 회전은 준비 동작이라 넣으면 자국이 거꾸로 말림
	const FVector Recent = OpeningPivot - SampleGuide(.78f).Center;
	const FVector Measured = Recent.GetSafeNormal();
	SeamAxis = FVector::DotProduct(Measured, OpeningDirection) > .78 ? (OpeningDirection + Measured).GetSafeNormal() : OpeningDirection;
	const FVector Forward = GetOwner() ? GetOwner()->GetActorForwardVector().GetSafeNormal2D() : FVector::ForwardVector;
	const FVector CutNormal = FVector::CrossProduct(OpeningDirection, OpeningAcross).GetSafeNormal();
	const FVector InPlaneForward = FVector::VectorPlaneProject(Forward, CutNormal);
	if (UsesReferenceArc())
	{
		// 참고 공격은 앞을 보는 캐릭터 기준이라 내려베는 칼의 기울기를 그대로 옮기면 호 대부분이 땅 밑으로 감
		const FVector UpperNormal = CutNormal.Z < 0. ? -CutNormal : CutNormal;
		const FVector Up = (.78 * FVector::UpVector + .22 * UpperNormal).GetSafeNormal();
		const FVector Y = FVector::VectorPlaneProject(Forward, Up).GetSafeNormal();
		const FQuat Basis = FRotationMatrix::MakeFromYZ(Y, Up).ToQuat();
		const FVector Body = GetOwner() ? GetOwner()->GetActorLocation() : Edge;
		const FVector Origin = Body + Forward * 30. + (Edge - Body).GetClampedToMaxSize(110.) * .28 + FVector::UpVector * 9.;
		FTransform Placement(Basis * FRotator(8.8521, 24.1615, -3.3265).Quaternion(), Origin, FVector(-.9, .9, .9));
		if (bDirectedReference || !bAwakeBrush)
		{
			// 참고 2~3프레임 사이 뒤집힌 먹 가장자리는 Y +160cm 근처에서 -X 쪽으로 가므로 메시의 그 부분을 칼끝에 맞춤
			const FVector SourceTangent = FVector(-1., .08, 0.).GetSafeNormal();
			const FVector SourceOut(SourceTangent.Y, -SourceTangent.X, 0.);
			const FVector Cut = SeamAxis.GetSafeNormal();
			// 맞닿는 가장자리를 중심으로 늘이고 줄여 작은 기본 호가 칼 위에 남게 함
			constexpr double NormalReach[] = {.66, .62, .71, .61, .72};
			const double Reach = bAwakeBrush ? 1. : (bFinishingStroke ? .79 : NormalReach[WideCutStage - 1]);
			const FVector Tip = Edge + Cut * (14. * Reach);
			FVector Out = WidthAxis(Cut, LastRadial);
			const FVector PreferredCenter = Body + Forward * 72. + FVector::UpVector * 32.;
			if (FVector::DotProduct(Out, Tip - PreferredCenter) < 0.)
			{
				Out = -Out;
			}
			const auto* PC = GetWorld()->GetFirstPlayerController();
			const APlayerCameraManager* Camera = PC ? PC->PlayerCameraManager.Get() : nullptr;
			if (Camera)
			{
				Out = BankReferenceArc(Cut, Out, (Camera->GetCameraLocation() - Tip).GetSafeNormal());
			}
			constexpr double InkRadius = 157.;
			const FQuat SourceBasis = FRotationMatrix::MakeFromXY(SourceTangent, SourceOut).ToQuat();
			const FQuat Aim = FRotationMatrix::MakeFromXY(Cut, Out).ToQuat() * SourceBasis.Inverse();
			Placement = FTransform(Aim, Tip - Out * (InkRadius * Reach), FVector(-.9, .9, .9) * Reach);
			const int32 Voice = bFinishingStroke ? 2 : Cut.Z < -.38 ? 1 : 0;
			if (bAwakeBrush && ReferenceSwings.IsValidIndex(Voice) && ReferenceSwings[Voice])
			{
				UGameplayStatics::PlaySoundAtLocation(
					this, ReferenceSwings[Voice], Edge, bFinishingStroke ? .70f : .51f, WideCutStage == 4 ? 1.07f : 1.f);
			}
			if (FParse::Param(FCommandLine::Get(), TEXT("BAAudit")))
			{
				UE_LOG(LogTemp, Display, TEXT("GUIDED_INK stage=%d tangent=%s out=%s tip=%s align=%.4f voice=%d"), WideCutStage,
					*Cut.ToCompactString(), *Out.ToCompactString(), *Tip.ToCompactString(),
					FVector::DotProduct(Aim.RotateVector(SourceTangent), OpeningDirection), Voice);
			}
		}
		InkArcReference->SetWorldTransform(Placement);
		UE_LOG(LogTemp, Display, TEXT("SOURCE_CUT stage=%d"), WideCutStage);
		return;
	}
	// 칼 평면을 가로질러 벤 자국을 엶, 깊은 찌르기는 대각선이 보이게 하고 이미 넓은 가로 휘두름은 방향을 유지함
	SeamAxis =
		FVector::VectorPlaneProject(SeamAxis - InPlaneForward * (.60 * FVector::DotProduct(SeamAxis, Forward)), CutNormal).GetSafeNormal();
	SeamAcross = WidthAxis(SeamAxis, OpeningAcross);
	OpeningBrush->SetCustomPrimitiveDataVector3(0, SeamAxis);
	OpeningBrush->SetCustomPrimitiveDataVector3(4, SeamAcross);
	const float Span = BladeRadius * (bFinishingStroke ? 10.8f : 8.65f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AwakeInkSeam), false, GetOwner());
	Query.AddIgnoredActor(this);
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	const auto Clearance = [&](const FVector& Direction)
	{
		float Room = Span;
		FHitResult Obstacle;
		if (GetWorld()->LineTraceSingleByObjectType(Obstacle, Edge, Edge + Direction * Span, Static, Query))
		{
			Room = FMath::Clamp(float(Obstacle.Distance) - 2.f, 0.f, Span);
		}
		if (Direction.Z > .01)
		{
			const float Top = GetOwner() ? GetOwner()->GetActorLocation().Z + BladeRadius * (bFinishingStroke ? 3.15f : 2.83f)
										 : Edge.Z + BladeRadius * 2.65f;
			Room = FMath::Min(Room, float(FMath::Max(.64f * BladeRadius, Top - float(Edge.Z)) / Direction.Z));
		}
		if (Direction.Z < -.03 && TraceGround.IsBound())
		{
			FVector Probe = Edge + Direction * Room;
			Probe.Z = Edge.Z + 36.;
			FHitResult Floor;
			if (TraceGround.Execute(Probe, Span + 80.f, Floor) && Floor.ImpactNormal.Z > .55)
			{
				const float ToFloor = FMath::Max(0.f, float(Edge.Z - Floor.ImpactPoint.Z) - 3.f);
				Room = FMath::Min(Room, float(ToFloor / -Direction.Z));
			}
		}
		const float TowardOwner = -FVector::DotProduct(Direction, Forward);
		if (GetOwner() && TowardOwner > .1f)
		{
			const float Margin = FVector::DotProduct(Edge - GetOwner()->GetActorLocation(), Forward) + BladeRadius * .41f;
			Room = FMath::Min(Room, FMath::Max(0.f, Margin) / TowardOwner);
		}
		return Room;
	};
	const float FrontRoom = Clearance(SeamAxis), BackRoom = Clearance(-SeamAxis);
	SeamFront = FMath::Min(.61f * Span, FrontRoom);
	// 내려베기는 칼 위에 이미 벤 공간을 쓸 수 있음
	SeamBack = FMath::Min(Span - SeamFront, BackRoom);
	SeamFront = FMath::Min(Span - SeamBack, FrontRoom);
	int32 Grazes = 0;
	for (int32 I = 0; I < UE_ARRAY_COUNT(GroundTrace); ++I)
	{
		const float S = float(I) / (UE_ARRAY_COUNT(GroundTrace) - 1);
		const FVector Station = Edge + SeamAxis * FMath::Lerp(-SeamBack, SeamFront, S);
		FHitResult Hit;
		const bool bFloor = TraceGround.IsBound() ? TraceGround.Execute(Station, BladeRadius, Hit)
												  : GetWorld()->LineTraceSingleByObjectType(Hit, Station + FVector::UpVector * 8.,
														Station - FVector::UpVector * BladeRadius, Static, Query);
		FGroundPoint& G = GroundTrace[I];
		G.Strength = 0.f;
		if (bFloor && Hit.ImpactNormal.Z > .65f && Station.Z >= Hit.ImpactPoint.Z - 2.)
		{
			G.Center = Hit.ImpactPoint + Hit.ImpactNormal * 2. - GetActorLocation();
			G.Normal = Hit.ImpactNormal;
			G.Strength = 1.f - Ease(.12f, .93f, (Station.Z - Hit.ImpactPoint.Z) / BladeRadius);
			Grazes += G.Strength > .05f;
		}
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("BAAudit")))
	{
		UE_LOG(LogTemp, Display, TEXT("STRAIGHT_CUT stage=%d bladeDot=%.4f back=%.1f front=%.1f graze=%d"), WideCutStage,
			FVector::DotProduct(SeamAxis, OpeningDirection), SeamBack, SeamFront, Grazes);
	}
}

void ATGFreeInkSlash::DrawAwakeSeam()
{
	enum
	{
		InkBody = 1,
		FloorGrain = 5,
		ContactLight = 6
	};

	const float Time = FMath::Max(0.f, OpeningAge);
	const float Sweep = bFinishingStroke ? .113f : .088f;
	const float BackReveal = .32f + .68f * Ease(0.f, Sweep * .76f, Time);
	const float FrontReveal = .065f + .935f * Ease(0.f, Sweep, Time);
	const float Span = FMath::Max(1.f, SeamBack + SeamFront);
	const FVector Face = FVector::CrossProduct(SeamAxis, SeamAcross).GetSafeNormal();
	const float Scale = BladeRadius * (bFinishingStroke ? 1.32f : 1.f);
	const float InkScale = Scale * FMath::Lerp(.25f, 1.f, Ease(.5f, 3.5f, Span / BladeRadius));
	const auto AgeAt = [&](float Distance)
	{
		const bool bForward = Distance >= 0.f;
		const float Extent = bForward ? SeamFront : SeamBack;
		const float Fraction = FMath::Abs(Distance) / FMath::Max(1.f, Extent);
		// 칼 양쪽의 처음 구간은 같은 프레임에 나타남, 생성 시각이 음수면 잔상 가운데에 불투명도 계단이 생김
		const float Initial = bForward ? .065f : .32f;
		const float Born = Sweep * (bForward ? .89f : .76f) * Ease(Initial, 1.f, Fraction);
		return FMath::Max(0.f, Time - Born);
	};

	// 닫힌 타원 단면 하나가 안료 · 은빛 베기 · 마르는 가장자리를 함께 그림
	// 칼 양쪽으로 실제 두께가 있고 윤곽과 월드 축은 카메라와 상관없음
	FInkMesh Mesh;
	constexpr int32 Stations = 68, Sectors = 20, Stride = Sectors + 1;
	constexpr float DepthRatio = .65f;
	Mesh.Pos.Reserve((Stations + 1) * Stride);
	Mesh.Indices.Reserve(Stations * Sectors * 6);
	Mesh.UV.Reserve((Stations + 1) * Stride);
	Mesh.Meta.Reserve((Stations + 1) * Stride);
	Mesh.Data.Reserve((Stations + 1) * Stride);
	FVector2D Ring[Stride];
	for (int32 J = 0; J <= Sectors; ++J)
	{
		const float Angle = 2.f * PI * (J % Sectors) / Sectors;
		Ring[J] = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle) * DepthRatio);
	}
	const float Back = SeamBack * BackReveal, Front = SeamFront * FrontReveal;
	for (int32 I = 0; I <= Stations; ++I)
	{
		const float T = float(I) / Stations;
		const float D = FMath::Lerp(-Back, Front, T);
		const float U = FMath::Clamp((SeamBack + D) / Span, 0.f, 1.f);
		const float Age = AgeAt(D);
		const float Heel = FMath::Min(1.f, T / .19f);
		const float Tip = FMath::Min(1.f, (1.f - T) / .40f);
		const float Load = .87f + .09f * FMath::Sin(PI * U) + .04f * FMath::Sin(18.f * U + .4f);
		const float Width =
			FMath::Min(InkScale * .88f, (Back + Front) * .155f) * Heel * Tip * Load * (1.f - .42f * Ease(.105f, .270f, Age));
		const FVector Center = OpeningPivot + SeamAxis * D;
		for (int32 J = 0; J <= Sectors; ++J)
		{
			const FVector Offset = SeamAcross * Ring[J].X + Face * Ring[J].Y;
			Mesh.Pos.Add(Center + Width * Offset);
			Mesh.UV.Add({U, float(J) / Sectors});
			Mesh.Meta.Add({T, Age});
			Mesh.Data.Add(FLinearColor(static_cast<float>(InkBody) / 8.f, DepthRatio, 0.f, 1.f));
			if (I && J)
			{
				const int32 K = Mesh.Pos.Num() - 1;
				Mesh.Indices.Append({K - Stride - 1, K - Stride, K, K - Stride - 1, K, K - 1});
			}
		}
	}
	// 실제 베기에 가장 가까운 바닥만 먹을 흘리고 접촉 평면을 따라감
	for (int32 I = 0; I < UE_ARRAY_COUNT(GroundTrace); ++I)
	{
		const FGroundPoint& G = GroundTrace[I];
		const float S = float(I) / (UE_ARRAY_COUNT(GroundTrace) - 1);
		const float D = FMath::Lerp(-SeamBack, SeamFront, S), Age = AgeAt(D);
		const FVector Along = FVector::VectorPlaneProject(SeamAxis, G.Normal).GetSafeNormal();
		const FVector Across = FVector::CrossProduct(G.Normal, Along);
		const float R = Scale * G.Strength * Ease(.008f, .060f, Age) * FMath::Max(0.f, 1.f - Ease(.12f, .185f, Age));
		const FVector P = G.Center + Along * (R * .28f) + G.Normal * (R * .032f);
		const FVector Long = Along * (R * (.31f + .12f * FMath::Sin(4.f * I)));
		const FVector Short = (Across + G.Normal * .21f) * (R * .043f);
		Mesh.Pair(P - Long - Short, P - Long + Short, 0.f, Time, Age, FloorGrain, .28f, false);
		Mesh.Pair(P + Long - Short, P + Long + Short, 1.f, Time, Age, FloorGrain, .28f, true);
	}
	for (int32 H = 0; H < FMath::Max(1, StrokeContacts.Num()); ++H)
	{
		const bool bHit = StrokeContacts.IsValidIndex(H);
		const FVector P = bHit ? StrokeContacts[H].Point - GetActorLocation() : OpeningPivot;
		const float Age = bHit ? FMath::Max(0.f, OpeningAge - StrokeContacts[H].Time) : .3f;
		const float R = bHit ? Scale * (1.f - Ease(.025f, .088f, Age)) : 0.f;
		constexpr float Lengths[] = {.79f, .52f, .19f, .13f};
		for (int32 J = 0; J < 4; ++J)
		{
			const FVector Along = J < 2 ? SeamAxis : SeamAcross;
			const FVector Across = J < 2 ? SeamAcross : SeamAxis;
			const FVector Tip = P + Along * (Lengths[J] * R * (J % 2 ? -1.f : 1.f));
			const FVector Width = Across * (R * (J < 2 ? .063f : .035f));
			Mesh.Pair(P - Width, P + Width, 0.f, Time, Age, ContactLight, 1.f, false);
			Mesh.Pair(Tip, Tip, 1.f, Time, Age, ContactLight, 1.f, true);
		}
	}
	if (!StrokeContacts.IsEmpty())
	{
		MaskInkAtContacts(Mesh.Pos, Mesh.Data);
	}
	Mesh.Submit(OpeningBrush);
}

void ATGFreeInkSlash::AddAwakeContact(const FVector& HitPoint)
{
	if (bOpeningCut && bAwakeBrush && IsBladeStrokeAlive())
	{
		StrokeContacts.Add({HitPoint, FMath::Max(0.f, OpeningAge)});
		if (FParse::Param(FCommandLine::Get(), TEXT("BAAudit")))
		{
			UE_LOG(LogTemp, Display, TEXT("AWAKE_INK_CONTACT stage=%d"), WideCutStage);
		}
	}
}

void ATGFreeInkSlash::MaskInkAtContacts(const TArray<FVector>& Vertices, TArray<FLinearColor>& Colors) const
{
	for (const FInkContact& Contact : StrokeContacts)
	{
		const FVector LocalHit = Contact.Point - GetActorLocation();
		for (int32 I = 0; I < Vertices.Num(); ++I)
		{
			const FVector Delta = Vertices[I] - LocalHit;
			const double HorizontalSq = Delta.SizeSquared2D() / FMath::Square(BladeRadius * .56f);
			const double Vertical = Delta.Z / (BladeRadius * .80f);
			const float Openness = 1.f - FMath::SmoothStep(.05f, 1.32f, float(HorizontalSq + Vertical * Vertical));
			Colors[I].B = FMath::Max(Colors[I].B, Openness);
		}
	}
}

ATGFreeInkSlash::FBladeKey ATGFreeInkSlash::SampleGuide(float U) const
{
	if (U <= 0.f || Guide.Num() == 1)
	{
		return Guide[0];
	}
	if (U >= Guide.Last().U)
	{
		return Guide.Last();
	}
	int32 Lo = 0, Hi = Guide.Num() - 1;
	while (Hi - Lo > 1)
	{
		const int32 Middle = (Lo + Hi) / 2;
		if (Guide[Middle].U < U)
		{
			Lo = Middle;
		}
		else
		{
			Hi = Middle;
		}
	}
	const FBladeKey &A = Guide[Lo], &B = Guide[Hi];
	const float Fraction = (U - A.U) / (B.U - A.U);
	const FVector D = FMath::Lerp(A.Direction, B.Direction, Fraction).GetSafeNormal();
	return {U, FMath::Lerp(A.Center, B.Center, Fraction), D, WidthAxis(D, FMath::Lerp(A.Across, B.Across, Fraction)),
		FMath::Lerp(A.Born, B.Born, Fraction), FMath::Lerp(A.Pressure, B.Pressure, Fraction)};
}

void ATGFreeInkSlash::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds * FMath::Clamp(PlayRate, .05f, 4.f);
	if (Elapsed >= .88f)
	{
		Brush->ClearAllMeshSections();
		SetActorTickEnabled(false);
		return;
	}
	DrawStroke(Elapsed);
}

void ATGFreeInkSlash::DrawStroke(float Time)
{
	FInkMesh Mesh;
	const bool bTracked = !Guide.IsEmpty();
	const float Front = bTracked ? Guide.Last().U : 1.f;
	const auto DistanceAt = [&](float U) { return BladeRadius * 1.45f * U / (1.f - U); };
	const float TurnBlend = TurnTime >= 0.f ? Ease(0.f, .071f, Time - TurnTime) : 0.f;
	const auto AgeAt = [&](float U)
	{
		if (!bTracked)
		{
			return Time - Emission(U);
		}
		const FBladeKey Key = SampleGuide(U);
		const float Backstroke = 1.f - Ease(TurnDistance - 3.f, TurnDistance + 25.f, DistanceAt(U));
		return Time - Key.Born + .016f + .108f * (1.f - Key.Pressure) + .29f * TurnBlend * Backstroke;
	};
	// 마지막 몇 cm만 지금 붓끝까지 줄임, 칼 호의 새 부분이 들어와도 먼저 찍힌 폭은 그대로임
	const auto HeadPressure = [&](float U)
	{
		if (!bTracked)
		{
			return 1.f;
		}
		const float Station = DistanceAt(U);
		const float NearTurn = 1.f - Ease(0.f, BladeRadius * .42f, FMath::Abs(Station - TurnDistance));
		const float Lift = 1.f - .85f * TurnBlend * NearTurn;
		return Lift * SampleGuide(U).Pressure * FMath::Lerp(.035f, 1.f, Ease(0.f, 37.f * BrushScale, TravelDistance - Station));
	};
	constexpr int32 Slices = 126;
	for (int32 Layer = 0; Layer <= 2; ++Layer)
	{
		const int32 Count = Layer == 1 ? UE_ARRAY_COUNT(Hair) : 1;
		for (int32 H = 0; H < Count; ++H)
		{
			const FStrand& S = Hair[H];
			const float From = Layer == 1 ? S.Start : 0.f, To = Layer == 1 ? S.End : 1.f;
			if (Front <= From)
			{
				continue;
			}
			const int32 Steps = FMath::Max(12, FMath::CeilToInt(Slices * (To - From)));
			const float LastU = FMath::Min(Front, To);
			TArray<float, TInlineAllocator<256>> Stations;
			Stations.Add(From);
			if (bTracked)
			{
				// 회전 표본 하나하나가 잰 베기의 실제 꼭짓점, 고정 간격으로 나누면 긴 베기의 먼 끝이 성기게 됨
				for (const FBladeKey& Key : Guide)
				{
					if (Key.U > From && Key.U < LastU)
					{
						Stations.Add(Key.U);
					}
				}
			}
			else
			{
				for (int32 I = 1; I < Steps; ++I)
				{
					Stations.Add(FMath::Lerp(From, To, float(I) / Steps));
				}
			}
			Stations.Add(LastU);
			for (int32 I = 0; I < Stations.Num(); ++I)
			{
				const float U = Stations[I], V = (U - From) / (To - From);
				const float Age = AgeAt(U) + (Layer == 2 && !bTracked ? .046f * Ease(.08f, .84f, U) : 0.f);
				const FVector Fwd = Tangent(U), Across = CrossStroke(Fwd);
				const float Width = (Breadth(U) + (bTracked ? 24.f * Ease(.24f, .60f, U) : 0.f)) * HeadPressure(U);
				FVector Center = Path(U) + (bTracked ? .14f : 1.f) * Drift(U, FMath::Max(Age, 0.f));
				const float Nib = bTracked ? 1.f : Ease(-.003f, .040f, Age);
				float Low = Width * FMath::Lerp(.26f, -.76f, Nib);
				float High = Width * FMath::Lerp(.26f, .57f, Nib);
				if (Layer == 1)
				{
					const float Fray = Ease(.015f, .27f, Age), Arc = FMath::Sin(PI * V);
					const float Fork = Width * (S.Offset + .18f * FMath::Sin(7.f * V + S.Seed * 9.f) * Arc) +
						(S.Peel + 11.f * FMath::Sin(6.f * V + S.Seed * 6.f)) * Fray * Arc;
					Center += Across * Fork + Fwd * (S.Seed * 22.f * Arc * Fray) +
						FVector(0, S.Depth * (.3f + Fray) + 11.f * Fray * FMath::Sin(PI * V), 0);
					const float BrushWidth = S.Width * FMath::Pow(FMath::Max(0.f, Arc), .64f) * (1.f - .53f * Fray) * HeadPressure(U);
					Low = -BrushWidth;
					High = BrushWidth;
				}
				else if (Layer == 2)
				{
					// 젖은 가장자리는 검은 자국 끝을 지나 이어짐
					Center += Across * (Width * (.14f + .15f * FMath::Sin(2.7f * U))) + FVector(0, 1.8f, 0) +
						Fwd * ((bTracked ? 0.f : 40.f) * Ease(.64f, 1.f, U));
					const float Radius =
						(.30f + 2.15f * FMath::Sin(PI * U)) * (1.f - .67f * Ease(.05f, .28f, Age)) * Ease(-.002f, .029f, Age);
					const float EdgeWidth = Radius * (bTracked ? .55f * HeadPressure(U) * (1.f - .70f * Ease(.05f, .19f, Age)) : 1.f);
					Low = -EdgeWidth;
					High = EdgeWidth;
				}
				Mesh.Pair(Center + Across * Low, Center + Across * High, V, Age, U, Layer, Layer == 1 ? S.Seed : .50f, I > 0);
			}
		}
	}
	// 마른 조각마다 떨어지는 점과 비스듬한 힘이 따로 있음
	FRandomStream R(28713);
	for (int32 N = 0; N < 38; ++N)
	{
		const float U = R.FRandRange(.025f, .83f), Side = R.FRandRange(-1.f, 1.f);
		const float Age = AgeAt(U) - R.FRandRange(.034f, .125f);
		const float Life = R.FRandRange(.13f, .36f), Speed = R.FRandRange(75.f, 260.f);
		const float Slip = R.FRandRange(32.f, 115.f), Depth = R.FRandRange(-60.f, 60.f);
		const float Length = R.FRandRange(3.f, 17.f), Width = R.FRandRange(.8f, 3.2f);
		const float Seed = R.FRand();
		if (U > Front || Age < 0.f || Age >= Life)
		{
			continue;
		}
		const FVector Fwd = Tangent(U), Across = CrossStroke(Fwd);
		const FVector Velocity = Fwd * Speed + Across * (Slip * Side) + FVector(0, Depth, 0);
		const float Phase = Age / Life, Size = Ease(0.f, .11f, Phase) * (1.f - Ease(.52f, 1.f, Phase));
		const FVector Center =
			Path(U) + Across * (Side * Breadth(U) * .9f) + Velocity * (Age - .7f * Age * Age) + FVector(0, 0, -91.f * Age * Age);
		const FVector Stroke = Velocity.GetSafeNormal() * Length * Size;
		for (int32 J = 0; J < 4; ++J)
		{
			const float V = J / 3.f;
			const float Thick = FMath::Sin(PI * V) * Width * Size;
			const FVector P = Center + Stroke * (V - .5f) + Across * (1.2f * Size * FMath::Sin(PI * V));
			Mesh.Pair(P - Across * Thick, P + Across * Thick, V, Age, U, 3, Seed, J > 0);
		}
	}
	if (!Guide.IsEmpty())
	{
		for (int32 I = 0; I < Mesh.Pos.Num(); I += 2)
		{
			const float U = Mesh.Meta[I].Y;
			const FBladeKey Key = SampleGuide(U);
			const FVector Mid = Path(U), Fwd = Tangent(U), Up = WidthAxis(Fwd, CrossStroke(Fwd));
			const FVector Side = FVector::CrossProduct(Up, Fwd);
			const FVector WorldSide = FVector::CrossProduct(Key.Across, Key.Direction);
			for (int32 J = I; J < I + 2; ++J)
			{
				const FVector Rel = Mesh.Pos[J] - Mid;
				Mesh.Pos[J] = Key.Center +
					BrushScale *
						(Key.Direction * FVector::DotProduct(Rel, Fwd) + 1.24f * Key.Across * FVector::DotProduct(Rel, Up) +
							WorldSide * FVector::DotProduct(Rel, Side));
				Mesh.Data[J].B = bAwakeBrush ? 1.f : 0.f;
			}
		}
	}
	Brush->CreateMeshSection_LinearColor(0, Mesh.Pos, Mesh.Indices, {}, Mesh.UV, Mesh.Meta, {}, {}, Mesh.Data, {}, false, false);
}

#include "CombatFX/TGBasicAttackFX.h"
#include "TGFreeInkSlash.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Camera/PlayerCameraManager.h"
#include "CheonmaHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Enemy/EnemyCharacter.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"
#include "TGPlayerCharacter.h"

namespace TGBasicFX
{
	// 각성 평타 이펙트를 수묵 톤 흑백에서 빼는 스텐실 값, 플레이어 7 · 적 8과 겹치지 않게 둠
	constexpr int32 AccentStencil = 9;
	// 휘두름 한 번을 곡선으로 나눌 때 표본 사이 조각 수
	constexpr int32 Subdivide = 4;
	constexpr int32 MaxSprites = 640;

	// 타수별 붓 폭 배율, 마지막 타는 손잡이 가까이까지 덮음
	float CoverageScale(int32 Index, int32 Count)
	{
		if (Count > 0 && Index >= Count)
		{
			return 1.18f;
		}
		static const float Scales[] = {1.f, 1.f, 1.06f, 1.12f};
		return Scales[FMath::Clamp(Index - 1, 0, 3)];
	}

	FVector CatmullRom(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, float T)
	{
		const float T2 = T * T;
		const float T3 = T2 * T;
		return 0.5f * ((2.f * P1) + (-P0 + P2) * T + (2.f * P0 - 5.f * P1 + 4.f * P2 - P3) * T2 + (-P0 + 3.f * P1 - 3.f * P2 + P3) * T3);
	}

	// 셰이더가 먹 조각 종류를 나누는 값, 바닥 먹은 먹 폭발 셰이더를 씀
	float TypeCode(uint8 Type)
	{
		static const float Codes[] = {0.05f, 0.3f, 0.55f, 0.8f, 0.05f, 1.f};
		return Codes[FMath::Min<uint8>(Type, 5)];
	}

	template <typename T>
	void LoadSet(TArray<TObjectPtr<T>>& Out, const TCHAR* Prefix, int32 Count)
	{
		if (Out.Num() > 0)
		{
			return;
		}
		for (int32 Index = 1; Index <= Count; ++Index)
		{
			const FString Path =
				FString::Printf(TEXT("/Game/Taegeuk/Audio/Player/Combat/BasicAttack/%s_%02d.%s_%02d"), Prefix, Index, Prefix, Index);
			if (T* Asset = LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Out.Add(Asset);
			}
		}
	}
}

UTGBasicAttackFX::UTGBasicAttackFX()
{
	PrimaryComponentTick.bCanEverTick = true;
	// 애니메이션이 칼 위치를 정한 뒤에 읽어야 궤적이 칼과 어긋나지 않음
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UTGBasicAttackFX::LoadDefaults()
{
	if (!TrailMaterial)
	{
		TrailMaterial =
			LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/StrokeMaterials/M_BA_Trail.M_BA_Trail"));
	}
	if (!HitMaterial)
	{
		HitMaterial =
			LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/StrokeMaterials/M_BA_HitInk.M_BA_HitInk"));
	}
	if (!GroundMaterial)
	{
		GroundMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/M_BA_GroundInk.M_BA_GroundInk"));
	}
	if (!FlashMaterial)
	{
		FlashMaterial = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/M_BA_HitFlash.M_BA_HitFlash"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	EchoMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/M_BA_BladeEcho.M_BA_BladeEcho"));
	PoseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/M_BA_InkPose.M_BA_InkPose"));
	SweepMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/M_BA11_Cut.M_BA11_Cut"));
	InkMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/M_BA11_Deposit.M_BA11_Deposit"));
	AwakeSilverContact =
		LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/M_AwakeSilverContact.M_AwakeSilverContact"));
	GroundWakeMaterial =
		LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/M_BA_GroundWake.M_BA_GroundWake"));
	TGBasicFX::LoadSet(EdgeSounds, TEXT("SW_Attack_Pass"), 2);
	TGBasicFX::LoadSet(DeepEdgeSounds, TEXT("SW_Attack_Pass"), 2);
	TGBasicFX::LoadSet(AwakeEdgeSounds, TEXT("SW_Attack_AwakePass"), 2);
	TGBasicFX::LoadSet(LongEdgeSounds, TEXT("SW_Attack_FinishPass"), 2);
	TGBasicFX::LoadSet(TouchReturnSounds, TEXT("SW_Attack_HitRoom"), 2);
	TGBasicFX::LoadSet(GroundSounds, TEXT("SW_Attack_GroundBrush"), 2);
	TGBasicFX::LoadSet(LightImpactSounds, TEXT("SW_Attack_HitLight"), 4);
	TGBasicFX::LoadSet(MediumImpactSounds, TEXT("SW_Attack_HitMedium"), 4);
	TGBasicFX::LoadSet(FinisherImpactSounds, TEXT("SW_Attack_HitFinish"), 3);
	TGBasicFX::LoadSet(AwakenImpactSounds, TEXT("SW_Attack_AwakeHit"), 4);
	TGBasicFX::LoadSet(AwakenFinisherSounds, TEXT("SW_Attack_AwakeHitFinish"), 3);
	for (const TCHAR* Name : {TEXT("Near"), TEXT("Deep"), TEXT("Finish")})
	{
		const FString Path =
			FString::Printf(TEXT("/Game/Taegeuk/Audio/Player/Combat/BasicAttack/SW_Attack_Contact_%s.SW_Attack_Contact_%s"), Name, Name);
		ReferenceHitSounds.Add(LoadObject<USoundBase>(nullptr, *Path));
	}
}

void UTGBasicAttackFX::BeginPlay()
{
	Super::BeginPlay();
	Player = Cast<ATGPlayerCharacter>(GetOwner());
	if (!Player)
	{
		SetComponentTickEnabled(false);
		return;
	}
	LoadDefaults();

	// 칼 메시: 긴 축(Y)의 두 끝 중 오른손에 가까운 쪽이 손잡이
	TArray<UStaticMeshComponent*> Meshes;
	Player->GetComponents(Meshes);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		if (Mesh && Mesh->GetName().Contains(TEXT("sword"), ESearchCase::IgnoreCase))
		{
			Sword = Mesh;
			break;
		}
	}
	if (Sword && Sword->GetStaticMesh())
	{
		const FBox Box = Sword->GetStaticMesh()->GetBoundingBox();
		const FTransform Transform = Sword->GetComponentTransform();
		const FVector EndMin = Transform.TransformPosition(FVector(0.f, Box.Min.Y, 0.f));
		const FVector EndMax = Transform.TransformPosition(FVector(0.f, Box.Max.Y, 0.f));
		const FVector Hand = Player->GetMesh() ? Player->GetMesh()->GetSocketLocation(TEXT("hand_r")) : Player->GetActorLocation();
		const bool bMinIsHilt = FVector::DistSquared(EndMin, Hand) < FVector::DistSquared(EndMax, Hand);
		BladeHiltY = bMinIsHilt ? Box.Min.Y : Box.Max.Y;
		BladeTipY = bMinIsHilt ? Box.Max.Y : Box.Min.Y;
	}

	if (Sword)
	{
		bMeasuredSockets = Sword->DoesSocketExist(TEXT("Top")) && Sword->DoesSocketExist(TEXT("Bottom"));
		if (Player->GetMesh())
		{
			AddTickPrerequisiteComponent(Player->GetMesh());
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("BAAudit")))
		{
			const FTGBladePose Pose = ReadBladePose();
			UE_LOG(LogTemp, Display, TEXT("BA8_RIG mesh=%s top_bottom=%d blade_cm=%.2f"), *GetNameSafe(Sword->GetStaticMesh()),
				int(bMeasuredSockets), FVector::Distance(Pose.Tip, Pose.Root));
		}
	}
	BasicMontage = MontageProperty(TEXT("BasicAttackComboMontage"));
	AwakenMontage = MontageProperty(TEXT("AwakenAttackComboMontage"));
	DashMontage = MontageProperty(TEXT("DodgeAttackMontage"));
	ForwardMontage = MontageProperty(TEXT("ForwardAttackMontage"));
	CounterMontage = MontageProperty(TEXT("CounterAttackMontage"));
	CollectHitTimes(BasicMontage, BasicHitTimes);
	CollectHitTimes(AwakenMontage, AwakenHitTimes);
	if (Sword)
	{
		AcquireInkSlash();
	}

	// 궤적 · 적중 먹은 플레이어를 따라가지 않게 월드 좌표로 그리는 메시
	auto MakeMesh = [this](const TCHAR* Name, UMaterialInterface* Material, int32 Sections)
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Player, Name);
		Mesh->SetupAttachment(Player->GetRootComponent());
		Mesh->SetUsingAbsoluteLocation(true);
		Mesh->SetUsingAbsoluteRotation(true);
		Mesh->SetUsingAbsoluteScale(true);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCastShadow(false);
		Mesh->SetTranslucentSortPriority(3);
		Mesh->SetCustomDepthStencilValue(TGBasicFX::AccentStencil);
		Mesh->RegisterComponent();
		Mesh->SetWorldTransform(FTransform::Identity);
		for (int32 Section = 0; Section < Sections; ++Section)
		{
			Mesh->SetMaterial(Section, Material);
		}
		return Mesh;
	};
	if (InkMaterial)
	{
		InkMesh = MakeMesh(TEXT("TG_BasicInkPhrases"), InkMaterial, 1);
		InkMesh->SetTranslucentSortPriority(4);
	}
	if (SweepMaterial)
	{
		SweepMesh = MakeMesh(TEXT("TG_BasicBladeSweep"), SweepMaterial, 1);
		UMaterialInterface* LiveEdge =
			LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Taegeuk/Skills/FX/BasicAttack/M_BA9_LiveEdge.M_BA9_LiveEdge"));
		SweepMesh->SetMaterial(1, LiveEdge ? LiveEdge : SweepMaterial.Get());
	}
	TrailMesh = MakeMesh(TEXT("TG_BasicAttackTrail"), TrailMaterial, 2);
	HitMesh = MakeMesh(TEXT("TG_BasicAttackHitInk"), HitMaterial, 2);
	TrailMesh->SetMaterial(2, EchoMaterial);
	HitMesh->SetMaterial(2, GroundWakeMaterial);
	HitMesh->SetMaterial(1, GroundMaterial ? GroundMaterial.Get() : HitMaterial.Get());

	// 맵에 있는 적과 나중에 나오는 적마다 플레이어가 주는 피해를 들음
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		Watch(*It);
	}
	SpawnHandle =
		GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UTGBasicAttackFX::HandleActorSpawned));
}

void UTGBasicAttackFX::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SweepMesh)
	{
		SweepMesh->DestroyComponent();
	}
	for (ATGFreeInkSlash* FX : FreeSlashes)
	{
		if (IsValid(FX))
		{
			FX->Destroy();
		}
	}
	FreeSlashes.Reset();
	if (InkMesh)
	{
		InkMesh->DestroyComponent();
	}
	if (PoseEcho)
	{
		PoseEcho->DestroyComponent();
	}
	RestoreAllHitStops();
	RestoreAllHitFlashes();
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	for (const TWeakObjectPtr<AActor>& Actor : Watched)
	{
		if (Actor.IsValid())
		{
			Actor->OnTakeAnyDamage.RemoveDynamic(this, &UTGBasicAttackFX::HandleDamage);
		}
	}
	Watched.Reset();
	Super::EndPlay(EndPlayReason);
}

void UTGBasicAttackFX::HandleActorSpawned(AActor* Actor)
{
	Watch(Actor);
}

void UTGBasicAttackFX::Watch(AActor* Actor)
{
	if (!Actor || Actor == Player || Watched.Contains(Actor))
	{
		return;
	}
	if (Actor->IsA<AEnemyCharacter>() || Actor->FindComponentByClass<UCheonmaHealthComponent>())
	{
		Actor->OnTakeAnyDamage.AddUniqueDynamic(this, &UTGBasicAttackFX::HandleDamage);
		Watched.Add(Actor);
	}
}

UAnimMontage* UTGBasicAttackFX::MontageProperty(FName Name) const
{
	const FObjectProperty* Property = Player ? FindFProperty<FObjectProperty>(Player->GetClass(), Name) : nullptr;
	return Property ? Cast<UAnimMontage>(Property->GetObjectPropertyValue_InContainer(Player)) : nullptr;
}

void UTGBasicAttackFX::CollectHitTimes(const UAnimMontage* Montage, TArray<float>& Out) const
{
	Out.Reset();
	if (!Montage)
	{
		return;
	}
	// 팀 판정과 같은 이름(Hit): 노티파이 클래스가 있으면 그 이름, 없으면 노티파이 이름
	for (const FAnimNotifyEvent& Event : Montage->Notifies)
	{
		const FName Name = Event.Notify ? FName(*Event.Notify->GetNotifyName()) : Event.NotifyName;
		if (Name == TEXT("Hit"))
		{
			Out.AddUnique(Event.GetTriggerTime());
		}
	}
	Out.Sort();
}

bool UTGBasicAttackFX::InStrikeWindow(const UAnimMontage* Montage, const TArray<float>& Times) const
{
	const UAnimInstance* AnimInstance = Player && Player->GetMesh() ? Player->GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance || !Montage || Times.Num() == 0)
	{
		return true;
	}
	const float Position = AnimInstance->Montage_GetPosition(Montage);
	for (const float Time : Times)
	{
		if (Position >= Time - StrikeLead && Position <= Time + StrikeTail)
		{
			return true;
		}
	}
	return false;
}

bool UTGBasicAttackFX::IsAwakened() const
{
	const FBoolProperty* Property = Player ? FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("bIsAwakened")) : nullptr;
	return Property && Property->GetPropertyValue_InContainer(Player);
}

bool UTGBasicAttackFX::IsFinalAttacking() const
{
	const FBoolProperty* Property = Player ? FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("bIsFinalAttacking")) : nullptr;
	return Property && Property->GetPropertyValue_InContainer(Player);
}

ETGMeleeKind UTGBasicAttackFX::CurrentMeleeKind(int32& OutIndex, int32& OutCount) const
{
	OutIndex = 1;
	OutCount = 5;
	const UAnimInstance* AnimInstance = Player && Player->GetMesh() ? Player->GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance)
	{
		return ETGMeleeKind::None;
	}
	auto IsActive = [AnimInstance](const UAnimMontage* Montage) { return Montage && AnimInstance->Montage_IsActive(Montage); };
	UAnimMontage* Combo = IsActive(AwakenMontage) ? AwakenMontage.Get() : (IsActive(BasicMontage) ? BasicMontage.Get() : nullptr);
	if (Combo)
	{
		// 구역 이름 Attack1 ~ Attack5(_Recovery)에서 타수를 읽음
		OutCount = 0;
		for (int32 Section = 0; Section < Combo->GetNumSections(); ++Section)
		{
			if (!Combo->GetSectionName(Section).ToString().EndsWith(TEXT("_Recovery")))
			{
				++OutCount;
			}
		}
		FString Name = AnimInstance->Montage_GetCurrentSection(Combo).ToString();
		Name.RemoveFromEnd(TEXT("_Recovery"));
		int32 Digits = 0;
		while (Digits < Name.Len() && FChar::IsDigit(Name[Name.Len() - 1 - Digits]))
		{
			++Digits;
		}
		OutIndex = Digits > 0 ? FCString::Atoi(*Name.Right(Digits)) : 1;
		return Combo == AwakenMontage ? ETGMeleeKind::Awaken : ETGMeleeKind::Basic;
	}
	// 회피 공격 · 전진 공격 · 반격은 3타 무게로 다룸
	OutIndex = 3;
	if (IsActive(DashMontage))
	{
		return ETGMeleeKind::Dash;
	}
	if (IsActive(ForwardMontage))
	{
		return ETGMeleeKind::Forward;
	}
	if (IsActive(CounterMontage))
	{
		return ETGMeleeKind::Counter;
	}
	return ETGMeleeKind::None;
}

void UTGBasicAttackFX::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Player)
	{
		return;
	}
	UpdateHitStop();
	UpdateHitFlashes();
	FadePoseEcho(GetWorld()->GetDeltaSeconds());
	if (!bEnabled)
	{
		for (ATGFreeInkSlash* FX : FreeSlashes)
		{
			if (IsValid(FX) && FX->IsBladeStrokeAlive())
			{
				FX->FinishBladeStroke();
			}
		}
		GuidedSlash.Reset();
		CueMontage.Reset();
		LastInkCue = INDEX_NONE;
		RestoreAllHitFlashes();
		if (InkMesh)
		{
			InkField.Clear(*InkMesh);
		}
		if (SweepMesh)
		{
			BladeSweep.Reset(*SweepMesh);
		}
		PendingCuts.Reset();
		Samples.Reset();
		Sprites.Reset();
		BuildTrail();
		BuildSprites();
		return;
	}
	if (bReplaceTeamTrails)
	{
		SuppressTeamTrails();
	}
	// DeltaTime은 플레이어 시간 배율이 걸린 값이라 역경직 동안 궤적이 같이 멈춤, 먹 조각은 0.2배까지만 느려짐
	const float WorldDt = GetWorld()->GetDeltaSeconds();
	UpdateBladeSweep(WorldDt);
	UpdateTrail(DeltaTime);
	if (InkMesh)
	{
		if (AwakeSilverContact)
		{
			UMaterialInterface* Surface = IsAwakened() ? AwakeSilverContact.Get() : InkMaterial.Get();
			if (InkMesh->GetMaterial(0) != Surface)
			{
				InkMesh->SetMaterial(0, Surface);
			}
		}
		InkField.Tick(*InkMesh, WorldDt);
	}
	UpdateSprites(FMath::Max(DeltaTime, WorldDt * 0.2f));
	BuildTrail();
	BuildSprites();
}

FTGBladePose UTGBasicAttackFX::ReadBladePose() const
{
	if (bMeasuredSockets)
	{
		return {Sword->GetSocketLocation(TEXT("Bottom")), Sword->GetSocketLocation(TEXT("Top")), Sword->GetComponentQuat()};
	}
	const FTransform Transform = Sword->GetComponentTransform();
	return {Transform.TransformPosition(FVector(0, BladeHiltY, 0)), Transform.TransformPosition(FVector(0, BladeTipY, 0)),
		Transform.GetRotation()};
}

ATGFreeInkSlash* UTGBasicAttackFX::AcquireInkSlash()
{
	for (ATGFreeInkSlash* FX : FreeSlashes)
	{
		if (IsValid(FX) && !FX->IsBladeStrokeAlive())
		{
			return FX;
		}
	}
	auto* FX = GetWorld()->SpawnActorDeferred<ATGFreeInkSlash>(
		ATGFreeInkSlash::StaticClass(), FTransform::Identity, Player, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (FX)
	{
		FX->bPlayOnBegin = false;
		FX->TraceGround.BindUObject(this, &UTGBasicAttackFX::FindFloor);
		FX->FinishSpawning(FTransform::Identity);
		FreeSlashes.Add(FX);
	}
	return FX;
}

void UTGBasicAttackFX::UpdateInkSlashes(float WorldDt, const FTGBladePose& Pose, UAnimMontage* Combo, int32 Stage, bool bAwake)
{
	const FVector Axis = (Pose.Tip - Pose.Root).GetSafeNormal();
	const FVector Edge = Pose.Tip;
	UAnimInstance* Anim = Combo ? Player->GetMesh()->GetAnimInstance() : nullptr;
	const float Pos = Anim ? Anim->Montage_GetPosition(Combo) : 0.f;
	if (!Combo && !FreeSlashes.IsEmpty() && IsValid(FreeSlashes[0]))
	{
		FreeSlashes[0]->PrepareBladeBrush(IsAwakened());
	}
	if (Combo != CueMontage.Get() || Pos < PreviousComboPosition - .06f)
	{
		LastInkCue = INDEX_NONE;
		GuidedSlash.Reset();
		CueMontage = Combo;
		if (Combo)
		{
			for (ATGFreeInkSlash* FX : FreeSlashes)
			{
				if (IsValid(FX))
				{
					FX->PrepareBladeBrush(bAwake);
				}
			}
		}
	}
	PreviousComboPosition = Pos;
	if (Anim)
	{
		const float Rate = FMath::Max(.01f, FMath::Abs(Anim->Montage_GetPlayRate(Combo) * Combo->RateScale));
		const TArray<float>& Times = bAwake ? AwakenHitTimes : BasicHitTimes;
		const FVector Motion = BladeSweep.Step();
		const int32 Section = Combo->GetSectionIndex(Anim->Montage_GetCurrentSection(Combo));
		for (int32 I = LastInkCue + 1; I < Times.Num(); ++I)
		{
			const float Until = (Times[I] - Pos) / Rate;
			if (Until > .050f)
			{
				break;
			}
			if (Until < -.035f || Combo->GetSectionIndexFromPosition(Times[I]) != Section)
			{
				continue;
			}
			if (Motion.Size() < FMath::Max(1.f, WorldDt * 200.f))
			{
				break;
			}
			if (ATGFreeInkSlash* FX = AcquireInkSlash(); FX && FX->HasBrush())
			{
				GuidedSlash = FX;
				GuideCutPosition = Times[I];
				GuideMontageRate = Rate;
				GuideEndPosition = Times[I] + Rate * (Stage == 5 ? .074f : .048f);
				LastInkCue = I;
				// 이름 표식과 피해 노티파이가 몇 ms 차이로 같이 오는 휘두름이 있어, 한 번 벤 것에는 붓 자국을 하나만 남김
				while (LastInkCue + 1 < Times.Num() && Times[LastInkCue + 1] - Times[I] < .070f * Rate &&
					Combo->GetSectionIndexFromPosition(Times[LastInkCue + 1]) == Section)
				{
					++LastInkCue;
				}
				const bool bLastCutInSection =
					!Times.IsValidIndex(LastInkCue + 1) || Combo->GetSectionIndexFromPosition(Times[LastInkCue + 1]) != Section;
				FX->BeginBladeStroke(
					Edge, Motion, Axis, Pose.Rotation, FVector::Dist(Pose.Tip, Pose.Root), Stage, bAwake, -Until, bLastCutInSection);
				if (FParse::Param(FCommandLine::Get(), TEXT("BAAudit")))
				{
					UE_LOG(LogTemp, Display, TEXT("BA12_BRUSH stage=%d awake=%d cue=%d lead=%.4f anchor=%.4f dot=%.4f"), Stage,
						int32(bAwake), I, Until, FVector::Dist(Edge, FX->GetActorLocation()),
						FVector::DotProduct(Motion.GetSafeNormal(), BladeSweep.Tangent()));
				}
			}
			break;
		}
	}
	if (bAwake && GuidedSlash.IsValid() && FMath::Abs(Pos - GuideCutPosition) <= .10f * GuideMontageRate)
	{
		for (const FPendingCut& Cut : PendingCuts)
		{
			if (Cut.bAwake && Cut.Stage == Stage)
			{
				GuidedSlash->AddAwakeContact(Cut.Point);
			}
		}
	}
	for (ATGFreeInkSlash* FX : FreeSlashes)
	{
		if (IsValid(FX) && FX->IsBladeStrokeAlive())
		{
			FX->AdvanceBladeStroke(WorldDt, Edge, Axis, Pose.Rotation, Anim && GuidedSlash.Get() == FX && Pos <= GuideEndPosition,
				(Pos - GuideCutPosition) / GuideMontageRate);
		}
	}
}

void UTGBasicAttackFX::UpdateBladeSweep(float WorldDt)
{
	if (!SweepMesh)
	{
		return;
	}
	int32 Stage = 1, Count = 5;
	const ETGMeleeKind Kind = CurrentMeleeKind(Stage, Count);
	const bool bAwake = Kind == ETGMeleeKind::Awaken;
	const bool bFree = !FreeSlashes.IsEmpty() && IsValid(FreeSlashes[0]) && FreeSlashes[0]->HasBrush();
	FTGBladePose Pose{};
	UAnimMontage* Montage = nullptr;
	if (Sword && !IsFinalAttacking() && (bAwake || Kind == ETGMeleeKind::Basic) && Stage >= 1 && Stage <= 5)
	{
		const bool bWindow = bAwake ? InStrikeWindow(AwakenMontage, AwakenHitTimes) : InStrikeWindow(BasicMontage, BasicHitTimes);
		Pose = ReadBladePose();
		Montage = bAwake ? AwakenMontage.Get() : BasicMontage.Get();
		AirChips += BladeSweep.Observe(Pose, Stage, bAwake, bWindow, WorldDt, InkField, !bFree);
	}
	else
	{
		BladeSweep.End();
	}
	if (bFree)
	{
		UpdateInkSlashes(WorldDt, Pose, Montage, Stage, bAwake);
	}
	for (const FPendingCut& Cut : PendingCuts)
	{
		FVector Direction = BladeSweep.Tangent();
		if (Direction.IsNearlyZero() && Sword)
		{
			const FTGBladePose ContactPose = ReadBladePose();
			Direction = ContactPose.Tip - ContactPose.Root;
		}
		if (!Direction.IsNearlyZero())
		{
			InkField.Contact(Cut.Point, Direction.GetSafeNormal(), Cut.View, Cut.Stage, Cut.bAwake);
		}
	}
	PendingCuts.Reset();
	BladeSweep.Draw(*SweepMesh, WorldDt, !bFree);
}

void UTGBasicAttackFX::UpdateTrail(float Dt)
{
	for (FTGBladeSample& Sample : Samples)
	{
		Sample.Age += Dt / FMath::Max(Sample.Life, 0.01f);
	}
	Samples.RemoveAll([](const FTGBladeSample& Sample) { return Sample.Age >= (Sample.bHasEcho ? 1.48f : 1.f); });

	int32 Index = 1;
	int32 Count = 5;
	const ETGMeleeKind Kind = CurrentMeleeKind(Index, Count);
	const bool bCombo = Kind == ETGMeleeKind::Basic || Kind == ETGMeleeKind::Awaken;
	const int32 Stage = bCombo ? (Kind == ETGMeleeKind::Awaken ? 10 : 0) + Index : INDEX_NONE;
	if (LastAccentStage != Stage)
	{
		LastAccentStage = Stage;

		bEmitting = false;
		bPlayedEdge = false;
		bBrushedGround = false;
		TravelToNextChip = 0.f;
	}
	if (Kind != ETGMeleeKind::Awaken || Index < Count)
	{
		bFinisherCutPlayed = false;
	}
	if (!Sword || Kind == ETGMeleeKind::None || IsFinalAttacking())
	{
		bEmitting = false;
		bHavePrevTip = false;
		LiveTrailSamples = Samples.Num();
		return;
	}
	const FTransform Transform = Sword->GetComponentTransform();
	const FVector Tip = Transform.TransformPosition(FVector(0.f, BladeTipY, 0.f));
	const FVector Hilt = Transform.TransformPosition(FVector(0.f, BladeHiltY, 0.f));
	if (!bHavePrevTip)
	{
		PrevTip = Tip;
		bHavePrevTip = true;
		return;
	}
	// 역경직 중(시간이 거의 멈춤)에는 상태를 그대로 둠
	if (Dt <= 1e-4f)
	{
		return;
	}
	const FVector Velocity = (Tip - PrevTip) / Dt;
	const float Speed = Velocity.Size();
	PrevTip = Tip;
	if (Speed > 1.f)
	{
		SwingDir = FMath::Lerp(SwingDir, Velocity.GetSafeNormal(), 0.6f).GetSafeNormal();
	}
	const bool bWasEmitting = bEmitting;
	// 콤보는 실제로 베는 구간에서만 그림
	bool bStrike = true;
	if (Kind == ETGMeleeKind::Basic)
	{
		bStrike = InStrikeWindow(BasicMontage, BasicHitTimes);
	}
	else if (Kind == ETGMeleeKind::Awaken)
	{
		bStrike = InStrikeWindow(AwakenMontage, AwakenHitTimes);
	}
	bEmitting = bStrike && (bEmitting ? Speed > StopSpeed : Speed > StartSpeed);
	if (!bEmitting)
	{
		LiveTrailSamples = Samples.Num();
		return;
	}
	if (!bWasEmitting)
	{
		// 휘두름 시작: 새 획으로 끊음, 휘두름 소리는 몽타주가 냄
		++StrokeCounter;
		++SwingEvents;
	}
	const bool bAwake = Kind == ETGMeleeKind::Awaken || IsAwakened();
	const bool bFinal = Index >= Count && (Kind == ETGMeleeKind::Basic || Kind == ETGMeleeKind::Awaken);
	const FVector Blade = (Tip - Hilt).GetSafeNormal();
	const float Coverage = FMath::Min((bAwake ? AwakenTrailCoverage : TrailCoverage) * (bCombo ? (Index == 4 ? .73f : .90f) : 1.f) *
			TGBasicFX::CoverageScale(Index, Count),
		0.97f);
	const float Extend =
		(bCombo ? TipExtend + (Index == 5 ? 32.f : (Index == 3 ? 25.f : 16.f)) : TipExtend) * (bFinal ? 1.6f : 1.f) * (bAwake ? 1.3f : 1.f);

	// 붓 몸통: 칼끝 너머에서 손잡이 쪽 Coverage까지, 옅은 번짐: 손잡이부터
	FTGBladeSample Sample;
	Sample.Outer = Tip + Blade * Extend;
	Sample.Inner = FMath::Lerp(Tip, Hilt, Coverage);
	Sample.SmearInner = Hilt;
	Sample.Life = (bAwake ? AwakenTrailLife : TrailLife) * (bFinal ? 1.4f : 1.f);
	Sample.Intensity = FMath::Clamp((Speed - StopSpeed) / 1400.f, 0.35f, 1.f);
	Sample.Stroke = StrokeCounter;
	Sample.bAwake = bAwake;
	Sample.bHasEcho = bCombo && EchoMaterial;
	if (bCombo && !bPlayedEdge)
	{
		const auto& Sounds = bFinal ? LongEdgeSounds : (bAwake ? AwakeEdgeSounds : (Index >= 3 ? DeepEdgeSounds : EdgeSounds));
		if (Kind != ETGMeleeKind::Awaken || ReferenceHitSounds.IsEmpty())
		{
			PlayRandom(Sounds, bFinal ? .67f : (Index == 3 ? .53f : .33f), 32.f);
		}
		bPlayedEdge = true;
		++EdgeEvents;
		if (Index == 3 || bFinal)
		{
			CapturePoseEcho(bAwake);
		}
	}
	if (bCombo && !bBrushedGround && GroundWakeMaterial)
	{
		TryGroundWake(Tip, Index, bAwake);
	}
	if (bCombo && SweepMesh)
	{
		LiveTrailSamples = Samples.Num();
		return;
	}
	// 오래된 표본이 사라져도 붓털 무늬 위상은 획 시작점에 고정함
	const FTGBladeSample* Previous = Samples.Num() ? &Samples.Last() : nullptr;
	if (bCombo && bWasEmitting && Previous && GroundWakeMaterial && Previous->Stroke == StrokeCounter)
	{
		ShedBladeInk(Previous->Outer, Sample.Outer, Blade, Index, bAwake);
	}
	Sample.Travel =
		Previous && Previous->Stroke == StrokeCounter ? Previous->Travel + FVector::Dist(Previous->Outer, Sample.Outer) * 0.01f : 0.f;
	if (Kind == ETGMeleeKind::Awaken && Player->GetMesh()->GetAnimInstance())
	{
		const UAnimInstance* Anim = Player->GetMesh()->GetAnimInstance();
		const float Position = Anim->Montage_GetPosition(AwakenMontage);
		const float Rate = FMath::Abs(Anim->Montage_GetPlayRate(AwakenMontage) * AwakenMontage->RateScale);
		for (const float NotifyTime : AwakenHitTimes)
		{
			const float UntilHit = NotifyTime - Position;
			if (UntilHit >= 0.f && UntilHit <= 0.035f * Rate)
			{
				Sample.Lead = 1.f;
				++LeadSamples;
				break;
			}
		}
	}
	Samples.Add(Sample);
	LiveTrailSamples = Samples.Num();
}

void UTGBasicAttackFX::CapturePoseEcho(bool bAwake)
{
	USkeletalMeshComponent* Body = Player->GetMesh();
	if (!PoseMaterial || !Body || !Body->GetSkeletalMeshAsset())
	{
		return;
	}
	if (!PoseEcho)
	{
		PoseEcho = NewObject<UPoseableMeshComponent>(Player, TEXT("TG_BasicInkPose"));
		PoseEcho->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PoseEcho->SetGenerateOverlapEvents(false);
		PoseEcho->SetCastShadow(false);
		PoseEcho->bReceivesDecals = false;
		PoseEcho->SetTranslucentSortPriority(1);
		PoseEcho->RegisterComponent();
		PoseMID = UMaterialInstanceDynamic::Create(PoseMaterial, this);
	}
	if (PoseEcho->GetSkinnedAsset() != Body->GetSkinnedAsset())
	{
		PoseEcho->SetSkinnedAssetAndUpdate(Body->GetSkinnedAsset());
		for (int32 Slot = 0; Slot < PoseEcho->GetNumMaterials(); ++Slot)
		{
			PoseEcho->SetMaterial(Slot, PoseMID);
		}
	}
	// 나가는 자세를 월드 공간에 고정함, 실제 액터는 몽타주를 계속 재생함
	PoseEcho->SetWorldTransform(Body->GetComponentTransform());
	PoseEcho->CopyPoseFromSkeletalComponent(Body);
	PoseMID->SetVectorParameterValue(TEXT("Tint"),
		bAwake ? (AwakeSilverContact ? FLinearColor(.55f, .55f, .55f) : FLinearColor(.98f, .47f, .33f)) : FLinearColor(.78f, .76f, .65f));
	PoseEcho->SetCustomDepthStencilValue(TGBasicFX::AccentStencil);
	PoseEcho->SetRenderCustomDepth(bAwake);
	PoseMID->SetScalarParameterValue(TEXT("Flash"), .25f);
	PoseEcho->SetVisibility(true);
	PoseAge = 0.f;
	PoseLife = bAwake ? .077f : .062f;
	++PoseEvents;
}

void UTGBasicAttackFX::FadePoseEcho(float Dt)
{
	if (PoseLife <= 0.f || !PoseEcho)
	{
		return;
	}
	PoseAge += Dt;
	if (!bEnabled || IsFinalAttacking() || PoseAge >= PoseLife)
	{
		PoseEcho->SetVisibility(false);
		PoseLife = 0.f;
		return;
	}
	PoseMID->SetScalarParameterValue(TEXT("Flash"), .25f * (1.f - FMath::SmoothStep(0.f, 1.f, PoseAge / PoseLife)));
}

bool UTGBasicAttackFX::FindFloor(const FVector& Center, float Down, FHitResult& Hit) const
{
	const FVector Start = Center + FVector::UpVector * 30.f;
	const FVector End = Center - FVector::UpVector * Down;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BasicAttackFloor), false, Player);
	// 움직이는 바닥을 포함해 실제로 딛고 선 바닥을 먼저 씀
	const auto* Movement = Player->GetCharacterMovement();
	if (Movement && Movement->CurrentFloor.IsWalkableFloor())
	{
		if (auto* Base = Movement->CurrentFloor.HitResult.GetComponent())
		{
			if (Base->LineTraceComponent(Hit, Start, End, Query) && Hit.ImpactNormal.Z > .55f)
			{
				return true;
			}
		}
	}
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Query.bTraceComplex = true;
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, Start, End, Objects, Query);
	for (const auto& Candidate : Hits)
	{
		const auto* Surface = Candidate.GetComponent();
		if (Surface && !Cast<APawn>(Candidate.GetActor()) && Candidate.ImpactNormal.Z > .55f &&
			Surface->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
		{
			Hit = Candidate;
			return true;
		}
	}
	return false;
}

void UTGBasicAttackFX::AddGroundSprite(const FTGInkSprite& Sprite)
{
	if (Sprites.Num() >= TGBasicFX::MaxSprites)
	{
		Sprites.RemoveAt(0);
	}
	Sprites.Add(Sprite);
}

void UTGBasicAttackFX::ShedBladeInk(const FVector& Start, const FVector& End, const FVector& Blade, int32 Index, bool bAwake)
{
	const FVector Delta = End - Start;
	const float Distance = Delta.Size();
	if (Distance < 1.f || Distance > 300.f)
	{
		return;
	}
	const FVector Dir = Delta / Distance;
	// 빠른 칼도 자국 간격이 고르게 거리 기준으로 표본을 뜸
	const float Spacing = Index >= 3 ? 29.f : 40.f;
	FRandomStream BrushRandom(GetTypeHash(Start) ^ uint32(Index * 4759));
	int32 Added = 0;
	while (TravelToNextChip < Distance && Added < 5)
	{
		FTGInkSprite Chip;
		Chip.Type = 8;
		Chip.Variant = 2;
		Chip.Seed = BrushRandom.FRand();
		Chip.bAwake = bAwake;
		Chip.Pos = Start + Dir * TravelToNextChip - Blade * BrushRandom.FRandRange(1.f, 24.f);
		Chip.Axis = Dir;
		Chip.Vel = Dir * BrushRandom.FRandRange(103.f, 223.f) + Blade * BrushRandom.FRandRange(45.f, 140.f);
		Chip.Drag = 2.8f;
		Chip.Gravity = -135.f;
		Chip.Size = BrushRandom.FRandRange(1.4f, 3.8f) * (bAwake ? 1.22f : 1.f);
		Chip.Stretch = BrushRandom.FRandRange(3.1f, 7.4f);
		Chip.Intensity = BrushRandom.FRandRange(.57f, .96f);
		Chip.Life = BrushRandom.FRandRange(.18f, .39f) + (Index == 5 ? .11f : 0.f);
		AddGroundSprite(Chip);
		++Added;
		++AirChips;
		TravelToNextChip += Spacing * BrushRandom.FRandRange(.79f, 1.19f);
	}
	TravelToNextChip = FMath::Max(0.f, TravelToNextChip - Distance);
}

void UTGBasicAttackFX::TryGroundWake(const FVector& Tip, int32 Index, bool bAwake)
{
	const FVector Root = Player->GetActorLocation();
	const FVector Probe(Tip.X, Tip.Y, Root.Z);
	FHitResult Floor;
	if (!FindFloor(Probe, 146.f, Floor))
	{
		return;
	}
	const float Clearance = FVector::DotProduct(Tip - Floor.ImpactPoint, Floor.ImpactNormal);
	if (Clearance > (Index >= 3 ? 134.f : 106.f) || Clearance < -18.f)
	{
		return;
	}
	const FVector N = Floor.ImpactNormal;
	FVector Tangent = FVector::VectorPlaneProject(SwingDir, N).GetSafeNormal();
	if (Tangent.IsNearlyZero())
	{
		Tangent = FVector::VectorPlaneProject(Player->GetActorRightVector(), N).GetSafeNormal();
	}
	const FVector Side = FVector::CrossProduct(N, Tangent).GetSafeNormal();
	if (InkMesh)
	{
		const int32 Sign = Index % 2 ? 1 : -1;
		const float Reach = (Index == 5 ? 96.f : (Index == 3 ? 62.f : 41.f)) * (bAwake ? 1.12f : 1.f);
		const FVector Measured = FVector::VectorPlaneProject(BladeSweep.Tangent(), N).GetSafeNormal();
		if (!Measured.IsNearlyZero())
		{
			Tangent = Measured;
		}
		const FVector A = Floor.ImpactPoint + N * 2.7f;
		FHitResult MidFloor, EndFloor;
		const FVector Bend = Side * (Sign * Reach * .18f);
		const bool bConnected = Clearance < 61.f && FindFloor(A - Tangent * (Reach * .5f) + Bend + N * 45.f, 90.f, MidFloor) &&
			FindFloor(A - Tangent * Reach + N * 45.f, 90.f, EndFloor);
		if (bConnected && FVector::DotProduct(MidFloor.ImpactNormal, N) > .93 && FVector::DotProduct(EndFloor.ImpactNormal, N) > .93 &&
			FMath::Abs(FVector::DotProduct(EndFloor.ImpactPoint - A, N)) < 21.f)
		{
			InkField.Ground(EndFloor.ImpactPoint + EndFloor.ImpactNormal * 3.f, MidFloor.ImpactPoint + MidFloor.ImpactNormal * 3.f, A, N,
				Index, bAwake);
			++GroundFilaments;
		}
		if (!GroundSounds.IsEmpty())
		{
			UGameplayStatics::PlaySoundAtLocation(
				this, GroundSounds[FMath::RandHelper(GroundSounds.Num())], A, Index == 5 ? .31f : .13f, FMath::FRandRange(.93f, 1.065f));
		}
		bBrushedGround = true;
		++GroundEvents;
		return;
	}
	const float Scale = (Index == 5 ? 1.42f : (Index >= 3 ? 1.17f : .86f)) * (bAwake ? 1.20f : 1.f);
	FTGInkSprite Brush;
	Brush.Type = 6;
	Brush.Axis = Tangent;
	Brush.SurfaceNormal = N;
	Brush.Pos = Floor.ImpactPoint + N * 2.5f;
	Brush.Length = 195.f * Scale;
	Brush.Size = 69.f * Scale;
	Brush.Life = .38f + .055f * Index;
	Brush.Seed = FMath::FRand();
	Brush.Intensity = Index < 3 ? .69f : .91f;
	Brush.bAwake = bAwake;
	AddGroundSprite(Brush);
	// 바닥을 따라 칼을 쫓는 물결을 그림, 양옆 묶음을 따로 표본 떠서 턱에서는 빈 공간을 잇지 않고 멈춤
	const int32 FanCount = Index == 5 ? 3 : (Index == 3 ? 2 : 1);
	for (int32 Branch = 0; Branch < FanCount; ++Branch)
	{
		const float SideIndex = Branch % 2 ? 1.f : -1.f;
		const float Spread = SideIndex * (16.f + 12.f * (Branch / 2));
		const FVector Direction = Tangent.RotateAngleAxis(Spread, N);
		const FVector Center = Floor.ImpactPoint + Direction * (52.f + 14.f * Branch) * Scale + Side * SideIndex * (13.f + 8.f * Branch);
		FHitResult Landing;
		if (!FindFloor(Center + N * 36.f, 78.f, Landing))
		{
			continue;
		}
		if (FMath::Abs(FVector::DotProduct(Landing.ImpactPoint - Floor.ImpactPoint, N)) > 27.f)
		{
			continue;
		}
		FTGInkSprite Crest = Brush;
		Crest.SurfaceNormal = Landing.ImpactNormal;
		Crest.Axis = FVector::VectorPlaneProject(Direction, Crest.SurfaceNormal).GetSafeNormal();
		Crest.Pos = Landing.ImpactPoint + Crest.SurfaceNormal * (2.8f + .12f * Branch);
		Crest.Variant = 3;
		Crest.Delay = .020f + .023f * Branch;
		Crest.Size *= .72f + .11f * Branch;
		Crest.Length *= .79f + .11f * Branch;
		Crest.Seed = FMath::FRand();
		Crest.Life *= 1.1f + .06f * Branch;
		AddGroundSprite(Crest);
		++GroundFilaments;
		if ((Index == 3 || Index == 5) && Branch == 0)
		{
			FTGInkSprite Plume = Crest;
			Plume.Type = 9;
			Plume.Variant = 4;
			Plume.Stretch = SideIndex;
			Plume.Pos = FMath::Lerp(Brush.Pos, Crest.Pos, .55f);
			Plume.Length *= .79f;
			Plume.Size = (Index == 5 ? 81.f : 57.f) * (bAwake ? 1.22f : 1.f) * (1.f - .12f * Branch);
			Plume.Life = .39f + .033f * Branch + (Index == 5 ? .15f : .045f);
			Plume.Delay += .038f + .008f * Branch;
			AddGroundSprite(Plume);
		}
	}
	if ((bAwake && Index == 3) || Index == 5)
	{
		const int32 Wings = bAwake && Index == 5 ? 2 : 1;
		for (int32 I = 0; I < Wings; ++I)
		{
			const bool bUndertow = I == 1;
			const float WingSide = FVector::DotProduct(Side, Player->GetActorForwardVector()) >= 0.f ? 1.f : -1.f;
			const FVector Away = (Tangent + Side * WingSide * (bUndertow ? -.46f : .16f)).GetSafeNormal();
			const float Reach = (bAwake ? 340.f : 235.f) * (Index == 3 ? .76f : 1.f) * (bUndertow ? .65f : 1.f);
			FHitResult MidFloor, FarFloor;
			if (!FindFloor(Brush.Pos + Away * Reach * .52f + N * 65.f, 145.f, MidFloor) ||
				!FindFloor(Brush.Pos + Away * Reach + N * 65.f, 145.f, FarFloor))
			{
				continue;
			}
			if (FMath::Abs(FVector::DotProduct(FarFloor.ImpactPoint - Brush.Pos, N)) > 47.f)
			{
				continue;
			}
			FTGInkSprite Wing = Brush;
			Wing.Type = 10;
			Wing.Variant = 5;
			Wing.Pos += Away * (bUndertow ? 23.f : 0.f) + N * 2.f;
			Wing.Axis = Away;
			Wing.Length = Reach;
			Wing.Size = (bAwake ? 93.f : 63.f) * (bUndertow ? .51f : 1.f);
			Wing.Stretch = WingSide;
			Wing.Seed = FMath::FRandRange(.18f, .84f);
			Wing.Delay = bUndertow ? .054f : .012f;
			Wing.BirthTime = GetWorld()->GetTimeSeconds() + Wing.Delay;
			Wing.Life = (bAwake ? .48f : .37f) * (bUndertow ? .71f : 1.f);
			Wing.Intensity = bUndertow ? .50f : 1.f;
			AddGroundSprite(Wing);
			++WingEvents;
		}
	}
	const int32 Count = Index == 5 ? 9 : (Index >= 3 ? 5 : 3);
	for (int32 I = 0; I < Count; ++I)
	{
		FTGInkSprite Dust;
		Dust.Type = 7;
		Dust.Variant = 1;
		Dust.Seed = FMath::FRand();
		Dust.Axis = Tangent;
		Dust.Pos = Brush.Pos + Tangent * FMath::FRandRange(-31.f, 30.f) + Side * FMath::FRandRange(-11.f, 11.f);
		Dust.Vel =
			Tangent * FMath::FRandRange(110.f, 285.f) * Scale + Side * FMath::FRandRange(-87.f, 87.f) + N * FMath::FRandRange(48.f, 100.f);
		Dust.Gravity = -310.f;
		Dust.Drag = 2.f;
		Dust.Life = FMath::FRandRange(.19f, .39f);
		Dust.Delay = FMath::FRandRange(.008f, .056f);
		Dust.Size = FMath::FRandRange(1.7f, 4.5f) * Scale;
		Dust.Stretch = FMath::FRandRange(1.5f, 3.8f);
		Dust.Intensity = .83f;
		Dust.bAwake = bAwake;
		AddGroundSprite(Dust);
	}
	if (!GroundSounds.IsEmpty())
	{
		const int32 Pick = FMath::RandHelper(GroundSounds.Num());
		UGameplayStatics::PlaySoundAtLocation(
			this, GroundSounds[Pick], Brush.Pos, Index == 5 ? .31f : .13f, FMath::FRandRange(.93f, 1.065f));
	}
	bBrushedGround = true;
	++GroundEvents;
}

void UTGBasicAttackFX::BuildTrail()
{
	if (!TrailMesh)
	{
		return;
	}
	TArray<FVector> Points[3];
	TArray<int32> Faces[3];
	TArray<FVector2D> UV0[3];
	TArray<FVector2D> UV1[3];
	TArray<FLinearColor> Colors[3];
	bool bAnyAwake = false;

	struct FPoint
	{
		FVector Outer, Inner, Smear;
		float Age, Intensity, Travel, Lead;
		bool bAwake, bHasEcho;
	};

	int32 Start = 0;
	while (Start < Samples.Num())
	{
		int32 End = Start;
		while (End + 1 < Samples.Num() && Samples[End + 1].Stroke == Samples[Start].Stroke)
		{
			++End;
		}
		const int32 Count = End - Start + 1;
		if (Count >= 2)
		{
			// 표본 사이를 곡선으로 나눠 60fps에서도 꺾이지 않게 함
			TArray<FPoint> Line;
			for (int32 K = 0; K < Count - 1; ++K)
			{
				const FTGBladeSample& P0 = Samples[Start + FMath::Max(K - 1, 0)];
				const FTGBladeSample& P1 = Samples[Start + K];
				const FTGBladeSample& P2 = Samples[Start + K + 1];
				const FTGBladeSample& P3 = Samples[Start + FMath::Min(K + 2, Count - 1)];
				for (int32 S = 0; S < TGBasicFX::Subdivide; ++S)
				{
					const float T = float(S) / TGBasicFX::Subdivide;
					FPoint Point;
					Point.Outer = TGBasicFX::CatmullRom(P0.Outer, P1.Outer, P2.Outer, P3.Outer, T);
					Point.Inner = TGBasicFX::CatmullRom(P0.Inner, P1.Inner, P2.Inner, P3.Inner, T);
					Point.Smear = TGBasicFX::CatmullRom(P0.SmearInner, P1.SmearInner, P2.SmearInner, P3.SmearInner, T);
					Point.Age = FMath::Lerp(P1.Age, P2.Age, T);
					Point.Intensity = FMath::Lerp(P1.Intensity, P2.Intensity, T);
					Point.Travel = FMath::Lerp(P1.Travel, P2.Travel, T);
					Point.Lead = FMath::Lerp(P1.Lead, P2.Lead, T);
					Point.bAwake = P2.bAwake;
					Point.bHasEcho = P2.bHasEcho;
					Line.Add(Point);
				}
			}
			const FTGBladeSample& Last = Samples[End];
			Line.Add(
				{Last.Outer, Last.Inner, Last.SmearInner, Last.Age, Last.Intensity, Last.Travel, Last.Lead, Last.bAwake, Last.bHasEcho});

			for (int32 J = 0; J < Line.Num(); ++J)
			{
				const FPoint& Point = Line[J];

				bAnyAwake |= Point.bAwake;
				// 꼬리로 갈수록 붓이 칼끝 쪽으로 가늘어짐(초승달)
				const float Taper = FMath::Pow(FMath::Clamp(1.f - Point.Age, 0.f, 1.f), 0.6f);
				const FVector Inner = FMath::Lerp(Point.Outer, Point.Inner, Taper);
				const FVector Smear = FMath::Lerp(Point.Outer, Point.Smear, FMath::Sqrt(Taper));
				const float Awake = Point.bAwake ? 1.f : 0.f;
				for (int32 Layer = 0; Layer < 3; ++Layer)
				{
					if (Layer == 2 && !Point.bHasEcho)
					{
						continue;
					}
					const int32 Base = Points[Layer].Num();
					FVector A = Layer == 0 ? Inner : Smear;
					FVector B = Point.Outer;
					float Age = Point.Age;
					if (Layer == 2)
					{
						Age = FMath::Clamp(Age / 1.48f, 0.f, 1.f);
						const FVector Blade = (Point.Outer - Point.Inner).GetSafeNormal();
						const float Open = FMath::SmoothStep(.02f, .65f, Age);
						const float Width = (Point.bAwake ? 17.f : 12.f) * FMath::Sin(PI * Age);
						const FVector Center = Point.Outer + Blade * ((Point.bAwake ? 28.f : 17.f) * Open) +
							FVector::UpVector * (4.f * FMath::Sin(Point.Travel * 2.f) * Open - 10.f * Age * Age);
						A = Center - Blade * Width;
						B = Center + Blade * Width;
					}
					Points[Layer].Add(A);
					Points[Layer].Add(B);
					UV0[Layer].Add(FVector2D(Age, 0.f));
					UV0[Layer].Add(FVector2D(Age, 1.f));
					const float DistanceToTip = FMath::Min(Point.Travel - Line[0].Travel, Line.Last().Travel - Point.Travel);
					const float Cap = Point.bHasEcho ? FMath::Clamp(DistanceToTip / .62f, 0.f, 1.f) : -1.f;
					UV1[Layer].Add(FVector2D(Point.Travel, Cap));
					UV1[Layer].Add(FVector2D(Point.Travel, Cap));
					const FLinearColor Color(Point.Intensity, float(Layer), Point.Lead, Awake);
					Colors[Layer].Add(Color);
					Colors[Layer].Add(Color);
					if (J > 0)
					{
						Faces[Layer].Append({Base - 2, Base - 1, Base + 1, Base - 2, Base + 1, Base});
					}
				}
			}
		}
		Start = End + 1;
	}
	for (int32 Layer = 0; Layer < 3; ++Layer)
	{
		if (Faces[Layer].Num() > 0)
		{
			TrailMesh->CreateMeshSection_LinearColor(Layer, Points[Layer], Faces[Layer], TArray<FVector>(), UV0[Layer], UV1[Layer],
				TArray<FVector2D>(), TArray<FVector2D>(), Colors[Layer], TArray<FProcMeshTangent>(), false);
		}
		else if (TrailMesh->GetNumSections() > Layer)
		{
			TrailMesh->ClearMeshSection(Layer);
		}
	}
	TrailMesh->SetRenderCustomDepth(bAnyAwake);
}

void UTGBasicAttackFX::HandleDamage(
	AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (!bEnabled || !Player || DamageCauser != Player || Damage <= 0.f || !DamagedActor)
	{
		return;
	}
	int32 Index = 1;
	int32 Count = 5;
	const ETGMeleeKind Kind = CurrentMeleeKind(Index, Count);
	if (Kind == ETGMeleeKind::None || IsFinalAttacking())
	{
		return;
	}
	const bool bAwake = Kind == ETGMeleeKind::Awaken || IsAwakened();
	const bool bFinal = (Kind == ETGMeleeKind::Basic || Kind == ETGMeleeKind::Awaken) && Index >= Count;
	const bool bLight = !bFinal && (Kind == ETGMeleeKind::Basic || Kind == ETGMeleeKind::Awaken) && Index <= 2;
	++HitEvents;
	const bool bUseTeamImpact = Kind == ETGMeleeKind::Basic || Kind == ETGMeleeKind::Awaken;
	if (!bUseTeamImpact)
	{
		LastInkTarget = DamagedActor;
		LastInkFrame = GFrameCounter;
		SpawnImpact(DamagedActor, Index, Count, Kind, bAwake);
	}

	// 역경직: 1 · 2타 65ms, 3 · 4타 · 회피 · 전진 · 반격 85ms, 5타 150ms, 각성 90 · 180ms, 양쪽이 거의 멈추고 맞은 적은 떨림
	if (bHitStop)
	{
		float Duration = bFinal ? 0.15f : (bLight ? 0.065f : 0.085f);
		if (bAwake)
		{
			Duration = bFinal ? 0.18f : 0.09f;
		}
		Duration *= HitStopScale;
		const float Shake = bHitShake ? ShakeAmplitude * (bFinal ? 1.8f : (bLight ? 1.f : 1.3f)) * (bAwake ? 1.2f : 1.f) : 0.f;
		StartHitStop(DamagedActor, Duration, bFinal ? 0.02f : 0.05f, Shake);
	}
	if (bHitFlash && !bUseTeamImpact)
	{
		const float BodyPulse = bAwake && AwakeSilverContact ? .45f : 1.f;
		StartHitFlash(DamagedActor, bAwake, FlashTime * BodyPulse);
	}

	// 타격 보강음: 같은 판정 안에서는 첫 적중만 크게, 나머지 적은 작게 두 번까지 냄
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (Kind == ETGMeleeKind::Awaken && !ReferenceHitSounds.IsEmpty())
	{
		const int32 Voice = bFinal ? 2 : bLight ? 0 : 1;
		const bool bPrimary = Now - LastHitSoundTime > .05;
		if (bPrimary)
		{
			LastHitSoundTime = Now;
			ExtraHitSoundsThisWindow = 0;
		}
		if (ReferenceHitSounds[Voice] && (bPrimary || ExtraHitSoundsThisWindow < 2))
		{
			const float Gain = bPrimary ? (bFinal ? .72f : .54f) : .20f;
			UGameplayStatics::PlaySoundAtLocation(this, ReferenceHitSounds[Voice], DamagedActor->GetActorLocation(), Gain);
			if (!bPrimary)
			{
				++ExtraHitSoundsThisWindow;
			}
		}
		return;
	}
	const TArray<TObjectPtr<USoundBase>>& Set = bAwake
		? (bFinal ? AwakenFinisherSounds : AwakenImpactSounds)
		: (bFinal ? FinisherImpactSounds : (bLight ? LightImpactSounds : MediumImpactSounds));
	if (Now - LastHitSoundTime > 0.05)
	{
		LastHitSoundTime = Now;
		ExtraHitSoundsThisWindow = 0;
		PlayRandom(Set, ImpactVolume * (bFinal ? .80f : .49f), bFinal ? 10.f : 20.f);
		if ((Kind == ETGMeleeKind::Basic || Kind == ETGMeleeKind::Awaken) && !TouchReturnSounds.IsEmpty())
		{
			const float ReturnVolume = bFinal ? .46f : (bLight ? .12f : .20f);
			PlayRandom(TouchReturnSounds, ReturnVolume, 43.f);
			++ContactReturns;
		}
	}
	else if (ExtraHitSoundsThisWindow < 2)
	{
		++ExtraHitSoundsThisWindow;
		PlayRandom(bAwake ? AwakenImpactSounds : LightImpactSounds, ImpactVolume * 0.4f, 40.f);
	}
}

void UTGBasicAttackFX::SpawnImpact(AActor* Target, int32 Index, int32 Count, ETGMeleeKind Kind, bool bAwake)
{
	const bool bFinal = (Kind == ETGMeleeKind::Basic || Kind == ETGMeleeKind::Awaken) && Index >= Count;
	const bool bLight = !bFinal && (Kind == ETGMeleeKind::Basic || Kind == ETGMeleeKind::Awaken) && Index <= 2;
	const float Weight = bFinal ? 1.45f : (bLight ? 1.f : 1.15f);
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector CameraLocation = Camera ? Camera->GetCameraLocation() : Player->GetActorLocation();
	const FVector ViewDir = Camera ? Camera->GetCameraRotation().Vector() : Player->GetActorForwardVector();

	// 맞은 자리: 칼날 바깥쪽에서 가장 가까운 몸통 표면, 높이는 몸 가운데 근처로 묶고 몸에 가려지지 않게 카메라 쪽으로 조금 당김
	FVector Contact = Player->GetActorLocation();
	if (Sword)
	{
		const FTGBladePose Pose = ReadBladePose();
		Contact = FMath::Lerp(Pose.Root, Pose.Tip, .72f);
	}
	const FVector TargetLocation = Target->GetActorLocation();
	FVector HitPoint = TargetLocation;
	if (const UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Target->GetRootComponent()))
	{
		FVector Closest;
		if (Body->GetClosestPointOnCollision(Contact, Closest) >= 0.f)
		{
			HitPoint = Closest;
		}
	}
	HitPoint.Z = FMath::Clamp(FMath::Lerp(HitPoint.Z, Contact.Z, .35f), TargetLocation.Z - 31.f, TargetLocation.Z + 40.f);
	HitPoint += (CameraLocation - HitPoint).GetSafeNormal() * 12.f;
	const FVector Dir = SwingDir.IsNearlyZero() ? Player->GetActorRightVector() : SwingDir;

	if (InkMesh && SweepMesh && (Kind == ETGMeleeKind::Basic || Kind == ETGMeleeKind::Awaken))
	{
		// 캡슐 뒤쪽에서 잡힌 적중도 몸통 안에 묻히지 않게 시선 방향으로 앞면까지 당김
		const FVector ToCamera = (CameraLocation - HitPoint).GetSafeNormal();
		if (const UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Target->GetRootComponent()))
		{
			const FBoxSphereBounds& Bounds = Body->Bounds;
			const float Support = FVector::DotProduct(Bounds.BoxExtent, ToCamera.GetAbs());
			const float Lift = FVector::DotProduct(Bounds.Origin - HitPoint, ToCamera) + Support + 3.f;
			HitPoint += ToCamera * FMath::Max(0.f, Lift);
		}
		PendingCuts.Add({HitPoint, -ToCamera, Index, bAwake});
		if (bFinal && bAwake && !bFinisherCutPlayed)
		{
			bFinisherCutPlayed = true;
			++FinisherCuts;
		}
		return;
	}

	auto Add = [this](FTGInkSprite Sprite)
	{
		if (Sprites.Num() >= TGBasicFX::MaxSprites)
		{
			Sprites.RemoveAt(0, Sprites.Num() - TGBasicFX::MaxSprites + 1);
		}
		Sprite.Life *= ImpactLifeScale;
		Sprite.Size *= ImpactSizeScale;
		Sprite.Length *= ImpactSizeScale;
		Sprites.Add(Sprite);
	};
	const float AwakeScale = bAwake ? 1.2f : 1.f;

	// 1) 절단선: 표적을 꿰뚫는 굵고 밝은 빛줄기, 5타는 엇갈린 두 줄, 각성은 살짝 비낀 두 줄
	FTGInkSprite Streak;
	Streak.Type = 1;
	Streak.Pos = HitPoint;
	Streak.Axis = Dir;
	Streak.Length = (bFinal ? 365.f : (bLight ? 196.f : 274.f)) * Weight * (bAwake ? 1.15f : 1.f);
	Streak.Size = 7.5f * FMath::Sqrt(Weight) * (bAwake ? 1.1f : 1.f);
	Streak.Life = bFinal ? 0.2f : (bLight ? 0.13f : 0.15f);
	Streak.Seed = FMath::FRand();
	Streak.bAwake = bAwake;
	Add(Streak);
	if (bFinal)
	{
		Streak.Axis = FQuat(ViewDir, FMath::DegreesToRadians(8.f)).RotateVector(Dir);
		Streak.Delay = bFinal ? 0.035f : 0.02f;
		Streak.Length *= .62f;
		Streak.Size *= .49f;
		Streak.Seed = FMath::FRand();
		Add(Streak);
	}

	// 2) 충격 고리: 모든 적중, 무게가 클수록 크고 진함
	FTGInkSprite Ring;
	Ring.Type = 3;
	Ring.Pos = HitPoint;
	Ring.Size = 190.f * Weight * AwakeScale;
	Ring.Life = bFinal ? 0.2f : 0.13f;
	Ring.Intensity = bFinal ? .62f : (bLight ? .17f : .33f);
	Ring.Seed = FMath::FRand();
	Ring.bAwake = bAwake;
	Add(Ring);

	// 3) 먹 폭발: 휘두른 방향으로 뻗는 큰 먹과 반대쪽 작은 먹, 각성은 붉은 방사 먹을 한 겹 더
	FTGInkSprite Burst;
	Burst.Type = 0;
	Burst.Variant = uint8(Variation++ % 2);
	Burst.Pos = HitPoint + Dir * 11.f;
	Burst.Axis = Dir;
	Burst.Size = FMath::FRandRange(132.f, 170.f) * Weight * AwakeScale;
	Burst.Life = bFinal ? 0.28f : (bLight ? 0.2f : 0.24f);
	Burst.Seed = FMath::FRand();
	// 각성 중에도 첫 접촉 먹은 검정
	Burst.bAwake = false;
	Add(Burst);
	FTGInkSprite Back = Burst;
	Back.Variant = uint8(Variation % 2);
	Back.Pos = HitPoint - Dir * 9.f;
	Back.Axis = -Dir;
	Back.Size *= 0.6f;
	Back.Life *= 0.8f;
	Back.Delay = 0.015f;
	Back.Seed = FMath::FRand();
	Add(Back);
	if (bAwake)
	{
		Burst.bAwake = true;
		Burst.Intensity = .41f;
		Burst.Delay = 0.026f;
		Burst.Variant = uint8(2 + (Variation % 2));
		Burst.Size *= .69f;
		Burst.Life *= 1.2f;
		Burst.Seed = FMath::FRand();
		Add(Burst);
	}

	// 4) 먹방울: 휘두른 방향 원뿔로 빠르게 튀고 떨어짐, 속도만큼 늘어남
	const int32 Drops = bAwake ? (bFinal ? 46 : 21) : (bFinal ? 34 : (bLight ? 12 : 19));
	for (int32 Drop = 0; Drop < Drops; ++Drop)
	{
		FTGInkSprite Bead;
		Bead.Type = 2;
		Bead.Pos = HitPoint + FMath::VRand() * 8.f;
		const FVector Fly = (Dir + FMath::VRand() * 0.55f + FVector::UpVector * 0.2f).GetSafeNormal();
		Bead.Vel = Fly * FMath::FRandRange(450.f, 1500.f) * (bFinal ? 1.25f : 1.f);
		Bead.Size = FMath::FRandRange(1.6f, bAwake ? 6.5f : 5.2f);
		Bead.Stretch = FMath::FRandRange(1.f, 2.5f);
		Bead.Life = FMath::FRandRange(.18f, bAwake ? .49f : .40f);
		Bead.Gravity = -980.f;
		Bead.Drag = 2.4f;
		Bead.Seed = FMath::FRand();
		Bead.bAwake = bAwake;
		Add(Bead);
	}

	// 5) 붓 튐: 가늘고 긴 먹줄이 휘두른 방향으로 뿌려짐
	const int32 Flicks = bFinal ? 9 : (bLight ? 3 : 5);
	for (int32 Flick = 0; Flick < Flicks; ++Flick)
	{
		FTGInkSprite Line;
		Line.Type = 2;
		Line.Pos = HitPoint + Dir * 20.f;
		const FVector Fly = (Dir + FMath::VRand() * 0.35f).GetSafeNormal();
		Line.Vel = Fly * FMath::FRandRange(1100.f, 2000.f);
		Line.Size = FMath::FRandRange(3.f, 6.f) * AwakeScale;
		Line.Stretch = FMath::FRandRange(6.f, 10.f);
		Line.Life = FMath::FRandRange(0.2f, 0.32f);
		Line.Gravity = -500.f;
		Line.Drag = 4.f;
		Line.Seed = FMath::FRand();
		Line.bAwake = bAwake;
		Add(Line);
	}

	// 6) 5타: 발밑에 먹이 번져 2초 동안 마르며 사라짐
	if (bFinal)
	{
		FTGInkSprite Ground;
		Ground.Type = 4;
		Ground.Variant = uint8(2 + (Variation % 2));
		const FVector Desired = TargetLocation + FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal() * 30.f;
		FHitResult FloorHit;
		const bool bFloor = FindFloor(Desired, 160.f, FloorHit);
		if (bFloor)
		{
			Ground.SurfaceNormal = FloorHit.ImpactNormal;
			Ground.Pos = FloorHit.ImpactPoint + Ground.SurfaceNormal * 2.f;
			Ground.Axis = FVector::VectorPlaneProject(Dir, Ground.SurfaceNormal).GetSafeNormal();
		}
		Ground.Size = bAwake ? 250.f : 210.f;
		Ground.Life = 2.f;
		Ground.Seed = FMath::FRand();
		Ground.Intensity = 0.8f;
		Ground.bAwake = bAwake;
		if (bFloor)
		{
			Add(Ground);
		}
		// 5타는 접촉이 둘이거나 여러 적을 맞힐 수 있어 처음 확인된 접촉만 한 번 강조함
		if (Kind == ETGMeleeKind::Awaken && Camera && Player->IsLocallyControlled() && !bFinisherCutPlayed)
		{
			bFinisherCutPlayed = true;
			++FinisherCuts;
			FTGInkSprite Cut;
			Cut.Type = 5;
			Cut.Pos = HitPoint;
			Cut.Axis = Dir;
			Cut.Life = 0.045f;
			Cut.BirthTime = GetWorld()->GetRealTimeSeconds();
			Cut.bAwake = true;
			Cut.Seed = FMath::FRand();
			// 화면 공간 자국은 적중 속도 · 크기 설정과 상관없이 자기 길이를 씀
			if (Sprites.Num() >= TGBasicFX::MaxSprites)
			{
				Sprites.RemoveAt(0);
			}
			Sprites.Add(Cut);
		}
	}
	LiveSprites = Sprites.Num();
}

void UTGBasicAttackFX::UpdateSprites(float Dt)
{
	for (FTGInkSprite& Sprite : Sprites)
	{
		if (Sprite.Type == 10)
		{
			const float Elapsed = float(GetWorld()->GetTimeSeconds() - Sprite.BirthTime);
			Sprite.Delay = FMath::Max(0.f, -Elapsed);
			Sprite.Age = FMath::Max(0.f, Elapsed) / Sprite.Life;
			continue;
		}
		if (Sprite.Delay > 0.f)
		{
			Sprite.Delay -= Dt;
			continue;
		}
		if (Sprite.Type == 5)
		{
			Sprite.Age = (GetWorld()->GetRealTimeSeconds() - Sprite.BirthTime) / Sprite.Life;
			continue;
		}
		Sprite.Age += Dt / FMath::Max(Sprite.Life, 0.01f);
		Sprite.Vel.Z += Sprite.Gravity * Dt;
		Sprite.Vel *= FMath::Exp(-Sprite.Drag * Dt);
		Sprite.Pos += Sprite.Vel * Dt;
	}
	Sprites.RemoveAll([](const FTGInkSprite& Sprite) { return Sprite.Age >= 1.f; });
	LiveSprites = Sprites.Num();
}

void UTGBasicAttackFX::BuildSprites()
{
	if (!HitMesh)
	{
		return;
	}
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera || Sprites.Num() == 0)
	{
		HitMesh->ClearAllMeshSections();
		HitMesh->SetRenderCustomDepth(false);
		return;
	}
	const FRotationMatrix View(Camera->GetCameraRotation());
	const FVector Forward = View.GetUnitAxis(EAxis::X);
	const FVector Right = View.GetUnitAxis(EAxis::Y);
	const FVector Up = View.GetUnitAxis(EAxis::Z);
	auto Flat = [&Forward, &Right](const FVector& Axis)
	{
		const FVector Projected = Axis - Forward * FVector::DotProduct(Axis, Forward);
		return Projected.IsNearlyZero() ? Right : Projected.GetSafeNormal();
	};

	// 구역 0 = 공중 적중 먹(깊이 검사 끔), 구역 1 = 바닥 먹(깊이 검사 켬)
	TArray<FVector> Points[3];
	TArray<int32> Faces[3];
	TArray<FVector2D> UV0[3];
	TArray<FVector2D> UV1[3];
	TArray<FLinearColor> Colors[3];
	bool bAnyAwake = false;
	for (const FTGInkSprite& Sprite : Sprites)
	{
		if (Sprite.Delay > 0.f)
		{
			continue;
		}
		const int32 Section = Sprite.Type >= 6 ? 2 : (Sprite.Type == 4 ? 1 : 0);
		if (Sprite.Type == 9 || Sprite.Type == 10)
		{
			// 말려 올라간 먹을 월드 공간에 그림, 한 번 들렸다가 좁아지며 가라앉음
			const FVector Normal = Sprite.SurfaceNormal;
			const FVector Across = FVector::CrossProduct(Normal, Sprite.Axis) * Sprite.Stretch;
			const float T = FMath::Clamp(Sprite.Age, 0.f, 1.f);
			const bool bWing = Sprite.Type == 10;
			const float Front = 1.f - FMath::Pow(1.f - T, bWing ? 5.4f : 3.4f);
			const float Back = .83f * FMath::SmoothStep(bWing ? .28f : .14f, 1.f, T);
			const int32 Steps = bWing ? 21 : 12;
			const FLinearColor Color(1.f, Sprite.bAwake ? 1.f : 0.f, Sprite.Seed, Sprite.Intensity);
			for (int32 I = 0; I <= Steps; ++I)
			{
				const float U = float(I) / Steps;
				const float Along = FMath::Lerp(Back, Front, U);
				const float Bend = FMath::Sin(PI * Along);
				const float Height = FMath::Pow(FMath::Max(0.f, Bend), 1.4f) * (.31f + .69f * Along);
				FVector Center = Sprite.Pos + Sprite.Axis * ((Along - .27f) * Sprite.Length) +
					Across * (.30f * Sprite.Length * Along * Along) + Normal * (Height * Sprite.Size * 1.57f);
				float Width = FMath::Pow(FMath::Max(0.f, FMath::Sin(PI * U)), .69f) * (.22f + .78f * Along) * Sprite.Size *
					(.35f + .11f * Sprite.Seed);
				FVector Peel = (Across * .55f + Normal * .84f) * Width;
				if (bWing)
				{
					const float Crest = FMath::Sin(PI * Along) * (.25f + 1.5f * Along * Along);
					Center = Sprite.Pos + Sprite.Axis * (Sprite.Length * Along) +
						Across * (Sprite.Length * (.16f + .15f * Sprite.Seed) * Bend) + Normal * (Sprite.Size * Crest * (1.f - .29f * T));
					Width = Sprite.Size * (.25f + .14f * Along) * FMath::Pow(FMath::Max(0.f, FMath::Sin(PI * U)), .72f);
					Peel = (Across * (.78f - .54f * Along) + Normal * (.38f + .63f * Along)) * Width;
				}
				const int32 V = Points[Section].Num();
				Points[Section].Append({Center - Peel, Center + Peel * .54f});
				UV0[Section].Append({FVector2D(U, 0.f), FVector2D(U, 1.f)});
				const float Variant = Sprite.Variant;
				UV1[Section].Append({FVector2D(T, Variant), FVector2D(T, Variant)});
				Colors[Section].Append({Color, Color});
				if (I > 0)
				{
					Faces[Section].Append({V - 2, V - 1, V + 1, V - 2, V + 1, V});
				}
			}
			bAnyAwake |= Sprite.bAwake;
			continue;
		}
		FVector AxisX = Right;
		FVector AxisY = Up;
		float HalfX = Sprite.Size * 0.5f;
		float HalfY = HalfX;
		switch (Sprite.Type)
		{
			case 0:
			{
				// 먹 폭발: 휘두른 방향을 화면에 눕혀 아틀라스의 +X에 맞추고, 처음에 빠르게 부풀었다 멈춤
				AxisX = Flat(Sprite.Axis);
				AxisY = FVector::CrossProduct(Forward, AxisX).GetSafeNormal();
				const float Grow = 0.7f + 0.4f * (1.f - FMath::Pow(1.f - Sprite.Age, 3.f));
				HalfX = Sprite.Size * 0.58f * Grow;
				HalfY = Sprite.Size * 0.29f * Grow;
				break;
			}
			case 1:
				AxisX = Flat(Sprite.Axis);
				AxisY = FVector::CrossProduct(Forward, AxisX).GetSafeNormal();
				HalfX = Sprite.Length * 0.5f;
				HalfY = Sprite.Size * 3.f;
				break;
			case 2:
			{
				// 먹방울 · 붓 튐: 날아가는 방향으로 늘어남
				AxisX = Flat(Sprite.Vel.IsNearlyZero() ? Sprite.Axis : Sprite.Vel);
				AxisY = FVector::CrossProduct(Forward, AxisX).GetSafeNormal();
				HalfY = Sprite.Size * 0.5f;
				HalfX = HalfY * Sprite.Stretch * (1.f + FMath::Min(Sprite.Vel.Size() * 0.002f, 1.5f));
				break;
			}
			case 5:
			{
				const float Depth = FVector::DotProduct(Sprite.Pos - Camera->GetCameraLocation(), Forward);
				if (Depth < 5.f)
				{
					continue;
				}
				const float HalfView = Depth * FMath::Tan(FMath::DegreesToRadians(Camera->GetFOVAngle() * 0.5f));
				const FVector ScreenDir = Flat(Sprite.Axis);
				const float DRight = FVector::DotProduct(ScreenDir, Right);
				const float DUp = FVector::DotProduct(ScreenDir, Up);
				const float Slope = FMath::Clamp(FMath::Abs(DUp) / FMath::Max(0.1f, FMath::Abs(DRight)), 0.18f, 0.62f);
				AxisX = (Right + Up * FMath::Sign(DUp * DRight + SMALL_NUMBER) * Slope).GetSafeNormal();
				AxisY = FVector::CrossProduct(Forward, AxisX).GetSafeNormal();
				HalfX = 1.20f * HalfView / FVector::DotProduct(AxisX, Right);
				HalfY = HalfView * 0.033f;
				break;
			}
			case 6:
				AxisX = Sprite.Axis;
				AxisY = FVector::CrossProduct(Sprite.SurfaceNormal, AxisX).GetSafeNormal();
				HalfX = Sprite.Length * .5f;
				HalfY = Sprite.Size * .5f * (.82f + .18f * Sprite.Age);
				break;
			case 8:
			case 7:
				AxisX = Flat(Sprite.Vel.IsNearlyZero() ? Sprite.Axis : Sprite.Vel);
				AxisY = FVector::CrossProduct(Forward, AxisX).GetSafeNormal();
				HalfX = Sprite.Size * Sprite.Stretch * .5f;
				HalfY = Sprite.Size * .5f;
				break;
			case 4:
			{
				// 바닥 먹: 땅에 눕힌 판, 먹 폭발 셰이더로 바깥부터 마름
				AxisX = Sprite.Axis.IsNearlyZero() ? FVector::ForwardVector : Sprite.Axis;
				AxisY = FVector::CrossProduct(Sprite.SurfaceNormal, AxisX).GetSafeNormal();
				HalfX = HalfY = Sprite.Size * 0.5f * (0.85f + 0.15f * FMath::Min(Sprite.Age * 6.f, 1.f));
				break;
			}
			default:
				break;
		}
		bAnyAwake |= Sprite.bAwake;
		const int32 Base = Points[Section].Num();
		Points[Section].Add(Sprite.Pos - AxisX * HalfX - AxisY * HalfY);
		Points[Section].Add(Sprite.Pos + AxisX * HalfX - AxisY * HalfY);
		Points[Section].Add(Sprite.Pos + AxisX * HalfX + AxisY * HalfY);
		Points[Section].Add(Sprite.Pos - AxisX * HalfX + AxisY * HalfY);
		UV0[Section].Append({FVector2D(0.f, 1.f), FVector2D(1.f, 1.f), FVector2D(1.f, 0.f), FVector2D(0.f, 0.f)});
		const FVector2D Meta(FMath::Clamp(Sprite.Age, 0.f, 1.f), float(Sprite.Variant));
		UV1[Section].Append({Meta, Meta, Meta, Meta});
		const FLinearColor Color(TGBasicFX::TypeCode(Sprite.Type), Sprite.bAwake ? 1.f : 0.f, Sprite.Seed, Sprite.Intensity);
		Colors[Section].Append({Color, Color, Color, Color});
		Faces[Section].Append({Base, Base + 1, Base + 2, Base, Base + 2, Base + 3});
	}
	for (int32 Section = 0; Section < 3; ++Section)
	{
		if (Faces[Section].Num() > 0)
		{
			HitMesh->CreateMeshSection_LinearColor(Section, Points[Section], Faces[Section], TArray<FVector>(), UV0[Section], UV1[Section],
				TArray<FVector2D>(), TArray<FVector2D>(), Colors[Section], TArray<FProcMeshTangent>(), false);
		}
		else if (HitMesh->GetNumSections() > Section)
		{
			HitMesh->ClearMeshSection(Section);
		}
	}
	HitMesh->SetRenderCustomDepth(bAnyAwake);
}

void UTGBasicAttackFX::StartHitStop(AActor* Target, float Duration, float AttackerScale, float Shake)
{
	// 저스트 회피 같은 전체 슬로우 중에는 겹치지 않음
	const AWorldSettings* Settings = GetWorld()->GetWorldSettings();
	if (Settings && Settings->GetEffectiveTimeDilation() < 0.95f)
	{
		return;
	}
	const double Now = GetWorld()->GetRealTimeSeconds();
	const double EndTime = Now + Duration;
	auto Freeze = [this, Now, EndTime](AActor* Actor, float Scale) -> FTGHitStopEntry*
	{
		if (!Actor)
		{
			return nullptr;
		}
		for (FTGHitStopEntry& Entry : HitStopped)
		{
			if (Entry.Actor.Get() == Actor)
			{
				Entry.EndTime = FMath::Max(Entry.EndTime, EndTime);
				Entry.StartTime = Now;
				Actor->CustomTimeDilation = FMath::Min(Actor->CustomTimeDilation, Scale);
				return &Entry;
			}
		}
		FTGHitStopEntry& Entry = HitStopped.AddDefaulted_GetRef();
		Entry.Actor = Actor;
		Entry.RestoreDilation = Actor->CustomTimeDilation;
		Entry.StartTime = Now;
		Entry.EndTime = EndTime;
		Actor->CustomTimeDilation = FMath::Min(Actor->CustomTimeDilation, Scale);
		return &Entry;
	};
	// 한 판정에 여러 적이 맞아도 플레이어는 한 번만 멈춤
	if (LastHitStopFrame != GFrameCounter)
	{
		LastHitStopFrame = GFrameCounter;
		Freeze(Player, AttackerScale);
		++HitStops;
	}
	FTGHitStopEntry* Entry = Freeze(Target, 0.02f);
	// 맞은 적 메시를 휘두른 방향으로 떨게 함, 물리 시뮬레이션 중인 메시는 건드리지 않음
	const ACharacter* Character = Cast<ACharacter>(Target);
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	if (Entry && Mesh && Shake > 0.f && !Mesh->IsSimulatingPhysics())
	{
		if (!Entry->ShakeMesh.IsValid())
		{
			Entry->ShakeMesh = Mesh;
			Entry->MeshRestore = Mesh->GetRelativeLocation();
		}
		Entry->ShakeAxis = (SwingDir.IsNearlyZero() ? Player->GetActorRightVector() : SwingDir);
		Entry->ShakeAmplitude = FMath::Max(Entry->ShakeAmplitude, Shake);
		++HitShakes;
	}
}

void UTGBasicAttackFX::UpdateHitStop()
{
	const double Now = GetWorld()->GetRealTimeSeconds();
	for (int32 Index = HitStopped.Num() - 1; Index >= 0; --Index)
	{
		FTGHitStopEntry& Entry = HitStopped[Index];
		USceneComponent* Mesh = Entry.ShakeMesh.Get();
		const UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Mesh);
		const bool bCanShake = Mesh && Mesh->GetAttachParent() && !(Primitive && Primitive->IsSimulatingPhysics());
		if (Now < Entry.EndTime)
		{
			if (bCanShake && Entry.ShakeAmplitude > 0.f)
			{
				// 휘두른 방향을 축으로 30Hz로 좌우를 오가며 줄어드는 떨림
				const float T = float((Now - Entry.StartTime) / FMath::Max(Entry.EndTime - Entry.StartTime, 1e-3));
				const float Elapsed = float(Now - Entry.StartTime);
				const float Amp = Entry.ShakeAmplitude * FMath::Pow(FMath::Clamp(1.f - T, 0.f, 1.f), 1.2f);
				const float Side = FMath::Frac(Elapsed * 30.f) < 0.5f ? 1.f : -1.f;
				const FVector World = Entry.ShakeAxis * (Amp * Side) + FVector::UpVector * (Amp * 0.3f * -Side);
				const FVector Local = Mesh->GetAttachParent()->GetComponentTransform().InverseTransformVectorNoScale(World);
				Mesh->SetRelativeLocation(Entry.MeshRestore + Local);
				++ShakeFrames;
			}
			continue;
		}
		if (bCanShake)
		{
			Mesh->SetRelativeLocation(Entry.MeshRestore);
		}
		if (AActor* Actor = Entry.Actor.Get())
		{
			Actor->CustomTimeDilation = Entry.RestoreDilation;
		}
		HitStopped.RemoveAtSwap(Index);
	}
}

void UTGBasicAttackFX::RestoreAllHitStops()
{
	for (const FTGHitStopEntry& Entry : HitStopped)
	{
		if (USceneComponent* Mesh = Entry.ShakeMesh.Get())
		{
			const UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Mesh);
			if (!(Primitive && Primitive->IsSimulatingPhysics()))
			{
				Mesh->SetRelativeLocation(Entry.MeshRestore);
			}
		}
		if (AActor* Actor = Entry.Actor.Get())
		{
			Actor->CustomTimeDilation = Entry.RestoreDilation;
		}
	}
	HitStopped.Reset();
}

void UTGBasicAttackFX::StartHitFlash(AActor* Target, bool bAwake, float Duration)
{
	if (!FlashMaterial || !Target)
	{
		return;
	}
	const double Now = GetWorld()->GetRealTimeSeconds();
	// 각성은 주홍빛 섞인 흰빛, 일반은 흰빛
	FLinearColor Tint = bAwake ? FLinearColor(1.f, 0.32f, 0.22f) : FLinearColor(1.f, 0.97f, 0.92f);
	if (bAwake && AwakeSilverContact)
	{
		Tint = FLinearColor(.32f, .32f, .32f);
	}
	UMaterialInstanceDynamic* Flash = nullptr;
	TArray<UMeshComponent*> Meshes;
	Target->GetComponents(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		// 몸과 몸에 붙은 무기만 덮어 그리고 발밑 표시 고리 같은 것은 뺌
		const bool bBody = Mesh && Mesh->IsA<USkeletalMeshComponent>();
		const bool bWeapon = Mesh && Mesh->IsA<UStaticMeshComponent>() && Cast<USkeletalMeshComponent>(Mesh->GetAttachParent());
		if (!Mesh || !Mesh->IsVisible() || !(bBody || bWeapon))
		{
			continue;
		}
		FTGHitFlashEntry* Existing = Flashes.FindByPredicate([Mesh](const FTGHitFlashEntry& Entry) { return Entry.Mesh.Get() == Mesh; });
		if (Existing && Existing->Flash.IsValid() && Mesh->GetOverlayMaterial() == Existing->Flash.Get())
		{
			Existing->StartTime = Now;
			Existing->Duration = Duration;
			Existing->Flash->SetVectorParameterValue(TEXT("Tint"), Tint);
			Existing->Flash->SetScalarParameterValue(TEXT("Flash"), 1.f);
			continue;
		}
		if (!Flash)
		{
			Flash = UMaterialInstanceDynamic::Create(FlashMaterial, this);
			Flash->SetVectorParameterValue(TEXT("Tint"), Tint);
			Flash->SetScalarParameterValue(TEXT("Flash"), 1.f);
			FlashInstances.Add(Flash);
		}
		FTGHitFlashEntry& Entry = Existing ? *Existing : Flashes.AddDefaulted_GetRef();
		Entry.Mesh = Mesh;
		Entry.Previous = Mesh->GetOverlayMaterial();
		Entry.Flash = Flash;
		Entry.StartTime = Now;
		Entry.Duration = Duration;
		Mesh->SetOverlayMaterial(Flash);
	}
	if (Flash)
	{
		++HitFlashes;
	}
}

void UTGBasicAttackFX::UpdateHitFlashes()
{
	const double Now = GetWorld()->GetRealTimeSeconds();
	for (int32 Index = Flashes.Num() - 1; Index >= 0; --Index)
	{
		FTGHitFlashEntry& Entry = Flashes[Index];
		UMeshComponent* Mesh = Entry.Mesh.Get();
		UMaterialInstanceDynamic* Flash = Entry.Flash.Get();
		// 팀 코드가 덮어 그리는 재질을 바꿨으면 그대로 두고 손을 뗌
		if (!Mesh || !Flash || Mesh->GetOverlayMaterial() != Flash)
		{
			Flashes.RemoveAtSwap(Index);
			continue;
		}
		const float T = float((Now - Entry.StartTime) / FMath::Max(Entry.Duration, 0.01f));
		if (T >= 1.f)
		{
			Mesh->SetOverlayMaterial(Entry.Previous.Get());
			Flashes.RemoveAtSwap(Index);
			continue;
		}
		Flash->SetScalarParameterValue(TEXT("Flash"), FMath::Pow(1.f - T, 1.6f));
	}
	FlashInstances.RemoveAll(
		[this](const TObjectPtr<UMaterialInstanceDynamic>& Instance)
		{
			return !Flashes.ContainsByPredicate([&Instance](const FTGHitFlashEntry& Entry) { return Entry.Flash.Get() == Instance.Get(); });
		});
}

void UTGBasicAttackFX::RestoreAllHitFlashes()
{
	for (const FTGHitFlashEntry& Entry : Flashes)
	{
		UMeshComponent* Mesh = Entry.Mesh.Get();
		if (Mesh && Entry.Flash.IsValid() && Mesh->GetOverlayMaterial() == Entry.Flash.Get())
		{
			Mesh->SetOverlayMaterial(Entry.Previous.Get());
		}
	}
	Flashes.Reset();
	FlashInstances.Reset();
}

void UTGBasicAttackFX::SuppressTeamTrails()
{
	USkeletalMeshComponent* Mesh = Player->GetMesh();
	if (!Mesh)
	{
		return;
	}
	static const FName TeamTrails[] = {TEXT("NS_Trail_01"), TEXT("NS_Trail_10"), TEXT("NS_Trail_12"), TEXT("NS_InkSwordTrail")};
	// 끄는 순간 자식 목록에서 빠지므로 복사본을 돎
	const TArray<TObjectPtr<USceneComponent>> Children = Mesh->GetAttachChildren();
	for (USceneComponent* Child : Children)
	{
		UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(Child);
		const UNiagaraSystem* System = Niagara ? Niagara->GetAsset() : nullptr;
		if (!System || !Niagara->IsVisible())
		{
			continue;
		}
		const FName Name = System->GetFName();
		for (const FName& Trail : TeamTrails)
		{
			if (Name == Trail)
			{
				Niagara->SetVisibility(false);
				Niagara->DeactivateImmediate();
				++SuppressedTeamTrails;
				break;
			}
		}
	}
}

void UTGBasicAttackFX::PlayRandom(const TArray<TObjectPtr<USoundBase>>& Sounds, float Volume, float PitchCents)
{
	if (Sounds.Num() == 0)
	{
		return;
	}
	// 같은 소리가 연달아 나지 않게 이전 것과 다른 것을 고름
	int32 Pick = FMath::RandRange(0, Sounds.Num() - 1);
	if (Sounds.Num() > 1 && Pick == LastSoundPick)
	{
		Pick = (Pick + 1) % Sounds.Num();
	}
	LastSoundPick = Pick;
	const float Pitch = FMath::Pow(2.f, FMath::FRandRange(-PitchCents, PitchCents) / 1200.f);
	const float Gain = Volume * FMath::Pow(10.f, FMath::FRandRange(-0.8f, 0.8f) / 20.f);
	UGameplayStatics::PlaySound2D(this, Sounds[Pick], Gain, Pitch);
}

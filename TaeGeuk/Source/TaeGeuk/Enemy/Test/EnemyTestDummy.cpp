#include "Enemy/Test/EnemyTestDummy.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "DrawDebugHelpers.h"
#include "Enemy/EnemyCharacter.h"
#include "Enemy/EnemyCombatSubsystem.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AEnemyTestDummy::AEnemyTestDummy()
{
	PrimaryActorTick.bCanEverTick = true;

	bReplicates = true;
	SetReplicateMovement(true);
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = nullptr;

	// 적 캐릭터와 같은 크기의 캡슐이라 사거리와 링 거리가 실제 플레이어 기준과 같다.
	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(42.f, 96.f);
	Capsule->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
	// 내비메시에 구멍을 내면 적이 더미까지 가는 경로를 못 찾는다.
	Capsule->SetCanEverAffectNavigation(false);
	RootComponent = Capsule;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Capsule);
	Body->SetStaticMesh(CylinderMesh.Object);
	Body->SetRelativeScale3D(FVector(0.84f, 0.84f, 1.92f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);

	Nose = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Nose"));
	Nose->SetupAttachment(Capsule);
	Nose->SetStaticMesh(CubeMesh.Object);
	Nose->SetRelativeLocation(FVector(45.f, 0.f, 60.f));
	Nose->SetRelativeScale3D(FVector(0.25f, 0.15f, 0.15f));
	Nose->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Nose->SetCanEverAffectNavigation(false);

	// 위와 앞에서 모두 읽히게 비스듬히 눕힌다. 기본 폰트에 한글이 없어 영어로 띄운다.
	InfoText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("InfoText"));
	InfoText->SetupAttachment(Capsule);
	InfoText->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
	InfoText->SetRelativeRotation(FRotator(60.f, 0.f, 0.f));
	InfoText->SetHorizontalAlignment(EHTA_Center);
	InfoText->SetWorldSize(28.f);
	InfoText->SetTextRenderColor(FColor::Yellow);
}

void AEnemyTestDummy::BeginPlay()
{
	Super::BeginPlay();

	StartLocation = GetActorLocation();

	if (!HasAuthority())
	{
		return;
	}

	if (UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(GetWorld()))
	{
		CombatSubsystem->RegisterTarget(this);
	}

	if (bCounterAttack && CounterInterval > 0.f)
	{
		GetWorldTimerManager().SetTimer(CounterTimer, this, &AEnemyTestDummy::CounterAttack, CounterInterval, true);
	}

	UpdateInfoText();
}

void AEnemyTestDummy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(CounterTimer);

	if (UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(GetWorld()))
	{
		CombatSubsystem->UnregisterTarget(this);
	}

	Super::EndPlay(EndPlayReason);
}

void AEnemyTestDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!HasAuthority())
	{
		return;
	}

	if (bMoveSideToSide && MoveDistance > 0.f)
	{
		// 사인 곡선이라 양 끝에서 느려지고 가운데서 MoveSpeed가 된다.
		MoveTime += DeltaSeconds;
		const float Offset = FMath::Sin(MoveTime * MoveSpeed / MoveDistance) * MoveDistance;
		SetActorLocation(StartLocation + GetActorRightVector() * Offset, true);
	}

	UpdateInfoText();
}

float AEnemyTestDummy::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (!HasAuthority() || ActualDamage <= 0.f)
	{
		return ActualDamage;
	}

	// 더미는 죽지 않는다. 맞은 횟수와 직전 타격과의 간격만 센다.
	const double Now = GetWorld()->GetTimeSeconds();
	LastHitGap = LastHitTime >= 0.0 ? static_cast<float>(Now - LastHitTime) : 0.f;
	LastHitTime = Now;
	++HitCount;

	if (bPrintHits && GEngine)
	{
		const FString AttackerName = DamageCauser ? DamageCauser->GetActorNameOrLabel() : TEXT("?");
		GEngine->AddOnScreenDebugMessage(-1, 4.f, FColor::Orange, FString::Printf(TEXT("[%s] hit #%d by %s, %.0f dmg, gap %.2fs"), *GetActorNameOrLabel(), HitCount, *AttackerName, ActualDamage, LastHitGap));
	}

	UpdateInfoText();
	return ActualDamage;
}

void AEnemyTestDummy::CounterAttack()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector Origin = GetActorLocation();

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyTestDummyCounter), false, this);
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(CounterRadius), Params);

	TArray<AActor*> HitEnemies;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Overlap.GetActor());
		if (!Enemy || Enemy->IsDead() || HitEnemies.Contains(Enemy))
		{
			continue;
		}

		// 공격자를 DamageCauser로 넘겨야 적이 더미 반대쪽으로 밀린다.
		UGameplayStatics::ApplyDamage(Enemy, CounterDamage, nullptr, this, nullptr);
		HitEnemies.Add(Enemy);
	}

	DrawDebugSphere(World, Origin, CounterRadius, 16, HitEnemies.Num() > 0 ? FColor::Magenta : FColor::Silver, false, 0.3f);
}

void AEnemyTestDummy::UpdateInfoText()
{
	const UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(GetWorld());
	const int32 UsedCost = CombatSubsystem ? CombatSubsystem->GetUsedAttackCost(this) : 0;
	InfoText->SetText(FText::FromString(FString::Printf(TEXT("Attack cost %d\nHits %d  Gap %.2fs"), UsedCost, HitCount, LastHitGap)));
}

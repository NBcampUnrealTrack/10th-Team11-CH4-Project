#include "Enemy/Caster/EnemyGroundBlast.h"

#include "Components/StaticMeshComponent.h"
#include "Enemy/EnemyCombatSubsystem.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// 유니티 빌드에서 EnemyCharacter.cpp의 같은 상수와 겹치지 않게 이름을 달리한다.
	// 범위 표시로 쓰는 엔진 기본 평면의 한 변 길이.
	const float BlastPlaneSize = 100.f;

	const FName BlastCosHalfAngleParameter(TEXT("CosHalfAngle"));
	const FName BlastFillParameter(TEXT("Fill"));
}

AEnemyGroundBlast::AEnemyGroundBlast()
{
	PrimaryActorTick.bCanEverTick = true;

	bReplicates = true;

	// 크기와 머티리얼은 BeginPlay에서 넣는다.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	IndicatorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IndicatorMesh"));
	IndicatorMesh->SetStaticMesh(PlaneFinder.Object);
	IndicatorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	IndicatorMesh->SetCanEverAffectNavigation(false);
	IndicatorMesh->SetCastShadow(false);
	IndicatorMesh->bReceivesDecals = false;
	RootComponent = IndicatorMesh;
}

void AEnemyGroundBlast::SetDamage(float InDamage, TSubclassOf<UDamageType> InDamageTypeClass)
{
	Damage = InDamage;
	DamageTypeClass = InDamageTypeClass;
}

void AEnemyGroundBlast::BeginPlay()
{
	Super::BeginPlay();

	StartTime = GetWorld()->GetTimeSeconds();

	const float PlaneScale = Radius * 2.f / BlastPlaneSize;
	IndicatorMesh->SetWorldScale3D(FVector(PlaneScale, PlaneScale, 1.f));

	if (IndicatorMaterial)
	{
		IndicatorDynamicMaterial = IndicatorMesh->CreateDynamicMaterialInstance(0, IndicatorMaterial);
		// 코사인 최솟값보다 작게 줘서 원 전체를 그린다.
		IndicatorDynamicMaterial->SetScalarParameterValue(BlastCosHalfAngleParameter, -2.f);
		IndicatorDynamicMaterial->SetScalarParameterValue(BlastFillParameter, 0.f);
	}
	else
	{
		IndicatorMesh->SetVisibility(false);
	}

	if (WarnEffect)
	{
		WarnEffectComponent = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, WarnEffect, GetActorLocation(), FRotator::ZeroRotator, WarnEffectScale, true, true, ENCPoolMethod::None);
	}

	if (HasAuthority())
	{
		FTimerHandle ExplodeTimer;
		GetWorldTimerManager().SetTimer(ExplodeTimer, this, &AEnemyGroundBlast::Explode, FMath::Max(WarnTime, KINDA_SMALL_NUMBER), false);
	}
}

void AEnemyGroundBlast::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IndicatorDynamicMaterial && WarnTime > 0.f)
	{
		const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - StartTime);
		IndicatorDynamicMaterial->SetScalarParameterValue(BlastFillParameter, FMath::Clamp(Elapsed / WarnTime, 0.f, 1.f));
	}
}

void AEnemyGroundBlast::Explode()
{
	UWorld* World = GetWorld();
	const UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(World);
	if (CombatSubsystem)
	{
		TArray<FOverlapResult> Overlaps;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyGroundBlast), false, this);
		World->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Params);

		TArray<AActor*> HitActors;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* Victim = Overlap.GetActor();
			if (CombatSubsystem->IsEnemyTarget(Victim))
			{
				HitActors.AddUnique(Victim);
			}
		}

		for (AActor* Victim : HitActors)
		{
			UGameplayStatics::ApplyDamage(Victim, Damage, GetInstigatorController(), this, DamageTypeClass);
		}
	}

	Multicast_Explode();
	SetLifeSpan(FMath::Max(BlastLingerTime, KINDA_SMALL_NUMBER));
}

void AEnemyGroundBlast::Multicast_Explode_Implementation()
{
	IndicatorMesh->SetVisibility(false);
	SetActorTickEnabled(false);

	// 방출만 멈춰서 남은 입자가 터지는 이펙트 속으로 사그라들게 한다.
	if (WarnEffectComponent)
	{
		WarnEffectComponent->Deactivate();
		WarnEffectComponent = nullptr;
	}

	if (BlastEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, BlastEffect, GetActorLocation(), FRotator::ZeroRotator, BlastEffectScale);
	}
}

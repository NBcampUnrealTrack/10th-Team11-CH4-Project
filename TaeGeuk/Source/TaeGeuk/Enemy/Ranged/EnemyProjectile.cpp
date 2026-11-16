#include "Enemy/Ranged/EnemyProjectile.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemy/EnemyCombatSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

AEnemyProjectile::AEnemyProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;
	SetReplicatingMovement(true);

	// 아무것도 못 맞히면 이 시간(초) 뒤에 사라진다.
	InitialLifeSpan = 3.f;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(20.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	// 폰은 겹치기만 해서 다른 적을 지나가고, 벽에서는 멈춘다.
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->InitialSpeed = 1400.f;
	Movement->MaxSpeed = 1400.f;
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
}

void AEnemyProjectile::SetDamage(float InDamage, TSubclassOf<UDamageType> InDamageTypeClass)
{
	Damage = InDamage;
	DamageTypeClass = InDamageTypeClass;
}

void AEnemyProjectile::BeginPlay()
{
	Super::BeginPlay();

	if (TrailEffect)
	{
		Trail = UNiagaraFunctionLibrary::SpawnSystemAttached(TrailEffect, Mesh, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false);
	}

	if (HasAuthority())
	{
		Collision->OnComponentBeginOverlap.AddDynamic(this, &AEnemyProjectile::HandleOverlap);
		Movement->OnProjectileStop.AddDynamic(this, &AEnemyProjectile::HandleStop);
	}
}

void AEnemyProjectile::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(GetWorld());
	if (bImpacted || !CombatSubsystem || !CombatSubsystem->IsEnemyTarget(OtherActor))
	{
		return;
	}

	UGameplayStatics::ApplyDamage(OtherActor, Damage, GetInstigatorController(), this, DamageTypeClass);
	Impact();
}

void AEnemyProjectile::HandleStop(const FHitResult& ImpactResult)
{
	Impact();
}

void AEnemyProjectile::Impact()
{
	if (bImpacted)
	{
		return;
	}

	bImpacted = true;
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Movement->StopMovementImmediately();

	// 바로 지우면 멀티캐스트가 닿기 전에 액터가 사라진다.
	Multicast_Impact();
	SetLifeSpan(FMath::Max(ImpactLingerTime, KINDA_SMALL_NUMBER));
}

void AEnemyProjectile::Multicast_Impact_Implementation()
{
	Mesh->SetVisibility(false);

	if (Trail)
	{
		Trail->Deactivate();
	}

	if (ImpactEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, ImpactEffect, GetActorLocation(), GetActorRotation());
	}
}

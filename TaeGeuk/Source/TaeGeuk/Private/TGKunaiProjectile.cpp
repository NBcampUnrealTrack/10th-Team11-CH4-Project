#include "TGKunaiProjectile.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "CheonmaHealthComponent.h"
#include "Enemy/EnemyCharacter.h"

// 기본값 설정
ATGKunaiProjectile::ATGKunaiProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	// 충돌 컴포넌트 생성 및 루트 설정
	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionComponent"));
	SetRootComponent(CollisionComponent);

	// 충돌 범위 설정
	CollisionComponent->SetSphereRadius(30.f);

	// 메시 컴포넌트 생성
	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	MeshComponent->SetupAttachment(CollisionComponent);

	// 메시 자체의 충돌은 비활성화
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 투사체 이동 컴포넌트 생성
	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));

	// 초기 이동 속도
	ProjectileMovement->InitialSpeed = 2000.f;
	ProjectileMovement->MaxSpeed = 2000.f;

	// 중력 영향 제거
	ProjectileMovement->ProjectileGravityScale = 0.f;

	// 이동 방향을 일정하게 유지
	ProjectileMovement->bRotationFollowsVelocity = true;

	// 쿠나이 충돌 이벤트 연결
	CollisionComponent->OnComponentHit.AddDynamic(
		this,
		&ATGKunaiProjectile::OnKunaiHit
	);
}

void ATGKunaiProjectile::BeginPlay()
{
	Super::BeginPlay();
}

void ATGKunaiProjectile::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

// 쿠나이 충돌 처리
void ATGKunaiProjectile::OnKunaiHit(
	UPrimitiveComponent* HitComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	FVector NormalImpulse,
	const FHitResult& Hit
)
{
	// 자신이나 유효하지 않은 대상과 충돌한 경우 무시
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	// 이미 피해를 준 대상과 다시 충돌한 경우 무시
	if (HitActors.Contains(OtherActor))
	{
		return;
	}

	// 일반 몬스터인지 확인
	AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(OtherActor);

	if (Enemy)
	{
		if (Enemy->IsDead())
		{
			return;
		}

		// 피해를 준 대상 기록
		HitActors.Add(OtherActor);

		// 에너미에게 피해 적용
		UGameplayStatics::ApplyDamage(
			Enemy,
			Damage,
			GetInstigatorController(),
			this,
			nullptr
		);

		UE_LOG(LogTemp, Warning,
			TEXT("[Kunai] Target: %s | Damage: %.1f | HP: %.1f / %.1f"),
			*Enemy->GetName(),
			Damage,
			Enemy->GetHealth(),
			Enemy->GetMaxHealth());
	}
	else
	{
		// 보스 체력 컴포넌트 확인
		UCheonmaHealthComponent* BossHealth =
			OtherActor->FindComponentByClass<UCheonmaHealthComponent>();

		if (!BossHealth || BossHealth->IsDead() ||
			BossHealth->IsTransitionPending())
		{
			return;
		}

		// 피해를 준 대상 기록
		HitActors.Add(OtherActor);

		// 보스에게 피해 적용
		UGameplayStatics::ApplyDamage(
			OtherActor,
			Damage,
			GetInstigatorController(),
			this,
			nullptr
		);

		UE_LOG(LogTemp, Warning,
			TEXT("[Kunai] Boss: %s | Damage: %.1f | HP: %.1f / %.1f"),
			*OtherActor->GetName(),
			Damage,
			BossHealth->GetCurrentHP(),
			BossHealth->GetMaxHP());
	}

	// 각성 상태가 아니라면 충돌 후 쿠나이 제거
	if (!bCanPierce)
	{
		Destroy();
	}
}

#include "Civilian/CivilianCharacter.h"

#include "Civilian/CivilianAIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "GameFramework/CharacterMovementComponent.h"

ACivilianCharacter::ACivilianCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	AIControllerClass = ACivilianAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = 450.f;

	// 장식이 전투를 방해하지 않게 플레이어와 적은 그냥 통과하고, 카메라도 밀어내지 않는다.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
}

#include "MonsterSpawn/TGMonsterLevelComponent.h"

#include "Net/UnrealNetwork.h"

UTGMonsterLevelComponent::UTGMonsterLevelComponent()
{
	SetIsReplicatedByDefault(true);
}

void UTGMonsterLevelComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTGMonsterLevelComponent, MonsterLevel);
}

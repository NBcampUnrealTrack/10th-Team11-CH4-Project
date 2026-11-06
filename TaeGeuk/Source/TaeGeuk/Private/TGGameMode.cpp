#include "TGGameMode.h"
#include "TGPlayerCharacter.h"

ATGGameMode::ATGGameMode()
{
	DefaultPawnClass = ATGPlayerCharacter::StaticClass();
}

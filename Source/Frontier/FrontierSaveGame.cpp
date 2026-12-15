#include "FrontierSaveGame.h"

FString UFrontierRunSaveGame::GetRunSlotName(int32 SlotIndex)
{
	return FString::Printf(TEXT("FrontierRunSlot_%d"), FMath::Clamp(SlotIndex, 0, UFrontierProfileSaveGame::MaxRunSlots - 1));
}

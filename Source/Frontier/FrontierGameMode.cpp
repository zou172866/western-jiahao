#include "FrontierGameMode.h"
#include "Frontier.h"
#include "FrontierCharacter.h"
#include "FrontierPlayerController.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"

AFrontierGameMode::AFrontierGameMode()
{
	DefaultPawnClass = AFrontierCharacter::StaticClass();
	PlayerControllerClass = AFrontierPlayerController::StaticClass();
}

AActor* AFrontierGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (UWorld* World = GetWorld())
	{
		APlayerStart* FallbackStart = nullptr;
		for (TActorIterator<APlayerStart> It(World); It; ++It)
		{
			APlayerStart* Start = *It;
			if (!FallbackStart)
			{
				FallbackStart = Start;
			}
#if WITH_EDITOR
			if (Start->GetActorLabel().Equals(TEXT("PlayerStart_Street"), ESearchCase::IgnoreCase))
			{
				StreetSpawnReference = Start->GetActorLocation();
				StreetSpawnRotation = FRotator(0.0f, Start->GetActorRotation().Yaw, 0.0f);
				return Start;
			}
#endif
			if (Start->GetName().Contains(TEXT("PlayerStart_Street")))
			{
				StreetSpawnReference = Start->GetActorLocation();
				StreetSpawnRotation = FRotator(0.0f, Start->GetActorRotation().Yaw, 0.0f);
				return Start;
			}
		}

		if (FallbackStart)
		{
			StreetSpawnReference = FallbackStart->GetActorLocation();
			StreetSpawnRotation = FRotator(0.0f, FallbackStart->GetActorRotation().Yaw, 0.0f);
			return FallbackStart;
		}
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}

void AFrontierGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);

	if (AFrontierCharacter* Char = NewPlayer ? Cast<AFrontierCharacter>(NewPlayer->GetPawn()) : nullptr)
	{
		Char->SnapToGroundAndReset(StreetSpawnReference, StreetSpawnRotation);
	}
}

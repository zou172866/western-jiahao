#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FrontierGameMode.generated.h"

UCLASS()
class FRONTIER_API AFrontierGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFrontierGameMode();

	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void RestartPlayer(AController* NewPlayer) override;

	UFUNCTION(BlueprintPure, Category = "Frontier")
	FVector GetStreetSpawnReference() const { return StreetSpawnReference; }

	UFUNCTION(BlueprintPure, Category = "Frontier")
	FRotator GetStreetSpawnRotation() const { return StreetSpawnRotation; }

private:
	FVector StreetSpawnReference = FVector(-1750.0f, 0.0f, 163.0f);
	FRotator StreetSpawnRotation = FRotator::ZeroRotator;
};

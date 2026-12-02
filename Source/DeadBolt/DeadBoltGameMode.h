// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DeadBoltGameMode.generated.h"

UCLASS(minimalapi)
class ADeadBoltGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADeadBoltGameMode();

	UFUNCTION(BlueprintImplementableEvent)
	void EndGame();
};




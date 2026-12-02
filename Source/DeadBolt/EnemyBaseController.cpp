

#include "EnemyBaseController.h"
#include "Kismet/GameplayStatics.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "DeadBoltCharacter.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

// Sets default values
AEnemyBaseController::AEnemyBaseController()
{
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

}

// Called when the players spawn
void AEnemyBaseController::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		// check to target the nearest player
		GetWorldTimerManager().SetTimer(ChaseTimer, this, &AEnemyBaseController::ChasePlayer, 0.5f, true);
		//swing every second
		GetWorldTimerManager().SetTimer(AttackTimer, this, &AEnemyBaseController::TryAttack, 1.f, true);
	}
}

//search for nearest player
APawn* AEnemyBaseController::GetNearestPlayer() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!GameState)
	{
		return nullptr;
	}

	APawn* Nearest = nullptr;
	float BestDist = TNumericLimits<float>::Max();

	for (APlayerState* PS : GameState->PlayerArray)
	{
		//Dont target dead players
		const ADeadBoltCharacter* Character = Cast<ADeadBoltCharacter>(PS->GetPawn());
		if (!Character || Character->IsDead())
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(GetActorLocation(), Character->GetActorLocation());
		if (DistSq < BestDist)
		{
			BestDist = DistSq;
			Nearest = const_cast<ADeadBoltCharacter*>(Character);
		}
	}
	return Nearest;
}

//Make the enemy chase the player
void AEnemyBaseController::ChasePlayer()
{
	AAIController* AI = Cast<AAIController>(GetController());
	APawn* Player = GetNearestPlayer();

	if (AI && Player)
	{
		AI->MoveToActor(Player, 100.f);
	}
}

void AEnemyBaseController::Hit(float Damage, ADeadBoltCharacter* Attacker)
{
	if (!HasAuthority() || Health <= 0.f)
	{
		return;
	}

	Health -= Damage;

	if (Health <= 0.f)
	{
		if (Attacker)
		{
			Attacker->Kills++;
		}
		Destroy();
	}
}

// Controls the enemies range and attack speed
void AEnemyBaseController::TryAttack()
{
	APawn* Player = GetNearestPlayer();
	if (Player && FVector::Dist(GetActorLocation(), Player->GetActorLocation()) <= AttackRange)
	{
		UGameplayStatics::ApplyDamage(Player, AttackDamage, GetController(), this, UDamageType::StaticClass());
	}
}





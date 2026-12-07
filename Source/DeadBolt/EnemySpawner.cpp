// Fill out your copyright notice in the Description page of Project Settings.


#include "EnemySpawner.h"
#include "EnemyBaseController.h"
#include "Net/UnrealNetwork.h"
#include "Engine/TargetPoint.h"
#include "Kismet/GameplayStatics.h"

// Sets default values
AEnemySpawner::AEnemySpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

// Syncing varibales for all clients
void AEnemySpawner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AEnemySpawner, CurrentWave);
	DOREPLIFETIME(AEnemySpawner, EnemiesAlive);
	DOREPLIFETIME(AEnemySpawner, WavesRemaining);
}

// Called when the players spawn in the room
void AEnemySpawner::BeginPlay()
{
	Super::BeginPlay();

	//Only the server runs wave logic
	if (HasAuthority())
	{
		//Setting spawn-points
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), ATargetPoint::StaticClass(), SpawnPoints);

		GetWorldTimerManager().SetTimer(WaveTimer, this, &AEnemySpawner::StartNextWave, TimeBetweenWaves, false);
	}
}

//This controlles the between time and increased count of enemies each wave.
void AEnemySpawner::StartNextWave()
{
	CurrentWave++;

	//increase amount of enemies each wave
	EnemiesToSpawn = EnemiesInFirstWave + (CurrentWave - 1) * ExtraEnemiesPerWave;

	//This controlls how quickly the enemies spawn in the next wave
	GetWorldTimerManager().SetTimer(SpawnTimer, this, &AEnemySpawner::SpawnEnemy, SpawnInterval, true);
}

//Controlles the spawning of each enemy
void AEnemySpawner::SpawnEnemy()
{
	//Only stop when there are no more enemies to spawn
	if (EnemiesToSpawn <= 0 || !EnemyClass)
	{
		GetWorldTimerManager().ClearTimer(SpawnTimer);
		return;
	}

	// Pick a random spawner (corner) to spawn at
	AActor* Point = SpawnPoints[FMath::RandRange(0, SpawnPoints.Num() - 1)];

	// Spawn the enemy if blocked
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AEnemyBaseController* Enemy = GetWorld()->SpawnActor<AEnemyBaseController>(EnemyClass, Point->GetActorLocation(), Point->GetActorRotation(), Params);

	//Decrease amount left to spawn
	EnemiesToSpawn--;

	//Counting enemies that exist for HUD and looking for their death
	if (Enemy)
	{
		EnemiesAlive++;
		Enemy->OnDestroyed.AddDynamic(this, &AEnemySpawner::OnEnemyDestroyed);
	}
}

void AEnemySpawner::OnEnemyDestroyed(AActor* DestroyedActor)
{
	EnemiesAlive--;

	// Wave is over only when everything is spawned AND everything is dead
	if (EnemiesAlive > 0 || EnemiesToSpawn > 0)
	{
		return;
	}

	WavesRemaining--;

	//Checking if last wave is cleared
	if (CurrentWave >= MaxWaves)
	{
		UE_LOG(LogTemp, Warning, TEXT("All waves cleared!"));
		// later: open the escape here
		return;
	}

	//Start next wave is there is more
	GetWorldTimerManager().SetTimer(WaveTimer, this, &AEnemySpawner::StartNextWave, TimeBetweenWaves, false);
}

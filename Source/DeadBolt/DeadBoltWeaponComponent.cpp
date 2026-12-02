// Copyright Epic Games, Inc. All Rights Reserved.


#include "DeadBoltWeaponComponent.h"
#include "DeadBoltCharacter.h"
#include "DeadBoltProjectile.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Animation/AnimInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

// Sets default values for this component's properties
UDeadBoltWeaponComponent::UDeadBoltWeaponComponent()
{
	// Default offset from the character location for projectiles to spawn
	MuzzleOffset = FVector(100.0f, 0.0f, 10.0f);
	SetIsReplicatedByDefault(true);
}

void UDeadBoltWeaponComponent::Fire()
{
	if (Character == nullptr || Character->IsDead() || Character->GetController() == nullptr)
	{
		return;
	}

	if (Character == nullptr || Character->GetController() == nullptr)
	{
		return;
	}

	if (CurrentAmmo <= 0)
	{
		return;
	}

	ServerFire();

	// Try and play the sound if specified
	if (FireSound != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, FireSound, Character->GetActorLocation());
	}
	
	// Try and play a firing animation if specified
	if (FireAnimation != nullptr)
	{
		// Get the animation object for the arms mesh
		UAnimInstance* AnimInstance = Character->GetMesh1P()->GetAnimInstance();
		if (AnimInstance != nullptr)
		{
			AnimInstance->Montage_Play(FireAnimation, 1.f);
		}
	}
}

void UDeadBoltWeaponComponent::ServerFire_Implementation()
{

	if (Character == nullptr || Character->IsDead() || Character->GetController() == nullptr)
	{
		return;
	}

	if (Character == nullptr || Character->GetController() == nullptr || CurrentAmmo <= 0)
	{
		return;
	}
	CurrentAmmo--;

	if (ProjectileClass != nullptr)
	{
		UWorld* const World = GetWorld();
		if (World != nullptr)
		{
			APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());
			const FRotator SpawnRotation = PlayerController->PlayerCameraManager->GetCameraRotation();
			// MuzzleOffset is in camera space, so transform it to world space before offsetting from the character location to find the final muzzle position
			const FVector SpawnLocation = GetOwner()->GetActorLocation() + SpawnRotation.RotateVector(MuzzleOffset);

			//Set Spawn Collision Handling Override
			FActorSpawnParameters ActorSpawnParams;
			ActorSpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
			ActorSpawnParams.Owner = Character;
			ActorSpawnParams.Instigator = Character;

			// Spawn the projectile at the muzzle
			World->SpawnActor<ADeadBoltProjectile>(ProjectileClass, SpawnLocation, SpawnRotation, ActorSpawnParams);
		}
	}
}

void UDeadBoltWeaponComponent::Reload()
{
	ServerReload();
}

bool UDeadBoltWeaponComponent::ServerFire_Validate()
{
	return true;
}

void UDeadBoltWeaponComponent::ServerReload_Implementation()
{
	if (Character == nullptr || Character->IsDead() || bIsReloading || CurrentAmmo >= MaxAmmo)
	{
		return;
	}

	bIsReloading = true;
	GetWorld()->GetTimerManager().SetTimer(ReloadTimer, this, &UDeadBoltWeaponComponent::FinishReload, ReloadTime, false);
}

void UDeadBoltWeaponComponent::FinishReload()
{
	CurrentAmmo = MaxAmmo;
	bIsReloading = false;
}

bool UDeadBoltWeaponComponent::AttachWeapon(ADeadBoltCharacter* TargetCharacter)
{
	Character = TargetCharacter;

	if (GetOwner() != nullptr && GetOwner()->HasAuthority())
	{
		GetOwner()->SetOwner(Character);
	}

	// Check that the character is valid, and has no weapon component yet
	if (Character == nullptr || Character->GetInstanceComponents().FindItemByClass<UDeadBoltWeaponComponent>())
	{
		return false;
	}

	// Attach the weapon to the First Person Character
	FAttachmentTransformRules AttachmentRules(EAttachmentRule::SnapToTarget, true);
	AttachToComponent(Character->GetMesh1P(), AttachmentRules, FName(TEXT("GripPoint")));

	// Set up action bindings
	if (APlayerController* PlayerController = Cast<APlayerController>(Character->GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			// Set the priority of the mapping to 1, so that it overrides the Jump action with the Fire action when using touch input
			Subsystem->AddMappingContext(FireMappingContext, 1);
		}

		if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerController->InputComponent))
		{
			// Fire
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Triggered, this, &UDeadBoltWeaponComponent::Fire);
			EnhancedInputComponent->BindAction(ReloadAction, ETriggerEvent::Started, this, &UDeadBoltWeaponComponent::Reload);
		}
	}

	return true;
}

void UDeadBoltWeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UDeadBoltWeaponComponent, CurrentAmmo);
	DOREPLIFETIME(UDeadBoltWeaponComponent, bIsReloading);
}

void UDeadBoltWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// ensure we have a character owner
	if (Character != nullptr)
	{
		// remove the input mapping context from the Player Controller
		if (APlayerController* PlayerController = Cast<APlayerController>(Character->GetController()))
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
			{
				Subsystem->RemoveMappingContext(FireMappingContext);
			}
		}
	}

	// maintain the EndPlay call chain
	Super::EndPlay(EndPlayReason);
}
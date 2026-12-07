
#include "DeadBoltCharacter.h"
#include "DeadBoltProjectile.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Engine/LocalPlayer.h"
#include "Net/UnrealNetwork.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "DeadBoltGameMode.h"
#include "DeadBoltWeaponComponent.h"

DEFINE_LOG_CATEGORY(LogTemplateCharacter);

//////////////////////////////////////////////////////////////////////////
// ADeadBoltCharacter

ADeadBoltCharacter::ADeadBoltCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);
		
	// Create a CameraComponent	
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCameraComponent->SetupAttachment(GetCapsuleComponent());
	FirstPersonCameraComponent->SetRelativeLocation(FVector(-10.f, 0.f, 60.f)); // Position the camera
	FirstPersonCameraComponent->bUsePawnControlRotation = true;

	// Create a mesh component that will be used when being viewed from a '1st person' view (when controlling this pawn)
	Mesh1P = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CharacterMesh1P"));
	Mesh1P->SetOnlyOwnerSee(true);
	Mesh1P->SetupAttachment(FirstPersonCameraComponent);
	Mesh1P->bCastDynamicShadow = false;
	Mesh1P->CastShadow = false;
	Mesh1P->SetRelativeLocation(FVector(-30.f, 0.f, -150.f));

	bReplicates = true;

}

//////////////////////////////////////////////////////////////////////////// Input

void ADeadBoltCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// Add Input Mapping Context
	if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
	}
}

void ADeadBoltCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{	
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ADeadBoltCharacter::Move);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ADeadBoltCharacter::Look);
	}
	else
	{
		UE_LOG(LogTemplateCharacter, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void ADeadBoltCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		// add movement 
		AddMovementInput(GetActorForwardVector(), MovementVector.Y);
		AddMovementInput(GetActorRightVector(), MovementVector.X);
	}
}

void ADeadBoltCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(LookAxisVector.X);
		AddControllerPitchInput(LookAxisVector.Y);
	}
}

void ADeadBoltCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADeadBoltCharacter, Health);
	DOREPLIFETIME(ADeadBoltCharacter, Kills);
}

float ADeadBoltCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority()) return 0.f;

	Health = FMath::Clamp(Health - DamageAmount, 0.f, 100.f);

	if (Health <= 0.f)
	{
		Die();
	}
	return DamageAmount;
}

void ADeadBoltCharacter::Die()   
{
	bIsDead = true;
	GetCharacterMovement()->DisableMovement();
	MulticastOnDeath();

	// Find another living player to spectate
	AActor* Target = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		ADeadBoltCharacter* Other = Cast<ADeadBoltCharacter>(It->Get()->GetPawn());
		if (Other && Other != this && !Other->IsDead())
		{
			Target = Other;
			break;
		}
	}

	// if both players are dead end the game
	if (!Target)
	{
		if (ADeadBoltGameMode* GM = GetWorld()->GetAuthGameMode<ADeadBoltGameMode>())
		{
			GM->EndGame();
			MulticastGameOver();
		}
	}

	ClientStartSpectating(Target);
}

//Make the player dissapear after death
void ADeadBoltCharacter::MulticastOnDeath_Implementation()
{

	bIsDead = true;

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetVisibility(false);
	Mesh1P->SetVisibility(false);
	UpdateWeaponForDeath();

}

// runs only on the dead player's client
void ADeadBoltCharacter::ClientStartSpectating_Implementation(AActor* Target)   
{
	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC) return;

	DisableInput(PC);

	if (Target)
	{
		PC->SetViewTargetWithBlend(Target, 0.5f);
	}
}

//Make the weapon dissapear after death
void ADeadBoltCharacter::UpdateWeaponForDeath()
{
	if (UDeadBoltWeaponComponent* Weapon = FindComponentByClass<UDeadBoltWeaponComponent>())
	{
		Weapon->SetHiddenInGame(true);
	}
}

void ADeadBoltCharacter::MulticastGameOver_Implementation()
{
	ShowLoseScreen();
}

void ADeadBoltCharacter::OnRep_Health()
{

}
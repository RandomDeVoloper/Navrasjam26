#include "RaftCharacter.h"

#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "OceanDriftPlank.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float CapsuleRadius = 42.f;
	constexpr float CapsuleHalfHeight = 96.f;

	// Kapsül merkezinden göze olan yükseklik (cm).
	constexpr float EyeHeight = 72.f;

	// Kamera başa bundan yakınsa model gizlenir, yoksa kafanın içini görürüz (cm).
	constexpr float HideMeshDistance = 60.f;

	constexpr float MinPitch = -75.f;
	constexpr float FirstPersonMaxPitch = 85.f;

	template <typename T>
	T* FindAsset(const TCHAR* Path)
	{
		ConstructorHelpers::FObjectFinder<T> Finder(Path);
		return Finder.Object;
	}
}

ARaftCharacter::ARaftCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	// Sal fizikle hareket ediyor. Kapsül fiziksel bir cisim olursa yükselen sal ona çarpar ve titrer;
	// yürüme ve zemin kontrolü için sorgu çarpışması yeterli.
	GetCapsuleComponent()->InitCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->RotationRate = FRotator(0.f, 600.f, 0.f);
	Movement->MaxWalkSpeed = 350.f;
	Movement->MinAnalogWalkSpeed = 20.f;
	Movement->JumpZVelocity = 450.f;
	Movement->AirControl = 0.35f;
	Movement->BrakingDecelerationWalking = 2000.f;
	Movement->BrakingDecelerationFalling = 1500.f;
	Movement->bBasedMovementIgnorePhysicsBase = true;
	Movement->bStayBasedInAir = true; // Zıplarken de salla birlikte gider, yoksa sal altından kayar.

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -CapsuleHalfHeight), FRotator(0.f, -90.f, 0.f));
	Body->bCastHiddenShadow = true; // Birinci şahısta gövde görünmez ama gölgesi güverteye düşer.
	Body->SetSkeletalMeshAsset(FindAsset<USkeletalMesh>(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple")));

	static ConstructorHelpers::FClassFinder<UAnimInstance> AnimClass(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	if (AnimClass.Succeeded())
	{
		Body->SetAnimInstanceClass(AnimClass.Class);
	}

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, EyeHeight));
	CameraBoom->TargetArmLength = ThirdPersonDistance;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	MappingContexts.Add(FindAsset<UInputMappingContext>(TEXT("/Game/Input/IMC_Default.IMC_Default")));
	MappingContexts.Add(FindAsset<UInputMappingContext>(TEXT("/Game/Input/IMC_MouseLook.IMC_MouseLook")));
	MoveAction = FindAsset<UInputAction>(TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
	LookAction = FindAsset<UInputAction>(TEXT("/Game/Input/Actions/IA_Look.IA_Look"));
	MouseLookAction = FindAsset<UInputAction>(TEXT("/Game/Input/Actions/IA_MouseLook.IA_MouseLook"));
	JumpAction = FindAsset<UInputAction>(TEXT("/Game/Input/Actions/IA_Jump.IA_Jump"));
}

void ARaftCharacter::BeginPlay()
{
	Super::BeginPlay();

	for (TActorIterator<AOceanDriftPlank> It(GetWorld()); It; ++It)
	{
		Raft = *It;
		break;
	}

	ViewAlpha = bFirstPerson ? 1.f : 0.f;
	ApplyMovementMode();
	UpdateView(0.f);
}

void ARaftCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();

	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
	{
		for (const UInputMappingContext* Context : MappingContexts)
		{
			if (Context)
			{
				Subsystem->AddMappingContext(Context, 0);
			}
		}
	}
}

void ARaftCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindKey(ToggleViewKey, IE_Pressed, this, &ARaftCharacter::ToggleView);

	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ARaftCharacter::Move);
		Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ARaftCharacter::Look);
		Input->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ARaftCharacter::Look);
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	}
}

void ARaftCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotationMatrix Yaw(FRotator(0.f, GetControlRotation().Yaw, 0.f));
	AddMovementInput(Yaw.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(Yaw.GetUnitAxis(EAxis::Y), Axis.X);
}

void ARaftCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void ARaftCharacter::ToggleView()
{
	bFirstPerson = !bFirstPerson;
	ApplyMovementMode();
}

void ARaftCharacter::ApplyMovementMode()
{
	// Üçüncü şahıs: gittiği yöne döner. Birinci şahıs: baktığı yöne döner.
	GetCharacterMovement()->bOrientRotationToMovement = !bFirstPerson;
	GetCharacterMovement()->bUseControllerDesiredRotation = bFirstPerson;
}

void ARaftCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateView(DeltaSeconds);

	if (Raft.IsValid() && GetActorLocation().Z < Raft->GetDeckLocation().Z - FallResetDepth)
	{
		PlaceOnRaft();
	}
}

void ARaftCharacter::UpdateView(float DeltaSeconds)
{
	const float Target = bFirstPerson ? 1.f : 0.f;
	ViewAlpha = ViewBlendTime > 0.f ? FMath::FInterpConstantTo(ViewAlpha, Target, DeltaSeconds, 1.f / ViewBlendTime) : Target;
	const float Blend = FMath::SmoothStep(0.f, 1.f, ViewAlpha);

	CameraBoom->TargetArmLength = FMath::Lerp(ThirdPersonDistance, 0.f, Blend);

	if (const APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (APlayerCameraManager* CameraManager = PlayerController->PlayerCameraManager)
		{
			CameraManager->ViewPitchMin = MinPitch;
			CameraManager->ViewPitchMax = FMath::Lerp(ThirdPersonMaxPitch, FirstPersonMaxPitch, Blend);
		}
	}

	// Kol bir engele çarpıp kısaldığında da geçerli olsun diye gerçek mesafeye bakıyoruz.
	const float CameraDistance = FVector::Dist(FollowCamera->GetComponentLocation(), CameraBoom->GetComponentLocation());
	GetMesh()->SetOwnerNoSee(FMath::Min(CameraDistance, CameraBoom->TargetArmLength) < HideMeshDistance);
}

void ARaftCharacter::PlaceOnRaft()
{
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocation(Raft->GetDeckLocation() + FVector(0.f, 0.f, CapsuleHalfHeight + 5.f), false, nullptr, ETeleportType::TeleportPhysics);
}

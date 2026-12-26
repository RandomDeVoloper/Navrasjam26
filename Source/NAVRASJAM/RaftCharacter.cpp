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
#include "RaftCheckpoint.h"
#include "RaftHUD.h"
#include "RaftModules.h"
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

	// Kameranın dönüşe yetişme ve ortalanma hızları (1/sn).
	constexpr float SwingRate = 6.f;
	constexpr float RollRate = 5.f;
	constexpr float RecenterRate = 2.5f;

	// Taşınan modülün ortası kapsül merkezinin bu kadar altında durur (cm).
	constexpr float CarryDrop = 10.f;

	template <typename T>
	T* FindAsset(const TCHAR* Path)
	{
		ConstructorHelpers::FObjectFinder<T> Finder(Path);
		return Finder.Object;
	}

	// Oyuncunun ayaklarına en yakın T. Yuvalar ve modüller yalnızca salda olmak zorunda değil,
	// çevredeki mekanizmalarda da bulunabilir; o yüzden bütün dünyaya bakıyoruz.
	template <typename T, typename FilterType, typename PointType>
	T* FindNearest(const ARaftCharacter& Player, double Reach, FilterType Filter, PointType GetPoint)
	{
		const FVector Feet = Player.GetActorLocation() - FVector(0.0, 0.0, CapsuleHalfHeight);
		T* Best = nullptr;
		for (TActorIterator<T> It(Player.GetWorld()); It; ++It)
		{
			const double Distance = FVector::Dist(GetPoint(**It), Feet);
			if (Distance < Reach && Filter(**It))
			{
				Best = *It;
				Reach = Distance;
			}
		}
		return Best;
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

	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (PlayerController)
	{
		PlayerController->ClientSetHUD(ARaftHUD::StaticClass());
	}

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
	PlayerInputComponent->BindKey(InteractKey, IE_Pressed, this, &ARaftCharacter::Interact);
	PlayerInputComponent->BindKey(RemoveKey, IE_Pressed, this, &ARaftCharacter::RemoveModule);
	PlayerInputComponent->BindKey(InstallKey, IE_Pressed, this, &ARaftCharacter::InstallModule);
	PlayerInputComponent->BindKey(BrakeKey, IE_Pressed, this, &ARaftCharacter::ToggleBrake);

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
	if (IsAtControls())
	{
		ControlInput = Axis;
		return;
	}

	const FRotationMatrix Yaw(FRotator(0.f, GetControlRotation().Yaw, 0.f));
	AddMovementInput(Yaw.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(Yaw.GetUnitAxis(EAxis::Y), Axis.X);
}

void ARaftCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Axis.IsNearlyZero())
	{
		LastLookTime = GetWorld()->GetTimeSeconds();
	}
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
	UpdateTurnView(DeltaSeconds);
	DriveRaft(DeltaSeconds);

	if (PendingGive.IsValid() && (!Carried.IsValid() || FindSocketInReach() != PendingGive.Get()))
	{
		PendingGive.Reset();
	}

	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	const bool bRestart = PlayerController && PlayerController->IsInputKeyDown(RestartKey);
	const float LastHeld = RestartHeld;
	RestartHeld = bRestart ? RestartHeld + DeltaSeconds : 0.f;
	if (LastHeld < RestartHoldTime && RestartHeld >= RestartHoldTime)
	{
		GetWorld()->GetSubsystem<URaftCheckpoint>()->Restore();
	}

	if (Raft.IsValid())
	{
		const FVector Deck = Raft->GetDeckLocation();
		if (GetActorLocation().Z < Deck.Z - FallResetDepth || FVector::Dist2D(GetActorLocation(), Deck) > StrandDistance)
		{
			PlaceOnRaft();
		}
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

void ARaftCharacter::UpdateTurnView(float DeltaSeconds)
{
	AController* ViewController = GetController();
	if (!ViewController || !Raft.IsValid())
	{
		return;
	}

	// Hareket bileşeni kamerayı salla birebir döndürür; o zaman sal ekranda hiç dönmüyormuş gibi durur.
	// Dönüş hızıyla orantılı geride kalınca salın burnu önce savrulur, kamera arkasından yetişir.
	const bool bDriving = IsAtControls();
	const float TurnRate = FMath::RadiansToDegrees(Raft->GetBody()->GetPhysicsAngularVelocityInRadians().Z);
	const float SwingTarget = bDriving ? FMath::Clamp(-TurnRate * TurnLag, -MaxTurnSwing, MaxTurnSwing) : 0.f;
	const float LastSwing = TurnSwing;
	TurnSwing = FMath::Lerp(TurnSwing, SwingTarget, 1.f - FMath::Exp(-SwingRate * DeltaSeconds));

	FRotator View = ViewController->GetControlRotation();
	View.Yaw += TurnSwing - LastSwing;
	if (bDriving && GetWorld()->GetTimeSeconds() - LastLookTime > RecenterDelay)
	{
		const float Off = FRotator::NormalizeAxis(View.Yaw - TurnSwing - Raft->GetActorRotation().Yaw);
		View.Yaw -= Off * (1.f - FMath::Exp(-RecenterRate * DeltaSeconds));
	}
	ViewController->SetControlRotation(View);

	// Ufuk dümenle aynı anda yatar: sal daha dönmeye başlamadan tuşun karşılığı görünür.
	const ARaftRudder* Rudder = Cast<ARaftRudder>(Controls.Get());
	const float RollTarget = Rudder ? SteerRoll * Rudder->GetSteerAngle() / ARaftRudder::MaxSteerAngle : 0.f;
	ViewRoll = FMath::Lerp(ViewRoll, RollTarget, 1.f - FMath::Exp(-RollRate * DeltaSeconds));
	FollowCamera->SetRelativeRotation(FRotator(0.f, 0.f, ViewRoll));
}

bool ARaftCharacter::CanJumpInternal_Implementation() const
{
	return !IsAtControls() && Super::CanJumpInternal_Implementation();
}

ARaftSocket* ARaftCharacter::FindSocketInReach() const
{
	return FindNearest<ARaftSocket>(*this, InteractReach, [](const ARaftSocket&) { return true; }, [](const ARaftSocket& Socket) { return Socket.GetActorLocation(); });
}

ARaftModule* ARaftCharacter::FindModuleInReach() const
{
	return FindNearest<ARaftModule>(*this, InteractReach,
		[this](const ARaftModule& Module) { return &Module != Carried.Get() && !Module.IsGiven(); },
		[](const ARaftModule& Module) { return Module.GetReachPoint(); });
}

FRaftPromptInfo ARaftCharacter::GetPromptInfo() const
{
	FRaftPromptInfo Info;
	const auto Add = [&Info](const FKey& InKey, const FString& Action)
	{
		Info.Entries.Add({ InKey.GetDisplayName().ToString(), Action });
	};

	if (IsAtControls())
	{
		if (Controls->IsA<ARaftRudder>())
		{
			Info.Entries.Add({ TEXT("A/D"), TEXT("Dümen") });
		}
		if (Raft.IsValid() && Raft->FindModule<ARaftMotor>())
		{
			Info.Entries.Add({ TEXT("W/S"), TEXT("İleri / geri") });
		}
		if (const ARaftBrake* Brake = Raft.IsValid() ? Raft->FindModule<ARaftBrake>() : nullptr)
		{
			Add(BrakeKey, Brake->GetPrompt());
		}
		Add(InteractKey, TEXT("Bırak"));
		return Info;
	}

	if (Carried.IsValid())
	{
		const FString Name = Carried->GetModuleName();
		const ARaftSocket* Socket = FindSocketInReach();
		if (Socket && Socket->GetModule())
		{
			Info.Result = TEXT("Bu yuva dolu.");
			Info.bWarning = true;
		}
		else if (Socket && !Socket->Accepts(Carried.Get()))
		{
			// Yuva belirli bir tür istiyorsa gerçek gereksinimi söyle.
			const UClass* Wanted = Socket->GetAcceptedModule().Get();
			const FString WantedName = Wanted ? GetDefault<ARaftModule>(Wanted)->GetModuleName() : FString();
			Info.Result = WantedName.IsEmpty() ? Name + TEXT(" bu yuvaya uymaz.") : FString::Printf(TEXT("Bu yuva %s istiyor."), *WantedName);
			Info.bWarning = true;
		}
		else if (Socket)
		{
			Add(InstallKey, !Socket->LocksModule() ? Name + TEXT(" tak") : PendingGive == Socket ? TEXT("Onayla") : Name + TEXT(" ver"));
			if (Socket->LocksModule())
			{
				const FString Ability = Carried->GetAbilityName();
				Info.Result = Ability.IsEmpty()
					? FString(TEXT("Bölüm bitene kadar kapıda kalır, sonra sala geri döner."))
					: FString::Printf(TEXT("Verirsen salın %s bölüm bitene kadar devre dışı kalır; sonra geri döner."), *Ability);
				Info.bWarning = PendingGive == Socket;
			}
		}

		FHitResult Ground;
		if (FindDropSpot(Ground))
		{
			Add(RemoveKey, Name + TEXT(" bırak"));
		}
		else if (Info.Entries.IsEmpty() && Info.Result.IsEmpty())
		{
			Info.Result = TEXT("Burada bırakılamaz.");
		}
		return Info;
	}

	const ARaftModule* Module = FindModuleInReach();
	if (!Module)
	{
		return Info;
	}
	if (!Module->IsInstalled())
	{
		Add(RemoveKey, Module->GetModuleName() + TEXT(" al"));
		return Info;
	}
	const FString Use = Module->GetPrompt();
	if (!Use.IsEmpty())
	{
		Add(InteractKey, Use);
	}
	Add(RemoveKey, Module->GetModuleName() + TEXT(" sök"));

	// Söküm kuralı CONTROLS.md'deki tabloyla aynı: modül yalnızca yuvasına takılıyken çalışır.
	const FString Ability = Module->GetAbilityName();
	if (!Ability.IsEmpty())
	{
		Info.Result = FString::Printf(TEXT("Söktüğünde salın %s devre dışı kalır."), *Ability);
	}
	return Info;
}

FString ARaftCharacter::GetPrompt() const
{
	const FRaftPromptInfo Info = GetPromptInfo();
	FString Prompt;
	for (const FRaftPromptEntry& Entry : Info.Entries)
	{
		Prompt += Entry.Key + TEXT("  ") + Entry.Action + TEXT("      ");
	}
	return (Prompt + Info.Result).TrimEnd();
}

FString ARaftCharacter::GetWarning() const
{
	if (PendingGive.IsValid() && Carried.IsValid())
	{
		return FString::Printf(TEXT("%s bölüm bitene kadar gidecek: %s kaybolacak"), *Carried->GetModuleName(), *Carried->GetAbilityName());
	}
	return GetWorld()->GetTimeSeconds() - NoticeTime < 2.0 ? Notice : FString();
}

void ARaftCharacter::Notify(const FString& Text)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Text != Notice || Now - LastNotifyTime > 1.0)
	{
		Notice = Text;
		NoticeTime = Now;
		++NoticeSerial;
	}
	LastNotifyTime = Now;
}

void ARaftCharacter::Interact()
{
	if (IsAtControls())
	{
		LeaveControls();
		return;
	}

	ARaftModule* Module = Carried.IsValid() ? nullptr : FindModuleInReach();
	if (Module && Module->IsInstalled())
	{
		Module->Interact(*this);
	}
}

void ARaftCharacter::RemoveModule()
{
	if (Carried.IsValid())
	{
		FHitResult Ground;
		if (FindDropSpot(Ground))
		{
			const FBox Bounds = Carried->GetRestBounds();
			const FQuat Surface = FRotationMatrix::MakeFromZX(Ground.ImpactNormal, GetActorForwardVector()).ToQuat();
			const FVector Bottom(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
			Carried->SetActorLocationAndRotation(Ground.ImpactPoint - Surface.RotateVector(Bottom), Surface * Carried->GetRestRotation());
			Carried->AttachToActor(Ground.GetActor(), FAttachmentTransformRules::KeepWorldTransform);
			Carried->SetActorEnableCollision(true);
			Carried.Reset();
		}
		return;
	}

	ARaftModule* Module = FindModuleInReach();
	if (!Module)
	{
		return;
	}
	if (ARaftSocket* Socket = Cast<ARaftSocket>(Module->GetAttachParentActor()))
	{
		Socket->RemoveModule();
	}
	PickUp(*Module);
}

void ARaftCharacter::PickUp(ARaftModule& Module)
{
	LeaveControls();
	Carried = &Module;
	Module.SetActorEnableCollision(false);

	// Modüllerin orijini farklı yerlerde; gövdeyi saran kutuyu önümüze ortalıyoruz.
	const FBox Bounds = Module.GetRestBounds();
	const FVector Hold(CapsuleRadius * 0.5 + Bounds.GetExtent().X, 0.0, -CarryDrop);
	Module.AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
	Module.SetActorRelativeLocation(Hold - Bounds.GetCenter());
	Module.SetActorRelativeRotation(Module.GetRestRotation());
}

void ARaftCharacter::ReleaseCarried()
{
	LeaveControls();
	Carried.Reset();
	PendingGive.Reset();
}

bool ARaftCharacter::FindDropSpot(FHitResult& Ground) const
{
	FCollisionQueryParams Params(NAME_None, /*bTraceComplex=*/false, this);
	Params.AddIgnoredActor(Carried.Get());
	const FVector Start = Carried->GetReachPoint();
	return GetWorld()->LineTraceSingleByChannel(Ground, Start, Start - FVector(0.0, 0.0, CapsuleHalfHeight * 2.0), ECC_Pawn, Params)
		&& Ground.GetActor() && !Ground.GetActor()->IsA<ARaftModule>() && !Ground.GetActor()->IsA<ARaftSocket>();
}

void ARaftCharacter::InstallModule()
{
	ARaftSocket* Socket = FindSocketInReach();
	if (!Carried.IsValid() || !Socket)
	{
		return;
	}

	// Modülü vermek ilk basışta yalnızca uyarı gösterir, ikincisinde gerçekleşir.
	if (Socket->LocksModule() && PendingGive != Socket && !Socket->GetModule() && Socket->Accepts(Carried.Get()))
	{
		PendingGive = Socket;
		return;
	}
	if (Socket->InstallModule(Carried.Get()))
	{
		Carried.Reset();
	}
}

void ARaftCharacter::ToggleBrake()
{
	if (!IsAtControls())
	{
		return;
	}
	if (ARaftBrake* Brake = Raft->FindModule<ARaftBrake>())
	{
		Brake->Toggle();
	}
	else
	{
		Notify(TEXT("Fren yok, yavaşlatamazsın"));
	}
}

void ARaftCharacter::TakeControls(ARaftModule& Module)
{
	if (!Raft.IsValid())
	{
		return;
	}
	Controls = &Module;
	ControlInput = FVector2D::ZeroVector;

	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocationAndRotation(Module.GetOperatorSpot() + FVector(0.f, 0.f, CapsuleHalfHeight + 3.f),
		FRotator(0.f, Module.GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
}

void ARaftCharacter::LeaveControls()
{
	Controls.Reset();
}

void ARaftCharacter::DriveRaft(float DeltaSeconds)
{
	if (!IsAtControls() || !Raft.IsValid())
	{
		return;
	}

	// Dümen tuş bırakılınca ortaya döner, gaz olduğu yerde kalır.
	if (ARaftRudder* Rudder = Cast<ARaftRudder>(Controls.Get()))
	{
		Rudder->SetSteerAngle(FMath::FInterpConstantTo(Rudder->GetSteerAngle(), ControlInput.X * ARaftRudder::MaxSteerAngle, DeltaSeconds, SteerSpeed));
	}
	else if (ControlInput.X != 0.0 && !Raft->FindModule<ARaftRudder>())
	{
		Notify(TEXT("Dümen yok, yön veremezsin"));
	}
	if (ARaftMotor* Motor = Raft->FindModule<ARaftMotor>())
	{
		// İleri ile geri arasında kol boşta durur, yoksa salı tam durdurmak zor olur.
		const float Old = Motor->GetThrottle();
		const float New = Old + ControlInput.Y * DeltaSeconds / ThrottleTime;
		bThrottleInNeutral = ControlInput.Y != 0.0 && (bThrottleInNeutral || Old * New < 0.f);
		Motor->SetThrottle(bThrottleInNeutral ? 0.f : New);
	}
	else if (ControlInput.Y != 0.0)
	{
		Notify(TEXT("Motor yok, gaz veremezsin"));
	}
	ControlInput = FVector2D::ZeroVector;
}

void ARaftCharacter::PlaceOnRaft()
{
	LeaveControls();
	GetCharacterMovement()->StopMovementImmediately();
	SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr)); // Yoksa salın ışınlandığı mesafe bir sonraki karede karaktere de uygulanır.
	SetActorLocation(Raft->GetDeckLocation() + FVector(0.f, 0.f, CapsuleHalfHeight + 5.f), false, nullptr, ETeleportType::TeleportPhysics);

	// Kamera salın önüne bakarak başlar, yarım kalan savrulma taşınmaz.
	TurnSwing = 0.f;
	ViewRoll = 0.f;
	if (AController* ViewController = GetController())
	{
		ViewController->SetControlRotation(FRotator(ViewController->GetControlRotation().Pitch, Raft->GetActorRotation().Yaw, 0.f));
	}
}

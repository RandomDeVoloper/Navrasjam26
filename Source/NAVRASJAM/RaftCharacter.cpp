#include "RaftCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "FloatingDock.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "OceanDriftPlank.h"
#include "RaftAnimInstance.h"
#include "RaftArmsComponent.h"
#include "RaftCheckpoint.h"
#include "RaftDashHUD.h"
#include "RaftHUD.h"
#include "RaftHarpoon.h"
#include "RaftModules.h"
#include "RaftSettings.h"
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

	// Dümendeyken bakış salın burnundan iki yana en çok bu kadar ayrılır (derece).
	constexpr float HelmLookLimit = 110.f;

	// Alma ve koyma hareketlerine giriş ve çıkış yumuşatması (sn).
	constexpr float MotionBlendIn = 0.12f;
	constexpr float MotionBlendOut = 0.2f;

	// Alma hareketi bu uzunlukta bir adımla başlar; daha uzaktaysa önce yürünür (cm).
	constexpr double MotionStep = 32.0;
	constexpr double MaxStep = 45.0;
	constexpr double SpotRadius = 4.0;

	// Ayaklar iskelenin üstünden bu kadar aşağıdaysa oyuncu içine gömülmüştür (cm).
	constexpr double DockSink = 25.0;

	// Durulan yerin çevresinde bu kadar basacak yer olmalı (cm).
	constexpr double FootRoom = 28.0;

	// Yerine yürürken engele takılırsa bu kadar sonra olduğu yerden uzanır (sn).
	constexpr float MaxWalkTime = 2.f;

	// Dönme hızı (derece/sn). Modülün başına geçerken daha ağır döner.
	constexpr double FreeTurnRate = 600.0;
	constexpr double HandlingTurnRate = 300.0;

	// Elinde modülle yerine yan adımla geçer; modül savrulmasın diye gittiği yöne değil, duracağı yöne ağır ağır döner.
	constexpr double CarryPace = 0.65;
	constexpr double CarryTurnRate = 170.0;
	constexpr double CarryTurnAcceleration = 700.0;
	constexpr double CarryTurnEase = 5.0;
	constexpr double SpotAngle = 8.0;

	// Modülün öbür yanına geçerken çevresinde çizilen yay (cm, derece).
	constexpr double DetourNear = 75.0;
	constexpr double DetourFar = 105.0;
	constexpr double DetourStep = 40.0;

	// Kumandanın başına kayma ve elleri kumandaya koyma süreleri (sn), kumanda dönünce gövdenin yatması (derece).
	constexpr float ControlSlide = 0.3f;
	constexpr float ControlBlend = 0.25f;
	constexpr float HoldBlend = 0.2f;
	constexpr float ControlLean = 7.f;

	// Birinci şahısta gözün ve bakışın yerine gitme hızı (1/sn), kolların görüşe girip çıkma süresi (sn).
	constexpr float EyeRate = 9.f;
	constexpr float LookRate = 6.f;
	constexpr float HoldViewTime = 0.4f;

	// Ellerin işi bitince bakış bu kadar daha orada kalır; gaz kolunu tutarken bu kadar ona bakılır (sn).
	constexpr float LookAfter = 0.15f;
	constexpr float TillerLook = 1.1f;
	constexpr double MinLookPitch = -65.0;

	// Ayakta boş dururken baş kemiğinin karakter uzayındaki yeri.
	const FVector HeadRest(8.0, 1.4, 60.8);

	// Bıraktıktan sonra ellerin modülden ayrılma süresi (sn).
	constexpr float LetGoTime = 0.2f;

	// Modülün bir hareketin verilen anındaki yeri, mesh uzayında.
	FTransform GetModuleInMotion(const UAnimSequence& Motion, double Time)
	{
		const FReferenceSkeleton& Bones = Motion.GetSkeleton()->GetReferenceSkeleton();
		FTransform Result;
		for (int32 Bone = Bones.FindBoneIndex(FRaftHandOver::ModuleBone); Bone != INDEX_NONE; Bone = Bones.GetParentIndex(Bone))
		{
			FTransform Local;
			Motion.GetBoneTransform(Local, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(Time), /*bUseRawData=*/false);
			Result *= Local;
		}
		return Result;
	}

	double GetYaw(const FQuat& Rotation)
	{
		FQuat Swing, Twist;
		Rotation.ToSwingTwist(FVector::UpVector, Swing, Twist);
		return FMath::RadiansToDegrees(Twist.GetTwistAngle(FVector::UpVector));
	}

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
	Movement->RotationRate = FRotator(0.0, FreeTurnRate, 0.0);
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
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; // Eldeki modül kemiğe bağlı, gövde gizliyken de yürümeli.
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

	Arms = CreateDefaultSubobject<URaftArmsComponent>(TEXT("Arms"));
	Arms->SetupAttachment(Body);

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

	Arms->CopyMesh(*GetMesh());
	GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ARaftCharacter::UpdateArms));

	Harpoon = GetWorld()->SpawnActor<ARaftHarpoon>();
	Harpoon->SetHolder(*this);

	ViewAlpha = bFirstPerson ? 1.f : 0.f;
	ApplyMovementMode();
	UpdateView(0.f);
}

void ARaftCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();

	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (PlayerController && !PlayerController->GetHUD<ARaftDashHUD>())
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
	PlayerInputComponent->BindKey(TurnRightKey, IE_Pressed, this, &ARaftCharacter::TurnMountRight);
	PlayerInputComponent->BindKey(TurnLeftKey, IE_Pressed, this, &ARaftCharacter::TurnMountLeft);
	PlayerInputComponent->BindKey(BrakeKey, IE_Pressed, this, &ARaftCharacter::ToggleBrake);
	PlayerInputComponent->BindKey(PullKey, IE_Pressed, this, &ARaftCharacter::PressPull);
	PlayerInputComponent->BindKey(PullKey, IE_Released, this, &ARaftCharacter::ReleasePull);
	PlayerInputComponent->BindKey(CatchKey, IE_Pressed, this, &ARaftCharacter::PressCatch);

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
	if (IsHandling())
	{
		return;
	}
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
	const FVector2D Axis = Value.Get<FVector2D>() * URaftSettings::Get().LookSpeed;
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
	// Üçüncü şahıs: gittiği yöne döner. Birinci şahıs: baktığı yöne döner. Elleri işteyken bakış gövdeyi çevirmez;
	// modülü yerine götürürken de yan adımla gider. Kumandada yürümez ama ayar açık kalır: hareket bileşeni gövdeyi
	// ve kamerayı ancak o zaman salla birlikte döndürür, yoksa sal döndükçe gövde geride kalır ve kollar bükülür.
	const bool bFree = !IsHandling() && !IsAtControls();
	const bool bRoping = Harpoon && Harpoon->IsRoping();
	GetCharacterMovement()->bOrientRotationToMovement = bFree ? !bFirstPerson && !bRoping : IsAtControls() || !(Handling == EHandling::Put && HandlingTime < 0.f);
	GetCharacterMovement()->bUseControllerDesiredRotation = bFree && bFirstPerson;
	GetCharacterMovement()->RotationRate.Yaw = IsHandling() ? HandlingTurnRate : FreeTurnRate;
	GetCharacterMovement()->bCanWalkOffLedges = !IsHandling(); // Yürüyen oyuncu değil; modülün başına geçerken suya basmasın.
}

void ARaftCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateView(DeltaSeconds);
	UpdateTurnView(DeltaSeconds);
	DriveRaft(DeltaSeconds);
	UpdateControls(DeltaSeconds);
	UpdateHandling(DeltaSeconds);
	UpdateEye(DeltaSeconds);
	FaceRope(DeltaSeconds);

	if (TurnedSocket.IsValid() && !IsHandling() && (Carried != TurnedModule || FindMountSocket() != TurnedSocket.Get()))
	{
		TurnedSocket.Reset();
	}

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

	KeepOnDock();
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
	CameraBoom->SetRelativeLocation(FVector(0.0, 0.0, EyeHeight) + EyeShift * Blend);
	AimView = FMath::FInterpConstantTo(AimView, CanUseHarpoon() ? 1.f : 0.f, DeltaSeconds, 1.f / HoldViewTime);
	CameraBoom->SocketOffset = (CarryViewOffset * FMath::SmoothStep(0.f, 1.f, HoldView) + AimViewOffset * FMath::SmoothStep(0.f, 1.f, AimView)) * (1.f - Blend);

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
	const bool bAtHelm = bDriving && Controls->IsA<ARaftRudder>();
	const double FrontYaw = Raft->GetActorRotation().Yaw + (bAtHelm ? Raft->GetHelmYaw() : 0.0);
	const float TurnRate = FMath::RadiansToDegrees(Raft->GetBody()->GetPhysicsAngularVelocityInRadians().Z);
	const bool bSway = URaftSettings::Get().bCameraSway;
	const float SwingTarget = bDriving && bSway ? FMath::Clamp(-TurnRate * TurnLag, -MaxTurnSwing, MaxTurnSwing) : 0.f;
	const float LastSwing = TurnSwing;
	TurnSwing = FMath::Lerp(TurnSwing, SwingTarget, 1.f - FMath::Exp(-SwingRate * DeltaSeconds));

	FRotator View = ViewController->GetControlRotation();
	View.Yaw += TurnSwing - LastSwing;
	if (bAtHelm)
	{
		// Sınır dümene geçerken yavaşça daralır, arkasına bakarken geçen oyuncunun görüşü sıçramaz.
		const float Limit = FMath::Lerp(180.f, HelmLookLimit, FMath::SmoothStep(0.f, ControlSlide, ControlTime));
		const float Off = FRotator::NormalizeAxis(View.Yaw - TurnSwing - FrontYaw);
		View.Yaw += FMath::Clamp(Off, -Limit, Limit) - Off;
	}
	// Bakış öne ancak sal da o yana gidiyorsa çekilir; yan giderken oyuncu gittiği yöne bakabilsin.
	if (bDriving && (bAtHelm ? Raft->GetStickYaw() : Raft->GetHeadingYaw()) == 0.0 && GetWorld()->GetTimeSeconds() - LastLookTime > RecenterDelay)
	{
		const float Off = FRotator::NormalizeAxis(View.Yaw - TurnSwing - FrontYaw);
		View.Yaw -= Off * (1.f - FMath::Exp(-RecenterRate * DeltaSeconds));
		if (bFirstPerson)
		{
			View.Pitch -= (FRotator::NormalizeAxis(View.Pitch) - HelmViewPitch) * (1.0 - FMath::Exp(-RecenterRate * DeltaSeconds));
		}
	}
	ViewController->SetControlRotation(View);

	// Ufuk dümenle aynı anda yatar: sal daha dönmeye başlamadan tuşun karşılığı görünür.
	const ARaftRudder* Rudder = Cast<ARaftRudder>(Controls.Get());
	const float RollTarget = Rudder && bSway ? SteerRoll * Rudder->GetSteerAngle() / ARaftRudder::MaxSteerAngle : 0.f;
	ViewRoll = FMath::Lerp(ViewRoll, RollTarget, 1.f - FMath::Exp(-RollRate * DeltaSeconds));
	FollowCamera->SetRelativeRotation(FRotator(0.f, 0.f, ViewRoll));
}

bool ARaftCharacter::CanJumpInternal_Implementation() const
{
	return !IsAtControls() && !IsHandling() && Super::CanJumpInternal_Implementation();
}

ARaftSocket* ARaftCharacter::FindSocketInReach() const
{
	const auto GetPoint = [](const ARaftSocket& Socket) { return Socket.GetActorLocation(); };
	if (const ARaftModule* Module = Carried.Get())
	{
		// Eldeki modülün uyduğu boş yuva, daha yakındaki uymayan yuvadan önce gelir.
		if (ARaftSocket* Fitting = FindNearest<ARaftSocket>(*this, InteractReach, [Module](const ARaftSocket& Socket) { return !Socket.GetModule() && Socket.Accepts(Module); }, GetPoint))
		{
			return Fitting;
		}
	}
	return FindNearest<ARaftSocket>(*this, InteractReach, [](const ARaftSocket&) { return true; }, GetPoint);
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
	if (IsHandling()) { return Info; }
	const auto Add = [&Info](const FKey& InKey, const FString& Action)
	{
		Info.Entries.Add({ InKey.GetDisplayName().ToString(), Action });
	};

	if (IsAtControls())
	{
		if (Controls->IsA<ARaftRudder>())
		{
			Info.Entries.Add({ Raft.IsValid() ? Raft->GetSteerKeys() : FString(TEXT("A/D")), TEXT("Dümen") });
		}
		if (Raft.IsValid() && Raft->FindModule<ARaftMotor>())
		{
			Info.Entries.Add({ Raft->GetThrottleKeys(), TEXT("İleri / geri") });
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
			if (Socket->GetRaft() && Socket->GetRaft()->GetMountSides(Socket->GetRest(), *Carried).Num() > 1)
			{
				Info.Entries.Add({ TEXT("Tekerlek"), TEXT("Yönünü çevir") });
			}
			Add(InstallKey, !Socket->LocksModule() ? GetMountText(*Socket) : PendingGive == Socket ? TEXT("Onayla") : Name + TEXT(" ver"));
			if (Socket->LocksModule())
			{
				const FString Ability = Carried->GetAbilityName();
				Info.Result = Ability.IsEmpty()
					? FString(TEXT("Bölüm bitene kadar kapıda kalır, sonra sala geri döner."))
					: FString::Printf(TEXT("Verirsen salın %s bölüm bitene kadar devre dışı kalır; sonra geri döner."), *Ability);
				Info.bWarning = PendingGive == Socket;
			}
		}

        FTransform Place;
		USceneComponent* Ground = nullptr;
		if (FindDropPlace(Place, Ground))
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
		Info.Entries = GetHarpoonHints();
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
	const auto Key = [](const FKey& InKey, const FString& Action)
	{
		return InKey.GetDisplayName().ToString() + TEXT("  ") + Action + TEXT("      ");
	};

	if (IsHandling())
	{
		return FString();
	}

	if (IsAtControls())
	{
		FString Prompt = Controls->IsA<ARaftRudder>() && Raft.IsValid() ? Raft->GetSteerKeys() + TEXT("  Dümen      ") : FString();
		if (Raft->FindModule<ARaftMotor>())
		{
			Prompt += Raft->GetThrottleKeys() + TEXT("  İleri / geri      ");
		}
		if (const ARaftBrake* Brake = Raft->FindModule<ARaftBrake>())
		{
			Prompt += Key(BrakeKey, Brake->GetPrompt());
		}
		return (Prompt + Key(InteractKey, TEXT("Bırak"))).TrimEnd();
	}

	if (Carried.IsValid())
	{
		const FString Name = Carried->GetModuleName();
		FString Prompt;
		const ARaftSocket* Socket = FindSocketInReach();
		if (Socket && !Socket->GetModule())
		{
			const FString Action = !Socket->LocksModule() ? GetMountText(*Socket) : PendingGive == Socket ? FString(TEXT("Onayla")) : Name + TEXT(" ver");
			Prompt = Socket->Accepts(Carried.Get()) ? Key(InstallKey, Action) : Name + TEXT(" bu yuvaya uymaz      ");
			if (Socket->GetRaft() && Socket->GetRaft()->GetMountSides(Socket->GetRest(), *Carried).Num() > 1)
			{
				Prompt += TEXT("Tekerlek  Yönünü çevir      ");
			}
		}
		FTransform Place;
		USceneComponent* Ground = nullptr;
		return (Prompt + (FindDropPlace(Place, Ground) ? Key(RemoveKey, Name + TEXT(" bırak")) : FString())).TrimEnd();
	}

	const ARaftModule* Module = FindModuleInReach();
	if (!Module)
	{
		FString Hints;
		for (const FRaftPromptEntry& Hint : GetHarpoonHints())
		{
			Hints += Hint.Key + TEXT("  ") + Hint.Action + TEXT("      ");
		}
		return Hints.TrimEnd();
	}
	if (!Module->IsInstalled())
	{
		return Key(RemoveKey, Module->GetModuleName() + TEXT(" al")).TrimEnd();
	}
	const FString Use = Module->GetPrompt();
	return ((Use.IsEmpty() ? FString() : Key(InteractKey, Use)) + Key(RemoveKey, Module->GetModuleName() + TEXT(" sök"))).TrimEnd();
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

	ARaftModule* Module = Carried.IsValid() || IsHandling() ? nullptr : FindModuleInReach();
	if (Module && Module->IsInstalled())
	{
		Module->Interact(*this);
	}
}

void ARaftCharacter::RemoveModule()
{
	if (IsHandling())
	{
		return;
	}
	if (Carried.IsValid())
	{
		FTransform Place;
		USceneComponent* Ground = nullptr;
		if (FindDropPlace(Place, Ground))
		{
			StartHandling(EHandling::Put, *Carried, Ground, Place, /*bAtSocket=*/false);
		}
		return;
	}

	if (ARaftModule* Module = FindModuleInReach())
	{
		StartHandling(EHandling::Take, *Module, Module->GetRootComponent()->GetAttachParent(), Module->GetActorTransform(), Module->IsInstalled());
	}
}

void ARaftCharacter::PickUp(ARaftModule& Module)
{
	LeaveControls();
	Carried = &Module;
	Module.SetActorEnableCollision(false);
	Module.AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, FRaftHandOver::ModuleBone);
}

void ARaftCharacter::StartHandling(EHandling Kind, ARaftModule& Module, USceneComponent* Parent, const FTransform& Place, bool bAtSocket)
{
	LeaveControls();
	CancelHandling();
	Handling = Kind;
	Handled = &Module;
	HandledParent = Parent;
	PlaceInParent = Parent ? Place.GetRelativeTransform(Parent->GetComponentTransform()) : Place;
	bHandlingAtSocket = bAtSocket;
	HandlingTime = -1.f;
	WalkTime = 0.f;
	CarryTurnSpeed = 0.f;
	PendingGive.Reset();

	HandledTurn = 0.0;
	const UAnimSequence* Motion = GetMotion();
	MotionPlace = Motion ? GetModuleInMotion(*Motion, GetContactTime()) * GetMesh()->GetRelativeTransform() : FTransform::Identity;
	ChooseSide();
	if (bAtSocket && Parent)
	{
		PassThrough(Parent->GetOwner());
	}
}

void ARaftCharacter::UpdateHandling(float DeltaSeconds)
{
	ApplyMovementMode();
	if (!IsHandling())
	{
		UpdatePassables();
		return;
	}

	ARaftModule* Module = Handled.Get();
	if (!Module)
	{
		CancelHandling();
		return;
	}
	const auto Touch = [this, Module]()
	{
		if (Handling == EHandling::Use)
		{
			CastChecked<ARaftBrake>(Module)->Toggle();
			return true;
		}
		if (Handling == EHandling::Take)
		{
			Grab(*Module);
			return true;
		}
		return Release(*Module);
	};
	const bool bPut = Handling == EHandling::Put;
	const float ContactTime = GetContactTime();

	if (HandlingTime < 0.f)
	{
		if (!WalkToSpot(DeltaSeconds))
		{
			return;
		}

		UAnimSequence* Motion = GetMotion();
		UAnimInstance* Anim = GetMesh()->GetAnimInstance();
		if (!Motion || !Anim || !Anim->PlaySlotAnimationAsDynamicMontage(Motion, TEXT("DefaultSlot"), MotionBlendIn, MotionBlendOut))
		{
			Touch();
			CancelHandling();
			return;
		}

		PassThrough(Module);
		GetCharacterMovement()->StopMovementImmediately();

		double Yaw = 0.0;
		const FVector Spot = GetStandSpot(HandledTurn, Yaw);
		StepLeft = FVector(Spot.X - GetActorLocation().X, Spot.Y - GetActorLocation().Y, 0.0).GetClampedToMaxSize(MaxStep);
		TurnLeft = FRotator::NormalizeAxis(Yaw - GetActorRotation().Yaw);
		StepDone = 0.0;

		const double Off = FMath::RadiansToDegrees((MotionPlace * FTransform(FRotator(0.0, Yaw, 0.0))).GetRotation().AngularDistance(GetPlace().GetRotation()));
		HandOverLength = FMath::Min(HandOverTime * (1.0 + Off / 180.0), (bPut ? ContactTime - MotionBlendIn : Motion->GetPlayLength() - MotionBlendOut - ContactTime));
		HandlingTime = 0.f;
		HandlingEnd = Motion->GetPlayLength() - MotionBlendOut;
	}

	const float LastTime = HandlingTime;
	HandlingTime += DeltaSeconds;

	const double Step = FMath::SmoothStep(0.0, ContactTime * 0.92, static_cast<double>(HandlingTime));
	AddActorWorldOffset(StepLeft * (Step - StepDone), /*bSweep=*/true);
	AddActorWorldRotation(FRotator(0.0, TurnLeft * (Step - StepDone), 0.0));
	StepDone = Step;

	if (LastTime < ContactTime && HandlingTime >= ContactTime)
	{
		if (!Touch())
		{
			CancelHandling();
			return;
		}
	}
	if (HandlingTime >= HandlingEnd)
	{
		Handling = EHandling::None;
		Handled.Reset();
	}
}

void ARaftCharacter::PassThrough(AActor* Actor)
{
	Passables.AddUnique(Actor);
	MoveIgnoreActorAdd(Actor);
}

void ARaftCharacter::UpdatePassables()
{
	const FCollisionShape Capsule = GetCapsuleComponent()->GetCollisionShape();
	for (int32 Index = Passables.Num() - 1; Index >= 0; --Index)
	{
		AActor* Actor = Passables[Index].Get();
		TInlineComponentArray<UPrimitiveComponent*> Parts(Actor);
		if (Actor && (Actor == Carried.Get() || Parts.ContainsByPredicate([this, &Capsule](const UPrimitiveComponent* Part)
			{ return Part->IsQueryCollisionEnabled() && Part->OverlapComponent(GetActorLocation(), GetActorQuat(), Capsule); })))
		{
			continue;
		}
		if (Actor)
		{
			MoveIgnoreActorRemove(Actor);
		}
		Passables.RemoveAtSwap(Index);
	}
}

void ARaftCharacter::CancelHandling()
{
	if (IsHandling() && HandlingTime >= 0.f)
	{
		if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
		{
			Anim->StopSlotAnimation(MotionBlendOut, TEXT("DefaultSlot"));
		}
	}
	Handling = EHandling::None;
	Handled.Reset();
}

void ARaftCharacter::Grab(ARaftModule& Module)
{
	if (ARaftSocket* Socket = Cast<ARaftSocket>(Module.GetAttachParentActor()))
	{
		Socket->RemoveModule();
	}
	PickUp(Module);
}

bool ARaftCharacter::Release(ARaftModule& Module)
{
	USceneComponent* Parent = HandledParent.Get();
	if (bHandlingAtSocket)
	{
		ARaftSocket* Socket = Parent ? Cast<ARaftSocket>(Parent->GetOwner()) : nullptr;
		if (!Socket || !Socket->InstallModule(&Module))
		{
			return false;
		}
		const AOceanDriftPlank* Under = Socket->GetRaft();
		const bool bMotor = Module.IsA<ARaftMotor>();
		if (Under && (bMotor || (Module.IsA<ARaftRudder>() && Under->FindModule<ARaftMotor>())))
		{
			// Yuva daha dönüyor olabilir; tuşlar varacağı yöne göre söylenir.
			const double Yaw = Socket->GetPose().Rotator().Yaw;
			const FString Keys = AOceanDriftPlank::GetThrottleKeysAt(bMotor ? Yaw - Under->GetHelmYaw() : Under->GetHeadingYaw() - Yaw);
			Notify(FString::Printf(TEXT("%s takıldı: %s ileri, %s geri"), *Module.GetModuleName(), *Keys.Left(1), *Keys.Right(1)));
		}
	}
	else
	{
		if (!Parent)
		{
			return false;
		}
		const FTransform Place = GetPlace();
		Module.AttachToActor(Parent->GetOwner(), FAttachmentTransformRules::KeepWorldTransform);
		Module.SetActorLocationAndRotation(Place.GetLocation(), Place.GetRotation());
		Module.SetActorEnableCollision(true);
	}
	Carried.Reset();
	return true;
}

void ARaftCharacter::ChooseSide()
{
	const FRaftLift& Lift = GetLift();
	const FVector Here = GetActorLocation();
	double Best = TNumericLimits<double>::Max();
	const auto Try = [this, &Here, &Best](double Turn)
	{
		double Yaw = 0.0;
		const FVector Spot = GetStandSpot(Turn, Yaw);
		const double Distance = FVector::Dist2D(Spot, Here);
		if (Distance < Best && IsSolidGround(Spot))
		{
			Best = Distance;
			HandledTurn = Turn;
		}
	};
	for (const float Turn : Lift.Turns)
	{
		Try(Turn);
	}
	// Dar iskelede modülün asıl yanı suya denk gelebilir: oyuncu düşmesin diye basılacak en yakın yan seçilir.
	if (Best == TNumericLimits<double>::Max() && !Lift.Turns.IsEmpty())
	{
		for (double Turn = 0.0; Turn < 360.0; Turn += 30.0)
		{
			Try(Turn);
		}
	}

	// Her yandan tutulan ya da uygun yanı boş olmayan modül: olduğumuz yandan.
	if (Best == TNumericLimits<double>::Max())
	{
		double Yaw = 0.0;
		GetStandSpot(0.0, Yaw);
		const FVector To = GetPlace().TransformPosition(Lift.GripPoint) - Here;
		const double Ahead = MotionPlace.TransformPosition(Lift.GripPoint).ToOrientationRotator().Yaw;
		HandledTurn = To.SizeSquared2D() > 1.0 ? FRotator::NormalizeAxis(To.ToOrientationRotator().Yaw - Ahead - Yaw) : 0.0;
	}
}

bool ARaftCharacter::IsSolidGround(const FVector& Spot) const
{
	FCollisionQueryParams Params(NAME_None, /*bTraceComplex=*/false, this);
	Params.AddIgnoredActor(Handled.Get());
	for (const FVector& Side : { FVector::ZeroVector, FVector::ForwardVector, FVector::BackwardVector, FVector::RightVector, FVector::LeftVector })
	{
		const FVector Start = Spot + Side * FootRoom;
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByChannel(Floor, Start, Start - FVector(0.0, 0.0, CapsuleHalfHeight + 40.0), ECC_Pawn, Params)
			|| !Floor.GetActor() || Floor.GetActor()->IsA<ARaftModule>())
		{
			return false;
		}
	}
	return true;
}

FVector ARaftCharacter::GetStandSpot(double Turn, double& OutYaw) const
{
	const FTransform Place = GetPlace();
	const FVector& Grip = GetLift().GripPoint;
	OutYaw = GetYaw(Place.GetRotation() * FQuat(FVector::UpVector, FMath::DegreesToRadians(Turn)) * MotionPlace.GetRotation().Inverse());
	const FVector Spot = Place.TransformPosition(Grip) - FRotator(0.0, OutYaw, 0.0).RotateVector(MotionPlace.TransformPosition(Grip));
	return FVector(Spot.X, Spot.Y, GetActorLocation().Z);
}

bool ARaftCharacter::WalkToSpot(float DeltaSeconds)
{
	double Yaw = 0.0;
	const FVector Here = GetActorLocation();
	const FVector Spot = GetStandSpot(HandledTurn, Yaw);
	const double Left = FVector::Dist2D(Spot, Here);
	const bool bCarrying = Handling == EHandling::Put;
	const double Turn = bCarrying ? FRotator::NormalizeAxis(Yaw - GetActorRotation().Yaw) : 0.0;
	WalkTime += DeltaSeconds;
	if (WalkTime > MaxWalkTime || (Left <= (bCarrying ? SpotRadius : MotionStep) && FMath::Abs(Turn) <= SpotAngle))
	{
		return true;
	}
	if (bCarrying)
	{
		CarryTurnSpeed = FMath::FInterpConstantTo(CarryTurnSpeed, FMath::Clamp(Turn * CarryTurnEase, -CarryTurnRate, CarryTurnRate), DeltaSeconds, CarryTurnAcceleration);
		AddActorWorldRotation(FRotator(0.0, CarryTurnSpeed * DeltaSeconds, 0.0));
		if (Left <= SpotRadius)
		{
			return false;
		}
	}

	// Durulacak yer modülün öbür yanındaysa içinden değil çevresinden dolaş.
	const FVector Center = GetPlace().TransformPosition(GetLift().GripPoint);
	const FVector From = (Here - Center) * FVector(1.0, 1.0, 0.0);
	const double Around = FRotator::NormalizeAxis((Spot - Center).ToOrientationRotator().Yaw - From.ToOrientationRotator().Yaw);
	FVector Goal = Spot;
	if (FMath::Abs(Around) > DetourStep)
	{
		Goal = Center + FRotator(0.0, FMath::Sign(Around) * DetourStep, 0.0).RotateVector(From.GetSafeNormal2D()) * FMath::Clamp(From.Size2D(), DetourNear, DetourFar);
	}
	AddMovementInput((Goal - Here).GetSafeNormal2D(), FMath::Clamp(Left * 8.0 / GetCharacterMovement()->MaxWalkSpeed, 0.2, bCarrying ? CarryPace : 1.0));
	return false;
}

const FRaftLift& ARaftCharacter::GetLift() const
{
	const FRaftGrip& Grip = Handled->GetGrip();
	return Handling == EHandling::Use ? Grip.Use : bHandlingAtSocket ? Grip.Socket : Grip.Ground;
}

UAnimSequence* ARaftCharacter::GetMotion() const
{
	const FRaftLift& Lift = GetLift();
	if (Handling == EHandling::Use)
	{
		// Kolun öbür yanında durunca salın gerisi karakterin önüdür: çekmek itmeye döner.
		const ARaftBrake* Brake = Cast<ARaftBrake>(Handled.Get());
		const bool bBack = Brake && !Brake->IsPulled();
		return bBack == (FMath::Abs(HandledTurn) < 90.0) ? Lift.Take : Lift.Put;
	}
	return Handling == EHandling::Take ? Lift.Take : Lift.Put;
}

float ARaftCharacter::GetContactTime() const
{
	return Handling == EHandling::Put ? GetLift().ReleaseTime : GetLift().GrabTime;
}

FTransform ARaftCharacter::GetPlace() const
{
	const USceneComponent* Parent = HandledParent.Get();
	const FTransform Place = Parent ? PlaceInParent * Parent->GetComponentTransform() : PlaceInParent;
	return FTransform(Place.GetRotation(), Place.GetLocation());
}

FRaftHandOver ARaftCharacter::GetHandOver() const
{
	FRaftHandOver Result;
	const bool bMoving = IsHandling() && HandlingTime >= 0.f && Handled.IsValid();
	const ARaftModule* Module = bMoving ? Handled.Get() : Carried.Get();
	const FTransform& Body = GetMesh()->GetComponentTransform();
	if (!Module)
	{
		if (const ARaftModule* Used = Held.Get())
		{
			const ARaftRudder* Rudder = Cast<ARaftRudder>(Used);
			Result.HoldAlpha = FMath::SmoothStep(0.f, 1.f, HoldAlpha);
			Result.Lean = Rudder ? ControlLean * Rudder->GetSteerAngle() / ARaftRudder::MaxSteerAngle : 0.f;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				Result.Handles[Side] = Used->GetHandle(/*bLeft=*/Side == 0);
				Result.Handles[Side].Place = Result.Handles[Side].Place.GetRelativeTransform(Body);
			}
		}
		else if (Harpoon && Harpoon->IsRoping())
		{
			Result.bRope = true;
			Harpoon->GetHands(Result.RopeHands[0], Result.RopeHands[1]);
			for (FVector& Hand : Result.RopeHands)
			{
				Hand = Body.InverseTransformPosition(Hand);
			}
		}
		return Result;
	}
	Result.bActive = true;
	Result.InHand = Module->GetGrip().InHand;
	if (bMoving)
	{
		const FRaftLift& Lift = GetLift();
		Result.Place = GetPlace().GetRelativeTransform(Body);
		Result.Turn = FMath::DegreesToRadians(HandledTurn);
		Result.bFromMotion = HandlingTime >= MotionBlendIn;
		if (Handling == EHandling::Take)
		{
			Result.PlaceAlpha = 1.f - FMath::SmoothStep(0.f, HandOverLength, HandlingTime - Lift.GrabTime);
			Result.Reach = FMath::SmoothStep(Lift.GrabTime * 0.4f, Lift.GrabTime * 0.95f, HandlingTime);
		}
		else if (Handling == EHandling::Use)
		{
			// Modül yerinde durur; el kolu bırakınca ayrılır.
			const ARaftBrake* Brake = Cast<ARaftBrake>(Module);
			const float LetGo = HandlingTime - Lift.GrabTime - (Brake ? Brake->GetLeverTime() : 0.f);
			Result.PlaceAlpha = 1.f;
			Result.Reach = FMath::SmoothStep(Lift.GrabTime * 0.4f, Lift.GrabTime * 0.95f, HandlingTime) * (1.f - FMath::SmoothStep(0.f, LetGoTime, LetGo));
		}
		else
		{
			Result.PlaceAlpha = FMath::SmoothStep(-HandOverLength, 0.f, HandlingTime - Lift.ReleaseTime);
			Result.Reach = 1.f - FMath::SmoothStep(0.f, LetGoTime, HandlingTime - Lift.ReleaseTime);
		}
	}
	return Result;
}

void ARaftCharacter::ReleaseCarried()
{
	LeaveControls();
	CancelHandling();
	Carried.Reset();
	PendingGive.Reset();
}

bool ARaftCharacter::FindDropPlace(FTransform& Place, USceneComponent*& Ground) const
{
	const ARaftModule& Module = *Carried;
	const FRaftLift& Lift = Module.GetGrip().Ground;
	if (!Lift.Put)
	{
		return false;
	}
	const FTransform InMotion = GetModuleInMotion(*Lift.Put, Lift.ReleaseTime) * GetMesh()->GetComponentTransform();
	const FBox Bounds = Module.CalculateComponentsBoundingBoxInLocalSpace(/*bNonColliding=*/true);

	FVector Start = InMotion.TransformPosition(Bounds.GetCenter());
	Start.Z = GetActorLocation().Z;
	FCollisionQueryParams Params(NAME_None, /*bTraceComplex=*/false, this);
	Params.AddIgnoredActor(&Module);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, Start - FVector(0.0, 0.0, CapsuleHalfHeight * 2.0), ECC_Pawn, Params)
		|| !Hit.GetActor() || Hit.GetActor()->IsA<ARaftModule>() || Hit.GetActor()->IsA<ARaftSocket>())
	{
		return false;
	}
	Ground = Hit.GetActor()->GetRootComponent();

	// Hareketteki duruşuna en yakın biçimde zemine yatır, tutulan yer aynı kalsın; sonra altı değene kadar indir.
	const FVector Up = Module.GetRestUp();
	const FQuat Rotation = FQuat::FindBetweenNormals(InMotion.GetRotation().RotateVector(Up), Hit.ImpactNormal) * InMotion.GetRotation();
	FVector Location = InMotion.TransformPosition(Lift.GripPoint) - Rotation.RotateVector(Lift.GripPoint);
	const double Lowest = (Bounds.GetCenter() | Up) - (Bounds.GetExtent() | Up.GetAbs());
	const double Bottom = FMath::Max(Lowest, Up.Z > 0.5 ? -ARaftSocket::Height : Lowest); // Dik duran, yuvadaki gibi tablasına oturur; sarkan hortumu saymaz.
	Location += Hit.ImpactNormal * (((Hit.ImpactPoint - Location) | Hit.ImpactNormal) - Bottom);
	Place = FTransform(Rotation, Location);
	return true;
}

void ARaftCharacter::InstallModule()
{
	ARaftSocket* Socket = FindSocketInReach();
	if (!Carried.IsValid() || !Socket || IsHandling())
	{
		return;
	}

	if (Socket->GetModule() || !Socket->Accepts(Carried.Get()))
	{
		return;
	}

	// Modülü vermek ilk basışta yalnızca uyarı gösterir, ikincisinde gerçekleşir.
	if (Socket->LocksModule() && PendingGive != Socket)
	{
		PendingGive = Socket;
		return;
	}
	Socket->Prepare(*Carried, GetMountToward(*Socket));
	StartHandling(EHandling::Put, *Carried, Socket->GetRootComponent(), FTransform(FVector(0.0, 0.0, ARaftSocket::Height)) * Socket->GetActorTransform(), /*bAtSocket=*/true);
}

ARaftSocket* ARaftCharacter::FindMountSocket() const
{
	ARaftSocket* Socket = Carried.IsValid() ? FindSocketInReach() : nullptr;
	return Socket && Socket->GetRaft() && !Socket->GetModule() && Socket->Accepts(Carried.Get()) ? Socket : nullptr;
}

FVector ARaftCharacter::GetMountToward(const ARaftSocket& Socket) const
{
	if (TurnedSocket == &Socket && TurnedModule == Carried)
	{
		return TurnedToward;
	}
	if (!Carried->IsA<ARaftMotor>() || !Raft.IsValid())
	{
		return Carried->GetToward();
	}
	return FRotator(0.0, GetControlRotation().Yaw - Raft->GetActorRotation().Yaw, 0.0).Vector();
}

ARaftSocket* ARaftCharacter::GetMountPreview(FTransform& Pose) const
{
	ARaftSocket* Socket = IsHandling() ? nullptr : FindMountSocket();
	if (Socket)
	{
		Pose = Socket->GetRaft()->GetSocketPose(Socket->GetRest(), *Carried, GetMountToward(*Socket));
	}
	return Socket;
}

void ARaftCharacter::TurnMount(int32 Direction)
{
	const ARaftSocket* Socket = IsHandling() ? nullptr : FindMountSocket();
	if (!Socket)
	{
		return;
	}
	const TArray<FVector> Sides = Socket->GetRaft()->GetMountSides(Socket->GetRest(), *Carried);
	if (Sides.Num() < 2)
	{
		if (Sides.Num() == 1)
		{
			Notify(Carried->GetModuleName() + TEXT(" burada yalnız bu kenara takılır, köşeyi dene"));
		}
		return;
	}
	const FVector Toward = GetMountToward(*Socket);
	int32 Current = 0;
	for (int32 Index = 1; Index < Sides.Num(); ++Index)
	{
		Current = (Toward | Sides[Index]) > (Toward | Sides[Current]) ? Index : Current;
	}
	TurnedSocket = Socket;
	TurnedModule = Carried.Get();
	TurnedToward = Sides[(Current + Direction + Sides.Num()) % Sides.Num()];
}

FString ARaftCharacter::GetMountText(const ARaftSocket& Socket) const
{
	const FString Text = Carried->GetModuleName() + TEXT(" tak");
	const AOceanDriftPlank* Under = Socket.GetRaft();
	const bool bMotor = Carried->IsA<ARaftMotor>();
	if (!Under || !(bMotor || Carried->IsA<ARaftRudder>()))
	{
		return Text;
	}
	const double Yaw = Under->GetSocketPose(Socket.GetRest(), *Carried, GetMountToward(Socket)).Rotator().Yaw;
	const bool bAcross = FMath::Abs(Yaw) > 135.0;
	const bool bSide = !bAcross && FMath::Abs(Yaw) > 45.0;
	const TCHAR* Side = bMotor
		? (bAcross ? TEXT("burun") : !bSide ? TEXT("kıç") : Yaw < 0.0 ? TEXT("sağ kenar") : TEXT("sol kenar"))
		: (bAcross ? TEXT("geriye bakar") : !bSide ? TEXT("öne bakar") : Yaw < 0.0 ? TEXT("sola bakar") : TEXT("sağa bakar"));
	if (!bMotor && !Under->FindModule<ARaftMotor>())
	{
		return FString::Printf(TEXT("%s (%s)"), *Text, Side);
	}
	const double StickYaw = bMotor ? Yaw - Under->GetHelmYaw() : Under->GetHeadingYaw() - Yaw;
	return FString::Printf(TEXT("%s (%s, %s ileri)"), *Text, Side, *AOceanDriftPlank::GetThrottleKeysAt(StickYaw).Left(1));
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
	Held = &Module;
	ControlInput = FVector2D::ZeroVector;
	ControlTime = 0.f;
	ControlStart = GetActorTransform().GetRelativeTransform(Module.GetActorTransform());
	LastLookTime = -100.0;

	GetCharacterMovement()->StopMovementImmediately();
	if (!Module.IsA<ARaftRudder>())
	{
		PassThrough(&Module); // Kola yetişmek için motorun dibine sokulur. Dümende ise sacına basar, oradan düşmemeli.
	}
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	if (Anim && Module.GetGrip().Operate)
	{
		Anim->PlaySlotAnimationAsDynamicMontage(Module.GetGrip().Operate, TEXT("DefaultSlot"), ControlBlend, ControlBlend, 1.f, /*LoopCount=*/10000);
	}
}

void ARaftCharacter::LeaveControls()
{
	if (!Controls.IsValid())
	{
		return;
	}
	Controls.Reset();
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		Anim->StopSlotAnimation(ControlBlend, TEXT("DefaultSlot"));
	}
}

void ARaftCharacter::UpdateControls(float DeltaSeconds)
{
	HoldAlpha = FMath::FInterpConstantTo(HoldAlpha, IsAtControls() && ControlTime > ControlBlend * 0.5f ? 1.f : 0.f, DeltaSeconds, 1.f / HoldBlend);
	if (!IsAtControls())
	{
		if (HoldAlpha == 0.f)
		{
			Held.Reset();
		}
		return;
	}

	const bool bArriving = ControlTime < ControlSlide;
	ControlTime += DeltaSeconds;
	if (bArriving)
	{
		const FTransform Module(Controls->GetActorQuat(), Controls->GetActorLocation());
		const double Step = FMath::SmoothStep(0.0, 1.0, static_cast<double>(ControlTime / ControlSlide));
		const FVector From = Module.TransformPosition(ControlStart.GetLocation());
		const FVector To = Controls->GetOperatorSpot() + FVector(0.0, 0.0, CapsuleHalfHeight + 3.0);
		const double FromYaw = GetYaw(ControlStart.GetRotation());
		const double Turn = FRotator::NormalizeAxis(Controls->GetOperatorYaw() - FromYaw);
		SetActorLocationAndRotation(FMath::Lerp(From, To, Step), FRotator(0.0, Module.Rotator().Yaw + FromYaw + Turn * Step, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
	}
	Controls->UpdateHands(DeltaSeconds);
}

void ARaftCharacter::PullLever(ARaftBrake& Brake)
{
	StartHandling(EHandling::Use, Brake, Brake.GetRootComponent()->GetAttachParent(), Brake.GetActorTransform(), /*bAtSocket=*/true);
}

void ARaftCharacter::UpdateEye(float DeltaSeconds)
{
	// Üçüncü şahısta baş kameranın kendisini oynatmaz.
	const bool bMoving = IsHandling() && HandlingTime >= 0.f;
	const bool bAtMotor = IsAtControls() && !Controls->IsA<ARaftRudder>();
	FVector Shift = FVector::ZeroVector;
	if (bMoving || bAtMotor)
	{
		Shift = GetActorTransform().InverseTransformPosition(GetMesh()->GetBoneLocation(TEXT("head"))) - HeadRest;
	}
	else if (IsAtControls())
	{
		Shift = HelmEyeOffset;
	}
	ShoulderShift = FMath::VInterpTo(ShoulderShift, !bMoving && !bAtMotor ? Shift : FVector::ZeroVector, DeltaSeconds, EyeRate);
	EyeShift = bFirstPerson ? FMath::VInterpTo(EyeShift, Shift, DeltaSeconds, EyeRate) : FVector::ZeroVector;

	const bool bCarrying = Carried.IsValid() && (!IsHandling() || (Handling == EHandling::Take && HandlingTime > GetContactTime() + LookAfter));
	HoldView = FMath::FInterpConstantTo(HoldView, bCarrying ? 1.f : 0.f, DeltaSeconds, 1.f / HoldViewTime);

	AController* ViewController = GetController();
	if (!bFirstPerson || !ViewController)
	{
		PitchBefore.Reset();
		return;
	}

	// Önce ellerin işine bakar, sonra bakış eski eğimine döner.
	const FRotator View = ViewController->GetControlRotation();
	const FVector Eye = CameraBoom->GetComponentLocation();
	FRotator Goal = View;
	if (IsHandling())
	{
		if (!PitchBefore)
		{
			PitchBefore = FRotator::NormalizeAxis(View.Pitch);
		}
		const float WorkEnd = GetContactTime() + LookAfter + (Handling == EHandling::Use ? CastChecked<ARaftBrake>(Handled.Get())->GetLeverTime() : 0.f);
		Goal = HandlingTime < WorkEnd ? (GetPlace().TransformPosition(GetLift().GripPoint) - Eye).Rotation() : FRotator(*PitchBefore, GetActorRotation().Yaw, 0.0);
	}
	else if (bAtMotor && ControlTime < TillerLook)
	{
		Goal = (GetMesh()->GetBoneLocation(TEXT("hand_l")) - Eye).Rotation();
		LastLookTime = GetWorld()->GetTimeSeconds() - (ControlTime + DeltaSeconds < TillerLook ? 0.0 : 100.0);
	}
	else if (PitchBefore && GetWorld()->GetTimeSeconds() - LastLookTime > 0.1 && FMath::Abs(FRotator::NormalizeAxis(View.Pitch - *PitchBefore)) > 1.0)
	{
		Goal.Pitch = *PitchBefore;
	}
	else
	{
		PitchBefore.Reset();
		return;
	}
	Goal.Pitch = FMath::Max(Goal.Pitch, MinLookPitch);
	Goal.Roll = 0.0;
	ViewController->SetControlRotation(FMath::RInterpTo(View, Goal, DeltaSeconds, LookRate));
}

void ARaftCharacter::UpdateArms()
{
	const USkeletalMeshComponent* Body = GetMesh();
	const bool bOwnView = Body->bOwnerNoSee;
	if (const ARaftModule* Module = Carried.Get())
	{
		ViewShift = Module->GetGrip().ViewShift;
	}
	const FVector Offset = bOwnView ? Body->GetRelativeTransform().InverseTransformVector(HoldViewOffset + ViewShift) * FMath::SmoothStep(0.f, 1.f, HoldView) : FVector::ZeroVector;

	Arms->SetVisibility(bOwnView && (Carried.IsValid() || Held.IsValid() || IsHandling() || (Harpoon && Harpoon->IsRoping())));
	if (Arms->IsVisible())
	{
		FTransform Eye = FollowCamera->GetComponentTransform().GetRelativeTransform(Body->GetComponentTransform());
		Eye.AddToTranslation(-Offset);
		Arms->SetRelativeLocation(Offset);
		Arms->Follow(*Body, Body->GetRelativeTransform().InverseTransformVector(ShoulderShift) - Offset, Eye, FMath::Tan(FMath::DegreesToRadians(FollowCamera->FieldOfView * 0.5)) / FollowCamera->AspectRatio);
	}
	if (ARaftModule* Module = Carried.Get())
	{
		const FQuat Bone = Body->GetSocketTransform(FRaftHandOver::ModuleBone, RTS_Component).GetRotation();
		Module->SetActorRelativeLocation(Bone.UnrotateVector(Offset));
	}
}

void ARaftCharacter::DriveRaft(float DeltaSeconds)
{
	if (!IsAtControls() || !Raft.IsValid())
	{
		return;
	}

	// Tuş, dümencinin baktığı yöne göre salın gideceği yanı gösterir: dümen öne bakarken motor sağdaysa sal sola gider,
	// yani A ileri, D geri, W/S dümendir.
	const FVector2D Stick = FVector2D(ControlInput.Y, ControlInput.X).GetRotated(-Raft->GetStickYaw());
	const double Gas = FMath::Abs(Stick.X) > 0.01 ? Stick.X : 0.0;
	const double Steer = FMath::Abs(Stick.Y) > 0.01 ? Stick.Y : 0.0;

	// Dümen tuş bırakılınca ortaya döner, gaz olduğu yerde kalır.
	if (ARaftRudder* Rudder = Cast<ARaftRudder>(Controls.Get()))
	{
		Rudder->SetSteerAngle(FMath::FInterpConstantTo(Rudder->GetSteerAngle(), Steer * ARaftRudder::MaxSteerAngle, DeltaSeconds, SteerSpeed));
	}
	else if (Steer != 0.0 && !Raft->FindModule<ARaftRudder>())
	{
		Notify(TEXT("Dümen yok, yön veremezsin"));
	}
	if (ARaftMotor* Motor = Raft->FindModule<ARaftMotor>())
	{
		// İleri ile geri arasında kol boşta durur, yoksa salı tam durdurmak zor olur.
		const float Old = Motor->GetThrottle();
		const float New = Old + Gas * DeltaSeconds / ThrottleTime;
		bThrottleInNeutral = Gas != 0.0 && (bThrottleInNeutral || Old * New < 0.f);
		Motor->SetThrottle(bThrottleInNeutral ? 0.f : New);
	}
	else if (Gas != 0.0)
	{
		Notify(TEXT("Motor yok, gaz veremezsin"));
	}
	ControlInput = FVector2D::ZeroVector;
}

void ARaftCharacter::KeepOnDock()
{
	const UPrimitiveComponent* Base = GetCharacterMovement()->GetMovementBase();
	if (Base && GetCharacterMovement()->IsMovingOnGround())
	{
		LastDock = Cast<AFloatingDock>(Base->GetOwner());
		return;
	}
	const TOptional<double> Height = LastDock.IsValid() ? LastDock->GetHeightAboveDeck(GetActorLocation()) : TOptional<double>();
	if (Height && *Height < CapsuleHalfHeight - DockSink)
	{
		GetCharacterMovement()->Velocity.Z = 0.0;
		SetActorLocation(GetActorLocation() + FVector(0.0, 0.0, CapsuleHalfHeight + 3.0 - *Height), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

bool ARaftCharacter::CanUseHarpoon() const
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	const ARaftDashHUD* Hud = PlayerController ? PlayerController->GetHUD<ARaftDashHUD>() : nullptr;
	return PlayerController && (!Hud || Hud->GetPhase() == ARaftDashHUD::EPhase::Playing) && !IsHandling() && !IsAtControls() && !Carried.IsValid();
}

void ARaftCharacter::UseHarpoon(bool bPull)
{
	if (Harpoon && CanUseHarpoon())
	{
		Harpoon->Throw(bPull);
	}
	else if (IsAtControls())
	{
		Notify(TEXT("Harpun için önce kumandayı bırak"));
	}
	else if (Carried.IsValid() && !IsHandling())
	{
		Notify(TEXT("Elin dolu, harpunu atamazsın"));
	}
}

void ARaftCharacter::ReleasePull()
{
	if (Harpoon)
	{
		Harpoon->LetGo();
	}
}

void ARaftCharacter::FaceRope(float DeltaSeconds)
{
	if (!Harpoon || !Harpoon->IsRoping() || bFirstPerson || IsHandling() || IsAtControls())
	{
		return;
	}
	const FRotator Goal(0.0, (Harpoon->GetRopeEnd() - GetActorLocation()).Rotation().Yaw, 0.0);
	SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Goal, DeltaSeconds, FreeTurnRate));
}

TArray<FRaftPromptEntry> ARaftCharacter::GetHarpoonHints() const
{
	const auto Name = [](const FKey& Key)
	{
		return Key == EKeys::RightMouseButton ? FString(TEXT("Sağ tık")) : Key == EKeys::LeftMouseButton ? FString(TEXT("Sol tık")) : Key.GetDisplayName().ToString();
	};
	TArray<FRaftPromptEntry> Hints;
	if (Harpoon && CanUseHarpoon() && !Harpoon->HasPulled())
	{
		Hints.Add({ Name(PullKey), TEXT("Harpunla tutun, basılı tut") });
	}
	if (Harpoon && CanUseHarpoon() && !Harpoon->HasCaught())
	{
		Hints.Add({ Name(CatchKey), TEXT("Balık yakala") });
	}
	return Hints;
}

void ARaftCharacter::PlaceOnRaft()
{
	LeaveControls();
	CancelHandling();
	if (Harpoon)
	{
		Harpoon->PutAway();
	}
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

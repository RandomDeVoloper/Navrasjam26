#include "RaftDashHUD.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/FontFace.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "OceanDriftPlank.h"
#include "RaftCharacter.h"
#include "RaftCheckpoint.h"
#include "RaftGate.h"
#include "RaftGuide.h"
#include "RaftModules.h"
#include "RaftSettings.h"
#include "RaftUIStyle.h"
#include "SRaftDash.h"
#include "SRaftMenu.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	TAutoConsoleVariable<bool> CVarShowMenu(TEXT("Raft.Menu"), true, TEXT("0 ise oyun ana menüyü atlayıp doğrudan başlar."));

	// Menü kamerası: salın burnuna göre açısı, uzaklığı, yüksekliği (derece, cm) ve salı ekranın sağına iten bakış payı.
	constexpr double MenuYaw = 128.0;
	constexpr double MenuDistance = 1420.0;
	constexpr double MenuHeight = 270.0;
	constexpr double MenuAimHeight = 95.0;
	constexpr double MenuAimYaw = -10.0;
	constexpr float MenuFOV = 48.f;

	// Kameranın ağır gezinmesi (derece, sn).
	constexpr double MenuSwing = 7.0;
	constexpr double MenuSwingTime = 48.0;

	// Kameranın oyuncuya iniş süresi ve kumandanın oyuncuya geçtiği an (sn).
	constexpr float LeaveBlend = 2.6f;
	constexpr float LeaveFocus = 1.6f;
	constexpr float DashDelay = 1.7f;

	// Bitiş yazısı ve kararma bitince ana menüye dönülür (sn). Çizimi SRaftDash'tedir.
	constexpr float FinishDuration = 9.f;

	// Salı tutan yay (1/sn) ve en büyük ivmesi (cm/sn²).
	constexpr double BerthSpring = 0.4;
	constexpr double BerthStrength = 150.0;
	constexpr double GripStrength = 400.0;
}

ARaftDashHUD::ARaftDashHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;

	for (const TCHAR* Name : { TEXT("Rudder"), TEXT("Motor"), TEXT("Brake"), TEXT("Battery"), TEXT("Compass"), TEXT("Arrow"),
		TEXT("Bezel"), TEXT("Lever"), TEXT("Foam"), TEXT("Splash"), TEXT("Ctrl0C"), TEXT("Ctrl1T"), TEXT("Ctrl2R"), TEXT("Ctrl3L"),
		TEXT("Drift0D"), TEXT("Drift1R"), TEXT("Drift2I"), TEXT("Drift3F"), TEXT("Drift4T"), TEXT("BrandLogo") })
	{
		ConstructorHelpers::FObjectFinder<UTexture2D> Icon(*FString::Printf(TEXT("/Game/CtrlDrift/UI/Icons/T_UI_%s.T_UI_%s"), Name, Name));
		Icons.Add(Icon.Object);
	}
	for (const TCHAR* Name : { TEXT("SairaStencil"), TEXT("BarlowCondensed_SemiBold"), TEXT("BarlowCondensed_Medium") })
	{
		ConstructorHelpers::FObjectFinder<UFontFace> Font(*FString::Printf(TEXT("/Game/CtrlDrift/UI/Fonts/FF_%s.FF_%s"), Name, Name));
		Fonts.Add(Font.Object);
	}
	static ConstructorHelpers::FObjectFinder<USoundBase> Press(TEXT("/Game/Sfx/Electrical_Box_Switch_B.Electrical_Box_Switch_B"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Release(TEXT("/Game/Sfx/Electrical_Box_Switch_Off_B.Electrical_Box_Switch_Off_B"));
	PressSound = Press.Object;
	ReleaseSound = Release.Object;
}

void ARaftDashHUD::BeginPlay()
{
	Super::BeginPlay();

	for (TActorIterator<AOceanDriftPlank> It(GetWorld()); It; ++It)
	{
		Raft = *It;
		Berth = Raft->GetDeckLocation();
		BerthYaw = Raft->GetActorRotation().Yaw;
		CameraAnchor = Berth;
		break;
	}

	URaftSettings::Get().ApplyVolume(*GetWorld());
	URaftSettings::Get().ChooseQuality();

	Style = MakeShared<FRaftUIStyle>(Icons, Fonts);
	Dash = SNew(SRaftDash).HUD(this).Style(Style);
	Menu = SNew(SRaftMenu).HUD(this).Style(Style);
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->AddViewportWidgetContent(Dash.ToSharedRef(), 5);
		Viewport->AddViewportWidgetContent(Menu.ToSharedRef(), 10);
	}

	Guide = GetWorld()->SpawnActor<ARaftGuide>();
	MountGuide = GetWorld()->SpawnActor<ARaftGuide>();

	EnableInput(PlayerOwner);
	if (InputComponent)
	{
		for (const FKey& Key : { EKeys::P, EKeys::Escape, EKeys::Gamepad_Special_Right })
		{
			InputComponent->BindKey(Key, IE_Pressed, this, &ARaftDashHUD::TogglePause);
		}
	}

	if (!Raft.IsValid() || !CVarShowMenu.GetValueOnGameThread())
	{
		Phase = EPhase::Playing;
		FocusGame();
		return;
	}

	MenuCamera = GetWorld()->SpawnActor<ACameraActor>();
	MenuCamera->GetCameraComponent()->SetFieldOfView(MenuFOV);
	MenuCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
	UpdateMenuCamera(0.f);
	FocusMenu();
}

void ARaftDashHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		if (Menu)
		{
			Viewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
		}
		if (Dash)
		{
			Viewport->RemoveViewportWidgetContent(Dash.ToSharedRef());
		}
	}
	Super::EndPlay(Reason);
}

const ARaftCharacter* ARaftDashHUD::GetPlayer() const
{
	return Cast<ARaftCharacter>(GetOwningPawn());
}

void ARaftDashHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (Phase == EPhase::Menu)
	{
		UpdateMenuCamera(DeltaSeconds);
		HoldRaft();

		// Karakter sonradan ele geçirilince kamera ona atlar; menüde hep salı uzaktan izliyoruz.
		if (MenuCamera.IsValid() && PlayerOwner && PlayerOwner->GetViewTarget() != MenuCamera.Get())
		{
			PlayerOwner->SetViewTarget(MenuCamera.Get());
		}
	}
	else if (Phase == EPhase::Leaving)
	{
		UpdateMenuCamera(DeltaSeconds);
		LeaveTime += DeltaSeconds;
		if (!bGameHasFocus && LeaveTime > LeaveFocus)
		{
			FocusGame();
		}
		if (LeaveTime > LeaveBlend)
		{
			Phase = EPhase::Playing;
		}
	}
	else if (Phase == EPhase::Finished)
	{
		HoldRaft();
		const float LastTime = FinishTime;
		FinishTime += DeltaSeconds;
		if (LastTime < FinishDuration && FinishTime >= FinishDuration)
		{
			ReturnToMainMenu();
		}
	}

	UpdateGuide();

	const bool bShowDash = Phase == EPhase::Playing || (Phase == EPhase::Leaving && LeaveTime > DashDelay);
	DashAlpha = FMath::FInterpConstantTo(DashAlpha, bShowDash ? 1.f : 0.f, DeltaSeconds, bShowDash ? 1.2f : 5.f);
}

void ARaftDashHUD::UpdateMenuCamera(float DeltaSeconds)
{
	if (!Raft.IsValid() || !MenuCamera.IsValid())
	{
		return;
	}

	const FVector Deck = Raft->GetDeckLocation();
	CameraAnchor = DeltaSeconds > 0.f ? FMath::VInterpTo(CameraAnchor, Deck, DeltaSeconds, 0.6f) : Deck;
	CameraTime += DeltaSeconds;

	const double Swing = URaftSettings::Get().bCameraSway ? MenuSwing * FMath::Sin(CameraTime * UE_DOUBLE_TWO_PI / MenuSwingTime) : 0.0;
	const FVector Away = FRotator(0.0, BerthYaw + MenuYaw + Swing, 0.0).Vector();
	const FVector Eye = CameraAnchor + Away * MenuDistance + FVector(0.0, 0.0, MenuHeight);
	FRotator View = (CameraAnchor + FVector(0.0, 0.0, MenuAimHeight) - Eye).Rotation();
	View.Yaw += MenuAimYaw;
	MenuCamera->SetActorLocationAndRotation(Eye, View);
}

void ARaftDashHUD::HoldRaft() const
{
	if (!Raft.IsValid())
	{
		return;
	}
	UStaticMeshComponent* Body = Raft->GetBody();
	const FVector Pull = (Berth - Raft->GetDeckLocation()) * BerthSpring - Body->GetPhysicsLinearVelocity();
	Body->AddForce(FVector(Pull.X, Pull.Y, 0.0).GetClampedToMaxSize(bGrip ? GripStrength : BerthStrength), NAME_None, /*bAccelChange=*/true);

	const double YawError = FMath::DegreesToRadians(FRotator::NormalizeAxis(BerthYaw - Body->GetComponentRotation().Yaw));
	Body->AddTorqueInRadians(FVector(0.0, 0.0, YawError * BerthSpring - Body->GetPhysicsAngularVelocityInRadians().Z), NAME_None, /*bAccelChange=*/true);
}

void ARaftDashHUD::UpdateGuide()
{
	if (MountGuide.IsValid())
	{
		FTransform Pose;
		const ARaftCharacter* Holder = GetPlayer();
		ARaftSocket* Free = Holder ? Holder->GetMountPreview(Pose) : nullptr;
		MountGuide->SetMount(Free ? Holder->GetCarriedModule() : nullptr, Free, Pose);
	}
	if (!Guide.IsValid())
	{
		return;
	}
	ARaftModule* Module = nullptr;
	const ARaftSocket* Socket = nullptr;
	const ARaftGate* Gate = ARaftGate::FindActive(*GetWorld());
	const ARaftCharacter* Player = GetPlayer();
	if (Phase != EPhase::Menu && Gate && Player && Gate->GetPhase(*Player) == ERaftGatePhase::Give)
	{
		Socket = Gate->GetSocket();
	}
	if (Socket && !Socket->GetModule() && Socket->GetAcceptedModule())
	{
		for (TActorIterator<ARaftModule> It(GetWorld(), Socket->GetAcceptedModule()); It && !Module; ++It)
		{
			Module = It->IsGiven() ? nullptr : *It;
		}
	}
	// İşaret yuvaya yalnız görsel bir kopya bağlar; yuvanın kendisi değişmez.
	Guide->SetTargets(Module, Module, Module ? const_cast<ARaftSocket*>(Socket) : nullptr);
}

void ARaftDashHUD::FocusMenu()
{
	bGameHasFocus = false;
	if (PlayerOwner && Menu)
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(Menu);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PlayerOwner->SetInputMode(Mode);
		PlayerOwner->SetShowMouseCursor(true);
		PlayerOwner->FlushPressedKeys();
	}
}

void ARaftDashHUD::FocusGame()
{
	bGameHasFocus = true;
	if (PlayerOwner)
	{
		PlayerOwner->SetInputMode(FInputModeGameOnly());
		PlayerOwner->SetShowMouseCursor(false);
	}
}

void ARaftDashHUD::StartGame()
{
	if (Phase != EPhase::Menu)
	{
		return;
	}
	Phase = EPhase::Leaving;
	LeaveTime = 0.f;
	bGrip = false;
	if (PlayerOwner && PlayerOwner->GetPawn())
	{
		PlayerOwner->SetViewTargetWithBlend(PlayerOwner->GetPawn(), LeaveBlend, VTBlend_EaseInOut, 2.f);
	}
}

void ARaftDashHUD::TogglePause()
{
	if (Phase == EPhase::Playing)
	{
		OpenPause();
	}
}

void ARaftDashHUD::OpenPause()
{
	Phase = EPhase::Paused;
	UGameplayStatics::SetGamePaused(this, true);
	Menu->OpenMain();
	FocusMenu();
}

void ARaftDashHUD::ClosePause()
{
	Phase = EPhase::Playing;
	UGameplayStatics::SetGamePaused(this, false);
	FocusGame();
}

void ARaftDashHUD::ReturnToCheckpoint()
{
	ClosePause();
	if (URaftCheckpoint* Checkpoint = GetWorld()->GetSubsystem<URaftCheckpoint>())
	{
		Checkpoint->Restore();
	}
}

void ARaftDashHUD::ReturnToMainMenu()
{
	UGameplayStatics::OpenLevel(this, FName(*UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName())));
}

void ARaftDashHUD::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, PlayerOwner, EQuitPreference::Quit, false);
}

void ARaftDashHUD::FinishGame()
{
	if (Phase != EPhase::Playing || !Raft.IsValid())
	{
		return;
	}
	Phase = EPhase::Finished;
	FinishTime = 0.f;
	Berth = Raft->GetDeckLocation();
	BerthYaw = Raft->GetActorRotation().Yaw;
	bGrip = true;
}

void ARaftDashHUD::PlayUISound(ESound Sound) const
{
	USoundBase* Wave = Sound == ESound::Release ? ReleaseSound : PressSound;
	const float Volume = Sound == ESound::Move ? 0.12f : 0.45f;
	const float Pitch = Sound == ESound::Move ? 1.7f : 1.f;
	UGameplayStatics::PlaySound2D(this, Wave, Volume, Pitch, 0.f, nullptr, nullptr, /*bIsUISound=*/true);
}

bool ARaftDashHUD::ProjectModule(const UClass& ModuleClass, FVector2f& OutPlace) const
{
	int32 Width = 0;
	int32 Height = 0;
	if (!Raft.IsValid() || !PlayerOwner)
	{
		return false;
	}
	PlayerOwner->GetViewportSize(Width, Height);
	for (const ARaftModule* Module : Raft->GetModules())
	{
		FVector2D Pixel;
		if (!Module || !Module->IsA(&ModuleClass) || Width <= 0 || Height <= 0)
		{
			continue;
		}
		// Halat modülün en üstteki parçasını tutar: simit, motor gövdesi, fren kolu, pil.
		TArray<UStaticMeshComponent*> Parts;
		Module->GetComponents(Parts);
		FBox Top(ForceInit);
		for (const UStaticMeshComponent* Part : Parts)
		{
			const FBox Bounds = Part->Bounds.GetBox();
			Top = !Top.IsValid || Bounds.Max.Z > Top.Max.Z ? Bounds : Top;
		}
		const FVector Middle = Top.GetCenter();
		if (PlayerOwner->ProjectWorldLocationToScreen(FVector(Middle.X, Middle.Y, FMath::Max(Middle.Z, Top.Max.Z - 45.0)), Pixel))
		{
			OutPlace = FVector2f(Pixel.X / Width, Pixel.Y / Height);
			return OutPlace.X > 0.f && OutPlace.X < 1.f && OutPlace.Y > 0.f && OutPlace.Y < 1.f;
		}
	}
	return false;
}

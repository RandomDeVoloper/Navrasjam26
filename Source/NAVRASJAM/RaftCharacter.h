#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputCoreTypes.h"
#include "RaftCharacter.generated.h"

class AOceanDriftPlank;
class ARaftModule;
class ARaftSocket;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class USpringArmComponent;
struct FInputActionValue;

/**
 * Salın üstünde gezen oyuncu. C tuşu üçüncü şahıs ile birinci şahıs arasında geçirir.
 * Tek kamera var: geçişte kamera kolu göz hizasına kadar kısalır, modeli oyuncudan gizler.
 */
UCLASS()
class NAVRASJAM_API ARaftCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ARaftCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;

	UFUNCTION(BlueprintCallable, Category = "Kamera")
	void ToggleView();

	UFUNCTION(BlueprintPure, Category = "Kamera")
	bool IsFirstPerson() const { return bFirstPerson; }

	/** Dümenin ya da motorun başına geçer: hareket tuşları artık salı sürer. */
	void TakeControls(ARaftModule& Module);

	/** Kumandayı bırakır. Gaz ve dümen son hâlinde kalır. */
	UFUNCTION(BlueprintCallable, Category = "Sal")
	void LeaveControls();

	UFUNCTION(BlueprintPure, Category = "Sal")
	bool IsAtControls() const { return Controls.IsValid(); }

	/** Elinde taşıdığı modül, yoksa null. */
	UFUNCTION(BlueprintPure, Category = "Sal")
	ARaftModule* GetCarriedModule() const { return Carried.Get(); }

	/** Şu an basılabilecek tuşlar, ekranda gösterilir. */
	FString GetPrompt() const;

	const AOceanDriftPlank* GetRaft() const { return Raft.Get(); }

protected:
	virtual void BeginPlay() override;
	virtual bool CanJumpInternal_Implementation() const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kamera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kamera")
	TObjectPtr<UCameraComponent> FollowCamera;

	/** Oyun birinci şahısta mı başlasın? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kamera")
	bool bFirstPerson = false;

	UPROPERTY(EditAnywhere, Category = "Kamera")
	FKey ToggleViewKey = EKeys::C;

	/** Üçüncü şahısta kameranın karaktere uzaklığı (cm). */
	UPROPERTY(EditAnywhere, Category = "Kamera", meta = (ClampMin = "100"))
	float ThirdPersonDistance = 420.f;

	/** İki bakış arasındaki geçiş süresi (sn). */
	UPROPERTY(EditAnywhere, Category = "Kamera", meta = (ClampMin = "0"))
	float ViewBlendTime = 0.3f;

	/** Üçüncü şahısta yukarı bakma sınırı (derece). Yükselirse kamera suya girer. */
	UPROPERTY(EditAnywhere, Category = "Kamera", meta = (ClampMin = "0", ClampMax = "85"))
	float ThirdPersonMaxPitch = 15.f;

	/** Karakter güvertenin bu kadar altına düşerse sala geri konur (cm). */
	UPROPERTY(EditAnywhere, Category = "Sal", meta = (ClampMin = "50"))
	float FallResetDepth = 300.f;

	/** Modüle bu uzaklıktan erişilir (cm). */
	UPROPERTY(EditAnywhere, Category = "Sal", meta = (ClampMin = "50"))
	float InteractReach = 170.f;

	/** Gaz kolunun boştan tama çıkma süresi (sn). */
	UPROPERTY(EditAnywhere, Category = "Sal", meta = (ClampMin = "0.1"))
	float ThrottleTime = 2.f;

	/** Dümenin dönme hızı (derece/sn). */
	UPROPERTY(EditAnywhere, Category = "Sal", meta = (ClampMin = "1"))
	float SteerSpeed = 30.f;

	UPROPERTY(EditAnywhere, Category = "Input")
	FKey InteractKey = EKeys::E;

	UPROPERTY(EditAnywhere, Category = "Input")
	FKey RemoveKey = EKeys::F;

	UPROPERTY(EditAnywhere, Category = "Input")
	FKey InstallKey = EKeys::R;

	/** Kumandadayken freni uzaktan çeker ve bırakır. */
	UPROPERTY(EditAnywhere, Category = "Input")
	FKey BrakeKey = EKeys::LeftShift;

	UPROPERTY(EditAnywhere, Category = "Input")
	TArray<TObjectPtr<UInputMappingContext>> MappingContexts;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> MouseLookAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

private:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	void ApplyMovementMode();
	void UpdateView(float DeltaSeconds);
	void PlaceOnRaft();

	void Interact();
	void InstallModule();

	/** Elindeki modülü yere bırakır; eli boşsa en yakındakini söker ya da yerden alır. */
	void RemoveModule();
	void PickUp(ARaftModule& Module);

	/** Elindeki modülün altındaki zemin. Bırakacak yer yoksa false döner. */
	bool FindDropSpot(FHitResult& Ground) const;
	void ToggleBrake();
	void DriveRaft(float DeltaSeconds);

	/** Erişilebilen en yakın yuva, yoksa null. */
	ARaftSocket* FindSocketInReach() const;

	/** Erişilebilen en yakın modül, takılı ya da yerde; yoksa null. */
	ARaftModule* FindModuleInReach() const;

	/** Başında durulan dümen ya da motor. */
	TWeakObjectPtr<ARaftModule> Controls;

	TWeakObjectPtr<ARaftModule> Carried;

	/** Kumandadayken bu karedeki hareket tuşları: X dümen, Y gaz. */
	FVector2D ControlInput = FVector2D::ZeroVector;

	TWeakObjectPtr<AOceanDriftPlank> Raft;

	/** 0 = üçüncü şahıs, 1 = birinci şahıs. */
	float ViewAlpha = 0.f;
};

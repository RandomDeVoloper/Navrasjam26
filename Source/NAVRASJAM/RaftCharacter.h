#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputCoreTypes.h"
#include "RaftCharacter.generated.h"

class AOceanDriftPlank;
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

protected:
	virtual void BeginPlay() override;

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

	TWeakObjectPtr<AOceanDriftPlank> Raft;

	/** 0 = üçüncü şahıs, 1 = birinci şahıs. */
	float ViewAlpha = 0.f;
};

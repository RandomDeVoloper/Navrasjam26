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

/** Ekrandaki tuş ipucunun bir satırı: tuşun adı ve yaptığı iş. */
struct FRaftPromptEntry
{
	FString Key;
	FString Action;
};

/** Şu an basılabilecek tuşlar ve işlemin gerçek sonucu ya da reddedilme gerekçesi. */
struct FRaftPromptInfo
{
	TArray<FRaftPromptEntry> Entries;

	/** Boş olabilir. Örneğin "Bu yuva Fren istiyor." ya da vermenin sonucu. */
	FString Result;

	/** Sonuç bir uyarı mı, yoksa yalnızca bilgi mi? */
	bool bWarning = false;
};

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

	/** Şu an basılabilecek tuşlar, tek satır. */
	FString GetPrompt() const;

	/** Şu an basılabilecek tuşlar ve işlemin sonucu; ekrandaki ipucu bunu çizer. */
	FRaftPromptInfo GetPromptInfo() const;

	/** Başında durulan dümen ya da motor, yoksa null. */
	const ARaftModule* GetControls() const { return Controls.Get(); }

	/** Erişilebilen en yakın yuva ya da modül, yoksa null. */
	const ARaftSocket* GetSocketInReach() const { return FindSocketInReach(); }
	const ARaftModule* GetModuleInReach() const { return FindModuleInReach(); }

	/** Modülü vermek için ikinci basış bekleniyor mu? */
	bool IsGivePending() const { return PendingGive.IsValid() && Carried.IsValid(); }

	/** Kısa bildirimin metni ve kaçıncı olduğu: ekran yeni bildirimi sayıdan anlar. */
	const FString& GetNotice() const { return Notice; }
	int32 GetNoticeSerial() const { return NoticeSerial; }

	const FKey& GetInteractKey() const { return InteractKey; }
	const FKey& GetRemoveKey() const { return RemoveKey; }
	const FKey& GetInstallKey() const { return InstallKey; }
	const FKey& GetBrakeKey() const { return BrakeKey; }
	const FKey& GetRestartKey() const { return RestartKey; }

	/** Kayıp uyarısı ya da kısa bildirim; yoksa boş. */
	FString GetWarning() const;

	/** Modülü eline alır. */
	void PickUp(ARaftModule& Module);

	/** Kumandayı ve elindekini bırakır. Modülü bir yere koymaz, bunu çağıran yapar. */
	void ReleaseCarried();

	/** Karakteri güvertenin ortasına koyar. */
	void PlaceOnRaft();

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

	/** Kumandada kameranın salın dönüşünü geriden izleme süresi (sn). Uzadıkça sal ekranda daha çok savrulur. */
	UPROPERTY(EditAnywhere, Category = "Kamera", meta = (ClampMin = "0", ClampMax = "2"))
	float TurnLag = 0.6f;

	/** Sal dönerken kameranın en çok geride kalması (derece). */
	UPROPERTY(EditAnywhere, Category = "Kamera", meta = (ClampMin = "0", ClampMax = "60"))
	float MaxTurnSwing = 24.f;

	/** Dümen sonuna kadar çevrilince ufkun yatması (derece). Mide bulandırırsa 0 yap. */
	UPROPERTY(EditAnywhere, Category = "Kamera", meta = (ClampMin = "0", ClampMax = "15"))
	float SteerRoll = 4.f;

	/** Fare bu kadar durunca kumandadaki kamera salın önüne döner (sn). */
	UPROPERTY(EditAnywhere, Category = "Kamera", meta = (ClampMin = "0"))
	float RecenterDelay = 1.5f;

	/** Karakter güvertenin bu kadar altına düşerse sala geri konur (cm). */
	UPROPERTY(EditAnywhere, Category = "Sal", meta = (ClampMin = "50"))
	float FallResetDepth = 300.f;

	/** Sal karaktersiz bu kadar uzaklaşırsa karakter sala geri konur (cm). */
	UPROPERTY(EditAnywhere, Category = "Sal", meta = (ClampMin = "500"))
	float StrandDistance = 2500.f;

	/** Modüle bu uzaklıktan erişilir (cm). */
	UPROPERTY(EditAnywhere, Category = "Sal", meta = (ClampMin = "50"))
	float InteractReach = 170.f;

	/** Gaz kolunun boştan tam ileriye çıkma süresi (sn). */
	UPROPERTY(EditAnywhere, Category = "Sal", meta = (ClampMin = "0.1"))
	float ThrottleTime = 1.5f;

	/** Dümenin dönme hızı (derece/sn). */
	UPROPERTY(EditAnywhere, Category = "Sal", meta = (ClampMin = "1"))
	float SteerSpeed = 60.f;

	UPROPERTY(EditAnywhere, Category = "Input")
	FKey InteractKey = EKeys::E;

	UPROPERTY(EditAnywhere, Category = "Input")
	FKey RemoveKey = EKeys::F;

	UPROPERTY(EditAnywhere, Category = "Input")
	FKey InstallKey = EKeys::R;

	/** Kumandadayken freni uzaktan çeker ve bırakır. */
	UPROPERTY(EditAnywhere, Category = "Input")
	FKey BrakeKey = EKeys::LeftShift;

	/** Basılı tutulunca son kayıt noktasına döner. */
	UPROPERTY(EditAnywhere, Category = "Input")
	FKey RestartKey = EKeys::T;

	/** Kayıt noktasına dönmek için tuşun basılı tutulacağı süre (sn). */
	UPROPERTY(EditAnywhere, Category = "Input", meta = (ClampMin = "0"))
	float RestartHoldTime = 0.7f;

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

	/** Kumandadayken kamerayı dönüşe katar: sal savrulur, ufuk yatar. Bırakınca yumuşakça sıfırlanır. */
	void UpdateTurnView(float DeltaSeconds);

	void Interact();
	void InstallModule();

	/** Elindeki modülü yere bırakır; eli boşsa en yakındakini söker ya da yerden alır. */
	void RemoveModule();

	/** Elindeki modülün altındaki zemin. Bırakacak yer yoksa false döner. */
	bool FindDropSpot(FHitResult& Ground) const;
	void ToggleBrake();
	void DriveRaft(float DeltaSeconds);

	/** Kaybedilmiş modülün tuşuna basılınca kısa bilgi verir; tuş basılı tutulunca tekrarlamaz. */
	void Notify(const FString& Text);

	/** Erişilebilen en yakın yuva, yoksa null. */
	ARaftSocket* FindSocketInReach() const;

	/** Erişilebilen en yakın modül, takılı ya da yerde; yoksa null. */
	ARaftModule* FindModuleInReach() const;

	/** Başında durulan dümen ya da motor. */
	TWeakObjectPtr<ARaftModule> Controls;

	TWeakObjectPtr<ARaftModule> Carried;

	/** Modülü vermek için ikinci kez basılması beklenen yuva. */
	TWeakObjectPtr<ARaftSocket> PendingGive;

	FString Notice;
	int32 NoticeSerial = 0;
	double LastNotifyTime = -100.0;
	double NoticeTime = -100.0;

	/** Kumandadayken bu karedeki hareket tuşları: X dümen, Y gaz. */
	FVector2D ControlInput = FVector2D::ZeroVector;

	/** Gaz kolu boşta takıldı: ters yöne geçmek için tuş bırakılıp yeniden basılır. */
	bool bThrottleInNeutral = false;

	float RestartHeld = 0.f;

	/** Kameranın salın gerisinde kaldığı açı (derece). Kontrol açısına eklenmiş durumda. */
	float TurnSwing = 0.f;

	/** Kameranın şu anki yatması (derece). */
	float ViewRoll = 0.f;

	double LastLookTime = -100.0;

	TWeakObjectPtr<AOceanDriftPlank> Raft;

	/** 0 = üçüncü şahıs, 1 = birinci şahıs. */
	float ViewAlpha = 0.f;
};

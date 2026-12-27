#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputCoreTypes.h"
#include "RaftCharacter.generated.h"

class AFloatingDock;
class AOceanDriftPlank;
class ARaftBrake;
class ARaftHarpoon;
class ARaftModule;
class ARaftSocket;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class URaftArmsComponent;
class USpringArmComponent;
struct FInputActionValue;
struct FRaftHandOver;
struct FRaftLift;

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
 * Tek kamera var: geçişte kamera kolu göz hizasına kadar kısalır, modeli oyuncudan gizler. Elleri doluyken yalnız kolları görünür.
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

	/** Frenin yanına geçip kolunu çeker ya da iter. */
	void PullLever(ARaftBrake& Brake);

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

	/** Eldeki modül R'ye basılsa nereye takılacak: yuva ve yuvanın salda alacağı duruş. Takılacak yer yoksa null. */
	ARaftSocket* GetMountPreview(FTransform& Pose) const;

	/** Eldeki modülü takmadan önce bir sonraki geçerli yöne çevirir. 1 = saat yönü, -1 = tersi. */
	UFUNCTION(BlueprintCallable, Category = "Sal")
	void TurnMount(int32 Direction);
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

	/** Oyuncuya kısa bilgi verir (kaybedilmiş modülün tuşu, gelen dalga); üst üste çağrılınca tekrarlamaz. */
	void Notify(const FString& Text);

	/** Kayıp uyarısı ya da kısa bildirim; yoksa boş. */
	FString GetWarning() const;

	/** Modülü alma hareketi olmadan, doğrudan eline verir. */
	void PickUp(ARaftModule& Module);

	/** Modülü alıyor, takıyor, bırakıyor ya da kolunu çekiyor mu? Bu sırada yürüyemez, tuşlar çalışmaz. */
	UFUNCTION(BlueprintPure, Category = "Sal")
	bool IsHandling() const { return Handling != EHandling::None; }

	/** Eldeki ya da ele geçmekte olan modülün bu karedeki yeri; animasyon okur. */
	FRaftHandOver GetHandOver() const;

	/** Kumandayı ve elindekini bırakır. Modülü bir yere koymaz, bunu çağıran yapar. */
	void ReleaseCarried();

	/** Harpun şu an atılabilir mi: oyun sürüyor, eller boş, kumandada değil. */
	bool CanUseHarpoon() const;
	const ARaftHarpoon* GetHarpoon() const { return Harpoon; }

	/** Yürüme ve dönme ayarlarını o anki işe göre kurar. */
	void ApplyMovementMode();

	/** Karakteri güvertenin ortasına koyar. */
	void PlaceOnRaft();

	/** Oyun bir an takılınca iskele dalgayla oyuncunun içinden geçebilir; iskelede duran oyuncu suya düşmesin, üstüne geri konur. */
	void KeepOnDock();

	const AOceanDriftPlank* GetRaft() const { return Raft.Get(); }

	/** Kayıt noktasına dönme tuşu ne kadar basılı tutuldu, 0..1. */
	float GetRestartAlpha() const { return RestartHoldTime > 0.f ? FMath::Clamp(RestartHeld / RestartHoldTime, 0.f, 1.f) : 0.f; }

protected:
	virtual void BeginPlay() override;
	virtual bool CanJumpInternal_Implementation() const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kamera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kamera")
	TObjectPtr<UCameraComponent> FollowCamera;

	/** Birinci şahısta görünen kollar. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kamera")
	TObjectPtr<URaftArmsComponent> Arms;

	/** Oyun birinci şahısta mı başlasın? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kamera")
	bool bFirstPerson = false;

	UPROPERTY(EditAnywhere, Category = "Kamera")
	FKey ToggleViewKey = EKeys::C;

	/** Üçüncü şahısta kameranın karaktere uzaklığı (cm). */
	UPROPERTY(EditAnywhere, Category = "Kamera", meta = (ClampMin = "100"))
	float ThirdPersonDistance = 420.f;

	/** Birinci şahısta eldeki modülün kayması (cm): görüşün altında kalmalı, ufku kapatmamalı. */
	UPROPERTY(EditAnywhere, Category = "Kamera")
	FVector HoldViewOffset = FVector(34.0, 0.0, -2.0);

	/** Üçüncü şahısta elinde modül varken kameranın yana, yukarı ve geriye kayması (cm): modül gidilen yönü kapatmasın. */
	UPROPERTY(EditAnywhere, Category = "Kamera")
	FVector CarryViewOffset = FVector(-50.0, 55.0, 45.0);

	/** Üçüncü şahısta harpun atılabilirken kameranın yana ve yukarı kayması (cm): nişangâhı karakter kapatmasın. */
	UPROPERTY(EditAnywhere, Category = "Kamera")
	FVector AimViewOffset = FVector(0.0, 70.0, 22.0);

	/** Birinci şahısta dümendeyken gözün yeri (cm) ve bakışın eğimi (derece): hem simit hem ufuk görünsün. */
	UPROPERTY(EditAnywhere, Category = "Kamera")
	FVector HelmEyeOffset = FVector(-30.0, 0.0, -12.0);

	UPROPERTY(EditAnywhere, Category = "Kamera", meta = (ClampMin = "-60", ClampMax = "20"))
	float HelmViewPitch = -20.f;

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

	/** Modülün yerinden ellerin yoluna ya da ellerden yerine kayma süresi (sn). Ne kadar dönmesi gerekiyorsa o kadar uzar, en çok iki kat. */
	UPROPERTY(EditAnywhere, Category = "Sal", meta = (ClampMin = "0"))
	float HandOverTime = 0.35f;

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

	/** Eldeki motoru ya da dümeni takmadan önce saat yönünde ve tersine çevirir. */
	UPROPERTY(EditAnywhere, Category = "Sal")
	FKey TurnRightKey = EKeys::MouseScrollUp;

	UPROPERTY(EditAnywhere, Category = "Sal")
	FKey TurnLeftKey = EKeys::MouseScrollDown;

	/** Kumandadayken freni uzaktan çeker ve bırakır. */
	UPROPERTY(EditAnywhere, Category = "Input")
	FKey BrakeKey = EKeys::LeftShift;

	/** Harpunla tutunup çeker (basılı tutulur) ve balık yakalar. */
	UPROPERTY(EditAnywhere, Category = "Input")
	FKey PullKey = EKeys::RightMouseButton;

	UPROPERTY(EditAnywhere, Category = "Input")
	FKey CatchKey = EKeys::LeftMouseButton;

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

	void UpdateView(float DeltaSeconds);

	void PressPull() { UseHarpoon(true); }
	void ReleasePull();
	void PressCatch() { UseHarpoon(false); }
	void UseHarpoon(bool bPull);

	/** İp gerginken karakter harpuna döner. */
	void FaceRope(float DeltaSeconds);

	/** Harpun denenene kadar ekranda duran ipucu; denendiyse boş. */
	TArray<FRaftPromptEntry> GetHarpoonHints() const;

	/** Kumandadayken kamerayı dönüşe katar: sal savrulur, ufuk yatar. Bırakınca yumuşakça sıfırlanır. */
	void UpdateTurnView(float DeltaSeconds);

	/** Birinci şahısta gözü eğilen başla indirir, bakışı ellerin işine çevirir. */
	void UpdateEye(float DeltaSeconds);

	/** Gövdenin pozu hesaplanınca kolları ve eldeki modülü birinci şahıstaki yerine koyar. */
	void UpdateArms();

	/** Kumandanın başına kayar, elleri kumandada tutar. */
	void UpdateControls(float DeltaSeconds);

	UFUNCTION(BlueprintCallable, Category = "Sal")
	void Interact();

	UFUNCTION(BlueprintCallable, Category = "Sal")
	void InstallModule();

	/** Elindeki modülü yere bırakır; eli boşsa en yakındakini söker ya da yerden alır. */
	UFUNCTION(BlueprintCallable, Category = "Sal")
	void RemoveModule();

	/** Modülün başına geçip alma ya da koyma hareketini başlatır. Yeri HandledParent'a göre PlaceInParent. */
	enum class EHandling : uint8 { None, Take, Put, Use };
	void StartHandling(EHandling Kind, ARaftModule& Module, USceneComponent* Parent, const FTransform& Place, bool bAtSocket);
	void UpdateHandling(float DeltaSeconds);
	void CancelHandling();

	/** Eller değdi: modülü yerinden ayırır. */
	void Grab(ARaftModule& Module);

	/** Eller bıraktı: modülü yerine bağlar. Yuva artık almıyorsa false döner. */
	bool Release(ARaftModule& Module);

	/** Modülün hangi yanında durulacağını seçer. */
	void ChooseSide();

	/** Burada durulabilir mi: altında ve çevresinde modül olmayan zemin var mı? */
	bool IsSolidGround(const FVector& Spot) const;

	/** Hareketteki tutuşun modüle oturması için durulacak yer ve bakılacak yön. */
	FVector GetStandSpot(double Turn, double& OutYaw) const;

	/** Kapsülü Actor ile çarpıştırmaz; içinden çıkınca UpdatePassables geri açar. */
	void PassThrough(AActor* Actor);
	void UpdatePassables();

	/** Durulacak yere yürür. Vardıysa ya da yol uzun sürdüyse true döner. */
	bool WalkToSpot(float DeltaSeconds);

	const FRaftLift& GetLift() const;

	/** Bu iş için oynayan hareket. */
	UAnimSequence* GetMotion() const;

	/** Ellerin modüle değdiği ya da onu bıraktığı an, hareketin içinde (sn). */
	float GetContactTime() const;

	/** Modülün alındığı ya da konacağı yer, dünya uzayında. */
	FTransform GetPlace() const;

	/** Eldeki modülün bu yuvada bakacağı yön, sal uzayında. Tekerlekle seçilmediyse motorda oyuncunun baktığı, dümende son kullanılan yön. */
	FVector GetMountToward(const ARaftSocket& Socket) const;

	/** Eldeki modülün takılabileceği boş yuva; yalnız saldakiler, yoksa null. */
	ARaftSocket* FindMountSocket() const;

	/** "Motor tak (sağ kenar, A ileri)": modülün bu yuvaya nasıl takılacağı. */
	FString GetMountText(const ARaftSocket& Socket) const;

	void TurnMountRight() { TurnMount(1); }
	void TurnMountLeft() { TurnMount(-1); }

	/** Elindeki modülün bırakılınca duracağı yer. Bırakacak yer yoksa false döner. */
	bool FindDropPlace(FTransform& Place, USceneComponent*& Ground) const;
	void ToggleBrake();
	void DriveRaft(float DeltaSeconds);

	/** Erişilebilen en yakın yuva, yoksa null. */
	ARaftSocket* FindSocketInReach() const;

	/** Erişilebilen en yakın modül, takılı ya da yerde; yoksa null. */
	ARaftModule* FindModuleInReach() const;

	/** Başında durulan dümen ya da motor. */
	TWeakObjectPtr<ARaftModule> Controls;

	/** Ellerin tuttuğu kumanda. Bırakınca eller ayrılana kadar kalır. */
	TWeakObjectPtr<ARaftModule> Held;

	/** Kumandanın başına geçeli kaç saniye oldu. */
	float ControlTime = 0.f;

	/** Kumandaya geçerken karakterin durduğu yer, modülün uzayında. */
	FTransform ControlStart;

	/** Ellerin kumandayı tutma ağırlığı. */
	float HoldAlpha = 0.f;

	TWeakObjectPtr<ARaftModule> Carried;

	EHandling Handling = EHandling::None;

	/** Alınan, takılan ya da bırakılan modül. */
	TWeakObjectPtr<ARaftModule> Handled;

	/** Kapsülün çarpışmadığı modül ve yuva: elleri yetişecek kadar yaklaşabilsin, yuvanın kenarına tırmanmasın. */
	TArray<TWeakObjectPtr<AActor>> Passables;

	TWeakObjectPtr<USceneComponent> HandledParent;
	FTransform PlaceInParent;
	bool bHandlingAtSocket = false;

	/** Modülün hareketteki yeri, karakterin uzayında; eller değdiği ya da bıraktığı anda. */
	FTransform MotionPlace;

	/** Modülün tutulduğu yan, kendi dikey ekseninde (derece). */
	double HandledTurn = 0.0;

	/** Hareketin başından beri geçen süre (sn). Yerine yürürken eksi. */
	float HandlingTime = 0.f;

	/** Yürümeye izin verilen an (sn). */
	float HandlingEnd = 0.f;
	float WalkTime = 0.f;
	float CarryTurnSpeed = 0.f;
	float HandOverLength = 0.f;

	/** Son adım: hareket başlarken kalan yol ve dönüş, yumuşatılarak tamamlanır. */
	FVector StepLeft = FVector::ZeroVector;
	double TurnLeft = 0.0;
	double StepDone = 0.0;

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

	/** Tekerlekle seçilen yön. Yalnız bu modül bu yuvanın yanındayken geçerlidir. */
	TWeakObjectPtr<const ARaftSocket> TurnedSocket;
	TWeakObjectPtr<const ARaftModule> TurnedModule;
	FVector TurnedToward = FVector::ForwardVector;

	float RestartHeld = 0.f;

	/** Kameranın salın gerisinde kaldığı açı (derece). Kontrol açısına eklenmiş durumda. */
	float TurnSwing = 0.f;

	/** Birinci şahısta gözün olağan yerinden kayması (cm, karakterin uzayında). */
	FVector EyeShift = FVector::ZeroVector;

	/** Dümende göz geri çekilince görünen omuzlar da onunla gelir (karakter uzayı). */
	FVector ShoulderShift = FVector::ZeroVector;

	/** Kolların görüşe kayma ağırlığı, 0..1. */
	float HoldView = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<ARaftHarpoon> Harpoon;

	/** Harpun atılabilirken kameranın omuza kayma ağırlığı, 0..1. */
	float AimView = 0.f;

	/** En son üstünde durulan iskele; sala basınca unutulur. */
	TWeakObjectPtr<const AFloatingDock> LastDock;

	/** Taşınan modülün birinci şahıstaki ek kayması; modül bırakılınca kollar dönerken de geçerli. */
	FVector ViewShift = FVector::ZeroVector;

	/** Eğilmeden önceki bakış eğimi (derece). Bakış zaten eğilmediyse boş. */
	TOptional<double> PitchBefore;

	/** Kameranın şu anki yatması (derece). */
	float ViewRoll = 0.f;

	double LastLookTime = -100.0;

	TWeakObjectPtr<AOceanDriftPlank> Raft;

	/** 0 = üçüncü şahıs, 1 = birinci şahıs. */
	float ViewAlpha = 0.f;
};

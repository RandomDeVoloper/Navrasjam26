#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RaftDashHUD.generated.h"

class ACameraActor;
class AOceanDriftPlank;
class ARaftCharacter;
class ARaftGuide;
class SRaftDash;
class SRaftMenu;
class UFontFace;
class USoundBase;
class UTexture2D;
struct FRaftUIStyle;

/** Ana menü, duraklatma ve oyun göstergeleri. Çizimi SRaftMenu ve SRaftDash yapar; burası akışı ve menü kamerasını yönetir. */
UCLASS()
class NAVRASJAM_API ARaftDashHUD : public AHUD
{
	GENERATED_BODY()

public:
	ARaftDashHUD();

	virtual void Tick(float DeltaSeconds) override;

	enum class EPhase : uint8
	{
		/** Ana menü: sal bağlı bekler, kamera onu uzaktan izler. */
		Menu,
		/** "Yola çık" bırakıldı: kamera oyuncuya iniyor. */
		Leaving,
		Playing,
		Paused,
		/** Sal fenere vardı: bitiş yazısı, kararma, ana menü. */
		Finished
	};
	EPhase GetPhase() const { return Phase; }

	/** Yola çıkalı geçen süre (sn). */
	float GetLeaveTime() const { return LeaveTime; }

	/** Bitişe varalı geçen süre (sn). */
	float GetFinishTime() const { return FinishTime; }

	/** Göstergelerin görünürlüğü, 0..1. */
	float GetDashAlpha() const { return DashAlpha; }

	void StartGame();
	void OpenPause();
	void ClosePause();
	void ReturnToCheckpoint();
	void ReturnToMainMenu();
	void QuitGame();

	/** Oyunu bitirir: sal olduğu yerde tutulur, yazı çıkar, sonra ana menü açılır. Yalnız oynarken çalışır. */
	void FinishGame();

	/** Menü tuşa basılı tutarken salı daha sıkı tutar. */
	void SetGrip(bool bNewGrip) { bGrip = bNewGrip; }

	enum class ESound : uint8 { Press, Release, Move };
	void PlayUISound(ESound Sound) const;

	const ARaftCharacter* GetPlayer() const;
	const AOceanDriftPlank* GetRaft() const { return Raft.Get(); }

	/** Bu türden, sala takılı modülün ekrandaki yeri (görüntünün 0..1 oranı). Görünmüyorsa false döner. */
	bool ProjectModule(const UClass& ModuleClass, FVector2f& OutPlace) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** ERaftIcon sırasıyla görseller. */
	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> Icons;

	/** Yazı tipleri: başlık, kalın, normal. */
	UPROPERTY()
	TArray<TObjectPtr<UFontFace>> Fonts;

	UPROPERTY()
	TObjectPtr<USoundBase> PressSound;

	UPROPERTY()
	TObjectPtr<USoundBase> ReleaseSound;

private:
	void TogglePause();

	/** Menü kamerasını salın çevresinde ağır ağır gezdirir. */
	void UpdateMenuCamera(float DeltaSeconds);

	/** Menüde ve bitişte akıntı salı götürmesin diye yerinde tutar. */
	void HoldRaft() const;

	/** Kapının istediği modülü ve gideceği yuvayı dünyada işaretler. */
	void UpdateGuide();

	void FocusMenu();
	void FocusGame();

	EPhase Phase = EPhase::Menu;
	float LeaveTime = 0.f;
	float FinishTime = 0.f;
	float DashAlpha = 0.f;
	bool bGrip = false;
	bool bGameHasFocus = false;

	TWeakObjectPtr<AOceanDriftPlank> Raft;
	TWeakObjectPtr<ACameraActor> MenuCamera;
	TWeakObjectPtr<ARaftGuide> Guide;

	/** Eldeki modülün takılacağı yeri ve yönü gösteren silüet. */
	TWeakObjectPtr<ARaftGuide> MountGuide;

	/** Salın tutulduğu yer. */
	FVector Berth = FVector::ZeroVector;
	double BerthYaw = 0.0;

	/** Kameranın baktığı yer; salın iniş çıkışını geriden izler, ufuk sabit kalır. */
	FVector CameraAnchor = FVector::ZeroVector;
	double CameraTime = 0.0;

	TSharedPtr<FRaftUIStyle> Style;
	TSharedPtr<SRaftMenu> Menu;
	TSharedPtr<SRaftDash> Dash;
};

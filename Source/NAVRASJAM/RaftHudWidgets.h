#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RaftHudWidgets.generated.h"

class AOceanDriftPlank;
class ARaftCharacter;
class ARaftGuide;
class ARaftModule;
class ARaftSocket;
class UBorder;
class UCanvasPanel;
class UHorizontalBox;
class UImage;
class UOverlay;
class USizeBox;
class UTextBlock;
class UTexture2D;
class UVerticalBox;
class UWidget;
struct FRaftPromptInfo;

/** Arayüzün ortak sözlüğü: modül türleri, konumları ve bildirim öncelikleri. */
namespace RaftHud
{
	enum class EKind : uint8 { Motor, Rudder, Brake, Battery };

	/** Modülün nerede olduğu. Çalışma durumu (kullanılıyor, çekili) ayrıca tutulur. */
	enum class EPlace : uint8
	{
		OnRaft,		// Salda bir yuvada takılı.
		Given,		// Kapının kilitli yuvasında; bölüm bitince sala döner.
		Carried,	// Oyuncunun elinde.
		Detached,	// Salda değil: yerde ya da başka bir yuvada.
		Missing,	// Dünyada böyle bir modül yok.
	};

	/** Küçük sayı önce gösterilir. */
	enum class EPriority : uint8 { Critical, Error, Objective, Info };

	struct FCardData
	{
		EPlace Place = EPlace::Missing;
		bool bActive = false;
		FString Detail;

		bool operator==(const FCardData& Other) const { return Place == Other.Place && bActive == Other.bActive && Detail == Other.Detail; }
	};

	struct FNote
	{
		FString Text;
		FLinearColor Color = FLinearColor::White;
		EPriority Priority = EPriority::Info;
	};

	/** Ekranda gösterilecek tek bir hedef: dünya konumu, ikon, parlama rengi. */
	struct FGuideSpot
	{
		bool bValid = false;
		FVector Location = FVector::ZeroVector;
		EKind Kind = EKind::Motor;
		FString Label;
	};

	FLinearColor Hex(const TCHAR* Value, float Alpha = 1.f);
	UTexture2D* LoadIcon(EKind Kind);
	UTexture2D* LoadArrow();
	UTexture2D* LoadCompass();
}

/** Kodla kurulan UMG bileşenlerinin tabanı. İçerik ilk ihtiyaçta bir kez kurulur. */
UCLASS(Abstract)
class URaftHudWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Ağacın kökünü döndürür. Bir kez çağrılır. */
	virtual UWidget* BuildContent() { return nullptr; }

	/** İçerik kurulmadan önce çağrılan setter'ların boş göstericiye çarpmaması için. */
	void EnsureBuilt();

	UTextBlock* MakeText(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold = false);
	UBorder* MakePanel(UWidget* Content, const FMargin& Padding, const FLinearColor& Fill, const FLinearColor& Edge, float Radius = 5.f, float EdgeWidth = 1.f);
	UImage* MakeImage(UTexture2D* Texture, const FLinearColor& Tint);
	UImage* MakeRect(const FLinearColor& Color);
	USizeBox* MakeBox(UWidget* Child, float Width, float Height);

	/** Panelin kenar rengini sonradan değiştirir. */
	void RestylePanel(UBorder* Panel, const FLinearColor& Fill, const FLinearColor& Edge, float Radius = 5.f, float EdgeWidth = 1.f);

private:
	bool bBuilt = false;
};

/** Tek modülün kartı: ikon, ad, konum durumu. Konum ile çalışma durumu ayrıdır. */
UCLASS()
class URaftModuleCard : public URaftHudWidget
{
	GENERATED_BODY()

public:
	void Configure(RaftHud::EKind InKind, const FString& InName);
	void SetData(const RaftHud::FCardData& Data);

protected:
	virtual UWidget* BuildContent() override;

private:
	RaftHud::EKind Kind = RaftHud::EKind::Motor;
	RaftHud::FCardData Shown;
	bool bHasShown = false;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Accent;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Icon;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StateText;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> LinkBadge;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> CrossBadge;
};

/** Sol üstte dört sabit konumlu kart. Kaybolan modülün yeri kaymaz. */
UCLASS()
class URaftModuleStatus : public URaftHudWidget
{
	GENERATED_BODY()

public:
	void SetData(RaftHud::EKind Kind, const RaftHud::FCardData& Data);

protected:
	virtual UWidget* BuildContent() override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<URaftModuleCard>> Cards;
};

/** Pusula ve akıntı oku. Pusula sabit: üst kenar kuzey, ok akıntının gittiği yönü gösterir. */
UCLASS()
class URaftCurrentIndicator : public URaftHudWidget
{
	GENERATED_BODY()

public:
	enum class EState : uint8 { Flowing, Calm, NoBattery };

	/** Yönler derece, saat yönünde, kuzeyden: dünya +X kuzeydir. */
	void SetTargets(EState NewState, float CurrentBearing, float ViewBearing, float MetersPerSecond);

protected:
	virtual UWidget* BuildContent() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	EState State = EState::NoBattery;
	bool bHasState = false;
	float TargetBearing = 0.f;
	float ArrowBearing = 0.f;
	float ViewBearing = 0.f;
	float ShownView = -1000.f;
	float ShownArrow = -1000.f;
	int32 ShownTenths = -1;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Arrow;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> ViewHolder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ValueText;
};

/** Sağ altta yalnız kullanılan ekipmanın gerçek ölçümleri. */
UCLASS()
class URaftEquipmentPanel : public URaftHudWidget
{
	GENERATED_BODY()

public:
	struct FRowData
	{
		bool bPresent = false;
		bool bShowKey = false;
		FString Key;
		FString Value;
		float Fill = 0.f;	// -1..1 (merkezli) ya da 0..1
		bool bCentered = true;
		bool bHot = false;	// Uyarı rengi.
	};

	void SetControlled(const FString& ModuleName);
	void SetRow(RaftHud::EKind Kind, const FRowData& Data);
	void SetSpeed(const FString& Text);

	/** Görünür hâle gelirken ya da çekilirken yumuşak geçiş. */
	void SetShown(bool bShown);

protected:
	virtual UWidget* BuildContent() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	struct FRow
	{
		UWidget* Container = nullptr;
		UImage* Icon = nullptr;
		UTextBlock* Label = nullptr;
		UTextBlock* Value = nullptr;
		UTextBlock* Key = nullptr;
		UWidget* KeyChip = nullptr;
		UWidget* Bar = nullptr;
		UWidget* FillSlotOwner = nullptr;
		UImage* Fill = nullptr;
		FRowData Shown;
		bool bHasShown = false;
	};

	void BuildRow(FRow& Row, RaftHud::EKind Kind, const FString& Label);
	void ApplyRow(FRow& Row, const FRowData& Data);

	FRow Rows[3];	// Motor, Dümen, Fren.
	bool bShown = false;
	float Opacity = 0.f;
	FString ShownName;
	FString ShownSpeed;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Header;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpeedText;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> Keepers;
};

/** Alt ortada: tuş + eylem satırları ve işlemin gerçek sonucu. */
UCLASS()
class URaftInteractionPrompt : public URaftHudWidget
{
	GENERATED_BODY()

public:
	void SetInfo(const FRaftPromptInfo& Info);

protected:
	virtual UWidget* BuildContent() override;

private:
	FString ShownSignature;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Entries;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResultText;
};

/** Üst ortada tek aktif hedef, altında isteğe bağlı sonuç satırı ve fren rozeti. */
UCLASS()
class URaftObjective : public URaftHudWidget
{
	GENERATED_BODY()

public:
	void SetObjective(const FString& Title, const FString& Detail, const FString& Consequence);
	void SetBrakeEngaged(bool bEngaged);

protected:
	virtual UWidget* BuildContent() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	FString ShownTitle;
	FString ShownDetail;
	FString ShownConsequence;
	float Fade = 1.f;
	bool bBrake = false;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ConsequenceText;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> BrakeBadge;
};

/** Bildirim kuyruğu: öncelik sırasıyla, her biri yaklaşık üç saniye. Aynı metin ikinci kez kuyruğa girmez. */
UCLASS()
class URaftNotificationQueue : public URaftHudWidget
{
	GENERATED_BODY()

public:
	void Push(const RaftHud::FNote& Note);
	void Clear();

protected:
	virtual UWidget* BuildContent() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void ShowNext();

	TArray<RaftHud::FNote> Pending;
	RaftHud::FNote Current;
	bool bShowing = false;
	float Age = 0.f;
	float Duration = 3.f;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Bar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Message;
};

/** Ekran dışındaki hedefler için kenar oku, görünür olanlar için ikonlu çerçeve. */
UCLASS()
class URaftGuideMarkers : public URaftHudWidget
{
	GENERATED_BODY()

public:
	/** Hedefleri her karede ekrana yansıtır. Boş hedef işaretini gizler. */
	void Update(APlayerController& Controller, const RaftHud::FGuideSpot& Module, const RaftHud::FGuideSpot& Socket, float DeltaSeconds);

protected:
	virtual UWidget* BuildContent() override;

private:
	struct FMarker
	{
		UWidget* Root = nullptr;
		UBorder* Frame = nullptr;
		UImage* Icon = nullptr;
		UImage* Edge = nullptr;
		UTextBlock* Label = nullptr;
		RaftHud::EKind ShownKind = RaftHud::EKind::Motor;
		bool bHasKind = false;
		float Alpha = 0.f;
		bool bOccluded = false;
		double LastTrace = -100.0;
	};

	void BuildMarker(FMarker& Marker);
	void UpdateMarker(FMarker& Marker, APlayerController& Controller, const RaftHud::FGuideSpot& Spot, float DeltaSeconds);

	FMarker Markers[2];

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Canvas;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> Keepers;
};

/** Bütün ekran: tek sahibi ARaftHUD. Veriyi oyun sınıflarından okur, yalnız değişeni bileşenlere yazar. */
UCLASS()
class URaftHudRoot : public URaftHudWidget
{
	GENERATED_BODY()

protected:
	virtual UWidget* BuildContent() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

private:
	void ScanModules();
	void Update(ARaftCharacter& Player, const AOceanDriftPlank& Raft, float DeltaSeconds);
	void UpdateGuide(ARaftCharacter& Player, const AOceanDriftPlank& Raft, float DeltaSeconds);
	void QueueTransitions(const ARaftCharacter& Player, const AOceanDriftPlank& Raft);

	UPROPERTY(Transient)
	TObjectPtr<URaftModuleStatus> ModuleStatus;

	UPROPERTY(Transient)
	TObjectPtr<URaftCurrentIndicator> Current;

	UPROPERTY(Transient)
	TObjectPtr<URaftEquipmentPanel> Equipment;

	UPROPERTY(Transient)
	TObjectPtr<URaftInteractionPrompt> Prompt;

	UPROPERTY(Transient)
	TObjectPtr<URaftObjective> Objective;

	UPROPERTY(Transient)
	TObjectPtr<URaftNotificationQueue> Notifications;

	UPROPERTY(Transient)
	TObjectPtr<URaftGuideMarkers> Markers;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RestartHint;

	UPROPERTY(Transient)
	TObjectPtr<ARaftGuide> Guide;

	TArray<TWeakObjectPtr<ARaftModule>> Modules;
	TMap<TWeakObjectPtr<ARaftModule>, RaftHud::EPlace> LastPlaces;
	double LastScan = -100.0;
	double LastPromptTime = -100.0;
	int32 SeenNoticeSerial = -1;
	int32 SeenCaptureCount = -1;
	int32 SeenRestoreCount = -1;
	FString ShownHint;
	bool bHintReady = false;
	bool bCurrentCalm = true;
};

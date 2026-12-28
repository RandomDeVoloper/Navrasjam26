// Oyunu menüden fenere gerçek tuşlarla oynayan deneme sürücüsü. Yalnız geliştirme derlemelerinde vardır.
//
//   Raft.Tur          menüden başlar, bütün bölümleri oynar, finalden sonra menüye dönüldüğünü doğrular
//   Raft.Tur 0..3     önce Ayarlar > Görüntü sayfasından bu kaliteyi seçer
//   Raft.Tur -1 2..5  hata ararken: önceki bölümler bitmiş sayılır, sal o bölümün başına konur (5 = fener)
//   Raft.Tur -1 1 duz film kipi: aynı yolu insan gibi bakınarak oynar, Saved/Film/duz.mkv olarak kaydeder ve kapanır (RaftFilm)
//
// Tuşlar oyuncununkiyle aynı yoldan gider: menüde Slate'e, oyunda PlayerController'a. Yalnız bakış yönü (fare) doğrudan
// verilir. Sonuçlar günlüğe "TUR" satırlarıyla, görüntüler ve kare süreleri Saved/Tur klasörüne yazılır.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "CurrentZone.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OceanDriftPlank.h"
#include "RaftCharacter.h"
#include "RaftCheckpoint.h"
#include "FishSchool.h"
#include "RaftDashHUD.h"
#include "RaftFilm.h"
#include "RaftGate.h"
#include "RaftHarpoon.h"
#include "RaftModules.h"
#include "RescueWave.h"
#include "StormZone.h"
#include "UnrealClient.h"

namespace
{
	using EPhase = ARaftDashHUD::EPhase;

	class FRaftTour
	{
	public:
		FRaftTour(int32 InQuality, int32 InSection, const FString& InFilm)
			: Quality(InQuality)
			, Section(InSection)
			, Film(InFilm)
		{
			Folder = FPaths::ProjectSavedDir() / TEXT("Tur");
			Plan();
			Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FRaftTour::Tick));
		}

		~FRaftTour()
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Ticker);
		}

	private:
		struct FStep
		{
			FString Name;
			double Limit = 60.0;
			TFunction<bool()> Run;
		};

		struct FFrames
		{
			TArray<float> Times;
		};

		// --- Dünya ---

		static UWorld* FindWorld()
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				UWorld* World = Context.World();
				if (World && World->IsGameWorld() && World->HasBegunPlay())
				{
					return World;
				}
			}
			return nullptr;
		}

		template <typename T>
		T* Find() const
		{
			TActorIterator<T> It(World);
			return It ? *It : nullptr;
		}

		bool Bind()
		{
			World = FindWorld();
			Player = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
			Hud = Player ? Cast<ARaftDashHUD>(Player->GetHUD()) : nullptr;
			Hero = Player ? Cast<ARaftCharacter>(Player->GetPawn()) : nullptr;
			Raft = World ? Find<AOceanDriftPlank>() : nullptr;
			if (!Hud || !Hero || !Raft)
			{
				return false;
			}
			if (Gates.IsEmpty() || !Gates[0].IsValid())
			{
				Gates.Reset();
				for (TActorIterator<ARaftGate> It(World); It; ++It)
				{
					Gates.Add(*It);
				}
				Gates.Sort([](const TWeakObjectPtr<ARaftGate>& A, const TWeakObjectPtr<ARaftGate>& B) { return A->GetActorLocation().X < B->GetActorLocation().X; });
			}
			return true;
		}

		void Say(const FString& Text) const
		{
			UE_LOG(LogTemp, Display, TEXT("TUR %6.1f %s"), Clock, *Text);
		}

		// --- Tuşlar ---

		void Hold(const FKey& Key, bool bDown)
		{
			if (Down.Contains(Key) == bDown)
			{
				return;
			}
			if (bDown)
			{
				Down.Add(Key);
			}
			else
			{
				Down.Remove(Key);
			}
			if (Hud->GetPhase() == EPhase::Menu || Hud->GetPhase() == EPhase::Paused)
			{
				const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
				bDown ? FSlateApplication::Get().ProcessKeyDownEvent(Event) : FSlateApplication::Get().ProcessKeyUpEvent(Event);
				return;
			}
			const UGameViewportClient* Client = World->GetGameViewport();
			Player->InputKey(FInputKeyEventArgs(Client ? Client->Viewport : nullptr, FInputDeviceId::CreateFromInternalId(0), Key, bDown ? IE_Pressed : IE_Released, FPlatformTime::Cycles64()));
		}

		void ReleaseAll()
		{
			for (const FKey& Key : TArray<FKey>(Down.Array()))
			{
				Hold(Key, false);
			}
		}

		/** Adım boyunca bir kez basar; basılı kaldığı süre dolunca bırakır ve true döner. */
		bool Tap(const FKey& Key, double Seconds = 0.12)
		{
			if (TapStart < 0.0)
			{
				TapStart = StepTime;
				Hold(Key, true);
				return false;
			}
			if (StepTime - TapStart < Seconds)
			{
				return false;
			}
			Hold(Key, false);
			TapStart = -1.0;
			return true;
		}

		// --- Bakış ---

		bool IsFilm() const { return !Film.IsEmpty(); }

		/** Denemede bakışı hemen çevirir; filmde fareyle bakar gibi hızlanıp yavaşlar. */
		void Look(const FRotator& Goal)
		{
			if (!IsFilm())
			{
				Player->SetControlRotation(Goal);
				return;
			}
			const FRotator View = Player->GetControlRotation();
			const FVector2D Off(FRotator::NormalizeAxis(Goal.Yaw - View.Yaw), FRotator::NormalizeAxis(Goal.Pitch - View.Pitch));
			constexpr double Stiffness = 5.5;
			const double Delta = World->GetDeltaSeconds();
			LookRate += (Off * Stiffness * Stiffness - LookRate * 2.0 * Stiffness) * Delta;
			LookRate = LookRate.GetClampedToMaxSize(135.0);
			bLooked = true;
			Player->SetControlRotation(FRotator(View.Pitch + LookRate.Y * Delta, View.Yaw + LookRate.X * Delta, 0.0));
		}

		/** Kumandada yol alırken arada bir çevresine bakar. */
		void Glance(double Width)
		{
			if (!IsFilm() || !Hero->IsAtControls())
			{
				return;
			}
			const double Turn = FMath::Fmod(StepTime + 1.0, 11.0);
			if (StepTime > 3.0 && Turn > 5.0 && Turn < 9.0)
			{
				const double Side = FMath::FloorToInt32((StepTime + 1.0) / 11.0) % 2 ? -1.0 : 1.0;
				Look(FRotator(-9.0, Raft->GetHeading().Rotation().Yaw + Side * Width, 0.0));
			}
		}

		// --- Yürüme ---

		FVector Feet() const { return Hero->GetActorLocation(); }

		/** Noktaya bakıp W ile yürür; takılırsa zıplar. */
		bool Walk(const FVector& Target, double Near = 55.0)
		{
			const FVector To = Target - Feet();
			if (To.Size2D() < Near)
			{
				Hold(EKeys::W, false);
				Hold(EKeys::SpaceBar, false);
				return true;
			}
			const FRotator Goal(IsFilm() ? -11.0 : -15.0, To.Rotation().Yaw, 0.0);
			Look(Goal);
			if (IsFilm() && FMath::Abs(FRotator::NormalizeAxis(Goal.Yaw - Player->GetControlRotation().Yaw)) > 50.0)
			{
				// İnsan gibi: önce döner, sonra yürür.
				Hold(EKeys::W, false);
				WalkCheck = StepTime;
				WalkSpot = Feet();
				return false;
			}
			Hold(EKeys::W, true);
			if (StepTime - WalkCheck > 0.7)
			{
				const bool bStuck = FVector::Dist2D(Feet(), WalkSpot) < 40.0 && WalkCheck > 0.0;
				Hold(EKeys::SpaceBar, bStuck);
				Jumps += bStuck;
				WalkCheck = StepTime;
				WalkSpot = Feet();
			}
			return false;
		}

		FVector OnRaft(double X, double Y) const
		{
			return Raft->GetActorTransform().TransformPositionNoScale(FVector(X, Y, 0.0));
		}

		/** Modülün, salın ortasına bakan yanı. */
		FVector Beside(const AActor& Actor, double Distance) const
		{
			const FVector To = Raft->GetDeckLocation() - Actor.GetActorLocation();
			const FVector Side = To.Size2D() > 30.0 ? To.GetSafeNormal2D() : Raft->GetActorRightVector();
			return Actor.GetActorLocation() + Side * Distance;
		}

		// --- Sürme ---

		void Steer(double Wanted)
		{
			const ARaftRudder* Rudder = Raft->FindModule<ARaftRudder>();
			const FString Keys = Raft->GetSteerKeys();
			const double Off = Rudder ? Wanted - Rudder->GetSteerAngle() : 0.0;
			Hold(FKey(*Keys.Left(1)), Off < -5.0);
			Hold(FKey(*Keys.Right(1)), Off > 5.0);
		}

		void Gas(double Wanted)
		{
			const ARaftMotor* Motor = Raft->FindModule<ARaftMotor>();
			const FString Keys = Raft->GetThrottleKeys();
			const double Now = Motor ? Motor->GetThrottle() : 0.0;
			const double Off = Motor ? Wanted - Now : 0.0;
			const FKey Forward(*Keys.Left(1));
			const FKey Back(*Keys.Right(1));

			// Kol boşta takılır; ters yöne geçmek için tuş bir an bırakılır.
			const bool bLetGo = Now == 0.0 && (Down.Contains(Forward) || Down.Contains(Back)) && FMath::Fmod(StepTime, 0.4) < 0.05;
			Hold(Forward, Off > 0.06 && !bLetGo);
			Hold(Back, Off < -0.06 && !bLetGo);
		}

		void Brake(bool bWanted)
		{
			const ARaftBrake* Lever = Raft->FindModule<ARaftBrake>();
			const bool bPress = Lever && Lever->IsPulled() != bWanted && StepTime - BrakeTime > 0.6;
			BrakeTime = bPress ? StepTime : BrakeTime;
			Hold(EKeys::LeftShift, bPress);
		}

		/** Yolu izler: ileride bir noktaya bakar, takılırsa geri çekilir. Yolun sonuna varınca true döner. */
		bool Follow(const TArray<FVector2D>& Path, double Power, double Near = 500.0)
		{
			const FVector2D Here(Raft->GetDeckLocation());
			double Total = 0.0, Best = TNumericLimits<double>::Max(), At = 0.0;
			for (int32 Index = 0; Index + 1 < Path.Num(); ++Index)
			{
				const FVector2D Leg = Path[Index + 1] - Path[Index];
				const double Length = Leg.Size();
				const double Along = FMath::Clamp((Here - Path[Index]) | (Leg / Length), 0.0, Length);
				const double Off = FVector2D::Distance(Here, Path[Index] + Leg / Length * Along);
				if (Off < Best && Total + Along > Progress - 1500.0)
				{
					Best = Off;
					At = Total + Along;
				}
				Total += Length;
			}
			Progress = FMath::Max(Progress, At);
			// Takılma: motor çalışırken sal yerinden kıpırdamıyor.
			if (FVector2D::Distance(Here, DriftSpot) > 250.0 || StepTime < 0.1)
			{
				DriftSpot = Here;
				ProgressTime = StepTime;
			}
			if (Progress > Total - Near)
			{
				Steer(0.0);
				return true;
			}
			double Left = At + 900.0;
			FVector2D Aim = Path.Last();
			for (int32 Index = 0; Index + 1 < Path.Num(); ++Index)
			{
				const double Length = FVector2D::Distance(Path[Index], Path[Index + 1]);
				if (Left < Length)
				{
					Aim = FMath::Lerp(Path[Index], Path[Index + 1], Left / Length);
					break;
				}
				Left -= Length;
			}
			if (StepTime - ProgressTime > 8.0 && StepTime > BackUntil)
			{
				++Stuck;
				BackUntil = StepTime + 5.0;
				ProgressTime = StepTime + 5.0;
				Say(FString::Printf(TEXT("TAKILDI %s yer %.0f %.0f"), *Steps[Current].Name, Here.X, Here.Y));
				Shot(TEXT("takildi"));
			}
			if (StepTime < BackUntil)
			{
				// Geri çekilirken burnunu yola çevirir; geri giden salda dümen ters çalışır.
				const double Side = FRotator::NormalizeAxis(FMath::RadiansToDegrees(FMath::Atan2(Aim.Y - Here.Y, Aim.X - Here.X)) - Raft->GetHeading().Rotation().Yaw);
				Gas(-0.7);
				Steer(FMath::Clamp(-Side, -25.0, 25.0));
				return false;
			}
			const double Heading = Raft->GetHeading().Rotation().Yaw;
			const double Error = FRotator::NormalizeAxis(FMath::RadiansToDegrees(FMath::Atan2(Aim.Y - Here.Y, Aim.X - Here.X)) - Heading);
			const double Turn = FMath::RadiansToDegrees(Raft->GetBody()->GetPhysicsAngularVelocityInRadians().Z);
			Steer(FMath::Clamp(1.4 * Error - 0.5 * Turn, -35.0, 35.0));
			if (Clock > LastTrace + 1.0)
			{
				LastTrace = Clock;
				const ARaftRudder* Rudder = Raft->FindModule<ARaftRudder>();
				const ARaftMotor* Motor = Raft->FindModule<ARaftMotor>();
				UE_LOG(LogTemp, Display, TEXT("IZ %.0f yer %.0f %.0f hedef %.0f %.0f sapma %.0f dönüş %.0f dümen %.0f gaz %.2f hız %.0f tuş %s"), Clock, Here.X, Here.Y, Aim.X, Aim.Y, Error, Turn,
					Rudder ? Rudder->GetSteerAngle() : 0.f, Motor ? Motor->GetThrottle() : 0.f, Raft->GetBody()->GetPhysicsLinearVelocity().Size2D(),
					*FString::JoinBy(Down, TEXT("+"), [](const FKey& Key) { return Key.ToString(); }));
			}
			Gas(FMath::Abs(Error) > 70.0 ? 0.7 : Power); // Ters dönük sal akıntıya kapılmadan dönsün: dümen itişle çalışır.
			Glance(24.0);

			return false;
		}

		// --- Plan ---

		void Add(const FString& Name, double Limit, TFunction<bool()> Run) { Steps.Add({ Name, Limit, MoveTemp(Run) }); }
		void AddTap(const FKey& Key, const FString& Name) { Add(Name, 3.0, [this, Key] { return Tap(Key); }); }
		void AddWait(double Seconds) { Add(TEXT("bekle"), Seconds + 5.0, [this, Seconds] { return StepTime > Seconds; }); }
		void AddCheck(const FString& Name, TFunction<bool()> Test)
		{
			Add(Name, 1.0, [this, Name, Test]
			{
				const bool bPass = Test();
				Failures += !bPass;
				Say(FString::Printf(TEXT("%s: %s"), bPass ? TEXT("GEÇTİ") : TEXT("KALDI"), *Name));
				return true;
			});
		}

		ARaftGate* Gate(int32 Index) const { return Gates.IsValidIndex(Index) ? Gates[Index].Get() : nullptr; }

		template <typename T>
		void AddWalkTo(double Distance = 95.0)
		{
			Add(TEXT("güvertede modüle yürü"), 12.0, [this, Distance]
			{
				const T* Module = Raft->FindModule<T>();
				return !Module || Walk(Beside(*Module, Distance), 35.0);
			});
		}

		/** Kumandaya geçer: dümen varsa ona, yoksa motora. */
		void AddHelm()
		{
			// Motorun başında kalan oyuncu, geri dönen dümene geçmek için önce kalkar.
			Add(TEXT("motoru bırak"), 5.0, [this]
			{
				const ARaftModule* Seat = Hero->GetControls();
				return !Seat || Seat->IsA<ARaftRudder>() || !Raft->FindModule<ARaftRudder>() || (Tap(EKeys::E) && !Hero->IsAtControls());
			});
			AddWait(0.4);
			Add(TEXT("kumandaya yürü"), 15.0, [this]
			{
				const ARaftModule* Module = Raft->FindModule<ARaftRudder>();
				Module = Module ? Module : Raft->FindModule<ARaftMotor>();
				return !Module || Hero->IsAtControls() || Walk(Beside(*Module, 90.0), 35.0);
			});
			Add(TEXT("E ile kumandaya geç"), 6.0, [this]
			{
				if (Hero->IsAtControls())
				{
					return !Down.Contains(EKeys::E) || Tap(EKeys::E);
				}
				if (Tap(EKeys::E, 0.4) && !Hero->IsAtControls())
				{
					return false;
				}
				return false;
			});
			AddCheck(TEXT("kumandada"), [this] { return Hero->IsAtControls(); });
		}

		void AddLeaveHelm()
		{
			Add(TEXT("E ile kumandayı bırak"), 4.0, [this] { return !Hero->IsAtControls() || (Tap(EKeys::E) && !Hero->IsAtControls()); });
			AddWait(0.5);
		}

		/** Kapıya yanaşır, modülü söker, iskeleye yürür, verir, sala döner. */
		template <typename T>
		void AddGive(int32 Index, const TCHAR* Name)
		{
			const FString Gap = FString::Printf(TEXT("L%02d "), Index + 1);
			Add(Gap + TEXT("yanaş"), 60.0, [this, Index]
			{
				// Gaz boşa alınır, gerisini kapı çeker.
				Gas(0.0);
				Steer(0.0);
				Brake(false);
				const double Off = FVector::Dist2D(Gate(Index)->GetMooring(), Raft->GetDeckLocation());
				return Gate(Index)->IsMoored() && Off < 90.0 && Raft->GetBody()->GetPhysicsLinearVelocity().Size2D() < 30.0;
			});
			Add(Gap + TEXT("yanaşma"), 2.0, [this, Index]
			{
				Say(FString::Printf(TEXT("sal yanaşma yerinden %.0f cm uzakta, yön farkı %.0f"), FVector::Dist2D(Gate(Index)->GetMooring(), Raft->GetDeckLocation()),
					FRotator::NormalizeAxis(Raft->GetActorRotation().Yaw - Gate(Index)->GetActorRotation().Yaw)));
				Shot(TEXT("yanasma"));
				return true;
			});
			AddLeaveHelm();
			AddWalkTo<T>();
			AddTap(EKeys::F, TEXT("F ile sök"));
			Add(TEXT("sökülsün"), 10.0, [this] { return Hero->GetCarriedModule() && !Hero->IsHandling(); });
			AddCheck(FString::Printf(TEXT("%s%s elde"), *Gap, Name), [this] { return Hero->GetCarriedModule() && Hero->GetCarriedModule()->IsA<T>(); });
			if (!IsFilm())
			{
				// Taşınan modül görüşü kapatıyor mu: üçüncü ve birinci şahıs.
				Add(TEXT("taşıma görüntüsü"), 1.0, [this] { Shot(TEXT("tasima_3")); return true; });
				AddWait(0.3);
				AddTap(EKeys::C, TEXT("C"));
				AddWait(1.0);
				Add(TEXT("taşıma görüntüsü"), 1.0, [this] { Shot(TEXT("tasima_1")); return true; });
				AddWait(0.3);
				AddTap(EKeys::C, TEXT("C"));
			}
			AddWait(0.6);
			Add(Gap + TEXT("güvertenin kenarına yürü"), 12.0, [this, Index]
			{
				const FVector Socket = Raft->GetActorTransform().InverseTransformPositionNoScale(Gate(Index)->GetSocket()->GetActorLocation());
				return Walk(OnRaft(FMath::Clamp(Socket.X, -140.0, 140.0), Socket.Y > 0.0 ? 45.0 : -45.0), 40.0);
			});
			Add(Gap + TEXT("iskeledeki yuvaya yürü"), 15.0, [this, Index]
			{
				const FVector Socket = Gate(Index)->GetSocket()->GetActorLocation();
				return Walk(Socket + (Feet() - Socket).GetSafeNormal2D() * 100.0, 45.0) && Hero->GetSocketInReach() == Gate(Index)->GetSocket();
			});
			AddCheck(Gap + TEXT("yürüyerek iskeleye geçildi"), [this, Index] { return FVector::Dist2D(Feet(), Gate(Index)->GetSocket()->GetActorLocation()) < 200.0; });
			AddTap(EKeys::R, TEXT("R: uyarı"));
			AddWait(IsFilm() ? 1.6 : 0.4);
			AddCheck(Gap + TEXT("ilk R yalnız uyarır"), [this] { return Hero->IsGivePending() && Hero->GetCarriedModule(); });
			AddTap(EKeys::R, TEXT("R: ver"));
			Add(Gap + TEXT("yuvaya yerleşsin"), 12.0, [this, Index] { return Gate(Index)->GetSocket()->GetModule() && !Hero->IsHandling(); });
			Add(Gap + TEXT("kapı açılsın"), 15.0, [this, Index]
			{
				if (Gate(Index)->GetOpenness() > 0.5f && !bShotOpening)
				{
					bShotOpening = true;
					Shot(TEXT("aciliyor"));
				}
				return Gate(Index)->GetOpenness() >= 1.f;
			});
			AddCheck(Gap + TEXT("sal iskelede bekliyor"), [this, Index] { return !Gate(Index)->GetState().bReleased && Gate(Index)->IsMoored(); });
			Add(Gap + TEXT("sala dön"), 15.0, [this] { bShotOpening = false; return Walk(OnRaft(0.0, 0.0), 60.0); });
			Add(Gap + TEXT("sal serbest"), 6.0, [this, Index] { return Gate(Index)->GetState().bReleased; });
			AddHelm();
		}

		void AddDone(int32 Index)
		{
			AddWait(0.5);
			AddCheck(FString::Printf(TEXT("L%02d bitti, modül geri döndü"), Index + 1), [this, Index]
			{
				return Gate(Index)->GetState().bDone && !Gate(Index)->GetSocket()->GetModule() && Raft->GetModules().Num() == 4;
			});
			Add(TEXT("bölüm sonu görüntüsü"), 1.0, [this] { Shot(TEXT("bolum")); return true; });
		}

		/** T'yi basılı tutup kayda döner; kapının ve verilen modülün durumunu karşılaştırır. */
		void AddCheckpoint(int32 Index)
		{
			if (IsFilm())
			{
				return;
			}
			const FString Gap = FString::Printf(TEXT("L%02d "), Index + 1);
			Add(Gap + TEXT("T ile kayda dön"), 5.0, [this]
			{
				if (StepTime < 0.05)
				{
					Restores = World->GetSubsystem<URaftCheckpoint>()->GetRestoreCount();
				}
				Hold(EKeys::T, World->GetSubsystem<URaftCheckpoint>()->GetRestoreCount() == Restores);
				return !Down.Contains(EKeys::T) && StepTime > 0.5;
			});
			AddWait(1.0);
			AddCheck(Gap + TEXT("kayıttan sonra kapı açık, modül yuvada, sal serbest"), [this, Index]
			{
				const ARaftGate& Here = *Gate(Index);
				return Here.GetOpenness() >= 1.f && Here.GetState().bReleased && !Here.GetState().bDone && Here.GetSocket()->GetModule()
					&& FVector::Dist2D(Raft->GetDeckLocation(), Here.GetMooring()) < 700.0 && Raft->IsOnDeck(Feet());
			});
			Add(Gap + TEXT("kayıt görüntüsü"), 1.0, [this] { Shot(TEXT("kayit")); return true; });
			AddHelm();
		}

		void AddDrive(const FString& Name, double Limit, TArray<FVector2D> Path, double Power, double Near = 500.0)
		{
			Add(Name, Limit, [this, Path, Power, Near] { Brake(false); return Follow(Path, Power, Near); });
		}

		/** Dümensiz ya da motorsuz: akıntı götürür. Uzun süre yol alınmazsa takılma sayılır. */
		void AddDrift(const FString& Name, double Limit, TFunction<bool()> Until)
		{
			Add(Name, Limit, [this, Until]
			{
				if (FVector2D::Distance(FVector2D(Raft->GetDeckLocation()), DriftSpot) > 150.0 || StepTime < 0.1)
				{
					DriftSpot = FVector2D(Raft->GetDeckLocation());
					ProgressTime = StepTime;
				}
				const ARaftBrake* Lever = Raft->FindModule<ARaftBrake>();
				if (Lever && Lever->IsPulled())
				{
					ProgressTime = StepTime;
				}
				Glance(38.0);
				if (StepTime - ProgressTime > 24.0)
				{
					++Stuck;
					ProgressTime = StepTime;
					Say(FString::Printf(TEXT("TAKILDI %s yer %.0f %.0f"), *Steps[Current].Name, DriftSpot.X, DriftSpot.Y));
					Shot(TEXT("takildi"));
				}
				return Until();
			});
		}

		bool AtX(double X) const { return Raft->GetDeckLocation().X > X; }

		void Plan()
		{
			Add(TEXT("menü açılsın"), 60.0, [this] { return Hud->GetPhase() == EPhase::Menu && StepTime > 2.0; });
			Add(TEXT("menü görüntüsü"), 1.0, [this] { Shot(TEXT("menu")); return true; });
			if (IsFilm())
			{
				AddWait(6.0); // Dokular ve gölgeler otursun.
				Add(TEXT("kayıt"), 1.0, [this] { RaftFilm::Start(*World, FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Film")), Film); return true; });
				AddWait(4.0);
			}
			if (Quality >= 0)
			{
				PlanVideo();
			}
			Add(TEXT("Enter ile yola çık"), 5.0, [this] { return Hud->GetPhase() != EPhase::Menu || Tap(EKeys::Enter, 0.5); });
			Add(TEXT("oyun başlasın"), 10.0, [this] { return Hud->GetPhase() == EPhase::Playing; });
			AddWait(0.5);
			if (Section == HarpoonOnly)
			{
				AddHarpoon();
				AddLeap();
				AddWait(1.0);
				return;
			}
			if (Section > 1)
			{
				AddSkip();
			}
			if (Section < 2)
			{
				PlanFirst();
			}
			if (Section < 3)
			{
				PlanSecond();
			}
			if (Section < 4)
			{
				PlanThird();
			}
			if (Section < 5)
			{
				PlanFourth();
			}
			PlanEnd();
		}

		void AddSkip()
		{
			Add(TEXT("bölüme atla"), 1.0, [this]
			{
				static const FVector Starts[] = { { -5900.0, -21900.0, 0.0 }, { 17000.0, -20000.0, 0.0 }, { 34000.0, -20000.0, 0.0 }, { 60000.0, -18500.0, 0.0 } };
				for (int32 Index = 0; Index < Section - 1; ++Index)
				{
					Gate(Index)->SetState({ 1.f, true, true });
				}
				// Z, salın yönü.
				Raft->PlaceOnWater(FVector(FVector2D(Starts[Section - 2]), 0.0), Starts[Section - 2].Z);
				Hero->PlaceOnRaft();
				World->GetSubsystem<URaftCheckpoint>()->Capture();
				return true;
			});
			AddWait(1.0);
		}

		// --- Harpun ---

		/** Kamerayı noktaya çevirir; kamera oyuncunun çevresinde döndüğü için birkaç karede oturur. */
		void LookAt(const FVector& Target)
		{
			FVector Eye;
			FRotator View;
			Player->GetPlayerViewPoint(Eye, View);
			Look((Target - Eye).Rotation());
		}

		/** Salın çevresinde, su üstünde, 9-22 m uzakta tutunacak yer arar. */
		bool FindRock(FVector& OutPoint) const
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(Tour), false, Hero);
			TArray<AActor*> Parts;
			Raft->GetAttachedActors(Parts, true, true);
			Params.AddIgnoredActors(Parts);
			Params.AddIgnoredActor(Raft);
			const FVector Eye = Hero->GetActorLocation() + FVector(0.0, 0.0, 60.0);
			double Best = 2200.0;
			for (int32 Index = 0; Index < 72; ++Index)
			{
				FHitResult Hit;
				const FVector Along = FRotator(-2.0, Index * 5.0, 0.0).Vector();
				if (World->LineTraceSingleByChannel(Hit, Eye, Eye + Along * 2300.0, ECC_Visibility, Params) && Hit.Distance > 900.0 && Hit.Distance < Best)
				{
					Best = Hit.Distance;
					OutPoint = Hit.ImpactPoint;
				}
			}
			return Best < 2200.0;
		}

		void AddHarpoon()
		{
			Add(TEXT("harpun: kayaya nişan al"), 12.0, [this]
			{
				if (StepTime < 0.05 && !FindRock(HarpoonGoal))
				{
					Say(TEXT("harpun: yakında kaya yok, çekme denenmedi"));
					bNoRock = true;
				}
				if (bNoRock)
				{
					return true;
				}
				LookAt(HarpoonGoal);
				return StepTime > 1.0 && Hero->GetHarpoon()->GetAim() == EHarpoonAim::Anchor;
			});
			Add(TEXT("harpun: basılı tutup çek"), 12.0, [this]
			{
				if (bNoRock)
				{
					return true;
				}
				if (StepTime < 0.05)
				{
					HarpoonStart = Raft->GetDeckLocation();
					HarpoonDrift = 0.0;
				}
				HarpoonDrift += (Raft->GetCurrentAt(Raft->GetDeckLocation()) | (HarpoonGoal - HarpoonStart).GetSafeNormal2D()) * World->GetDeltaSeconds();
				Hold(EKeys::RightMouseButton, true);
				bHooked |= Hero->GetHarpoon()->IsPulling();
				if (StepTime > 2.0 && LastShot < Clock - 1.2)
				{
					Say(FString::Printf(TEXT("harpun: çekerken oyuncu hızı %.0f, ivmesi %.0f"), Hero->GetVelocity().Size2D(), Hero->GetCharacterMovement()->GetCurrentAcceleration().Size2D()));
					Shot(TEXT("harpun_cek"));
				}
				if (StepTime < 6.0)
				{
					return false;
				}
				Hold(EKeys::RightMouseButton, false);
				return true;
			});
			AddWait(1.0);
			AddCheck(TEXT("harpun salı kayaya doğru çekti"), [this]
			{
				const FVector Way = (HarpoonGoal - HarpoonStart).GetSafeNormal2D();
				const double Moved = (Raft->GetDeckLocation() - HarpoonStart) | Way;
				Say(FString::Printf(TEXT("harpun: saplandı %d, sal kayaya doğru %.0f cm gitti, akıntı tek başına %.0f cm götürürdü, harpun sırtta %d"), bHooked, Moved, HarpoonDrift, !Hero->GetHarpoon()->IsRoping()));
				return bNoRock || (bHooked && Moved > HarpoonDrift + 100.0 && !Hero->GetHarpoon()->IsRoping());
			});
			Add(TEXT("harpun: balık tut"), 60.0, [this]
			{
				const ARaftHarpoon* Harpoon = Hero->GetHarpoon();
				if (Harpoon->GetCatch() > 0)
				{
					Hold(EKeys::LeftMouseButton, false);
					Shot(TEXT("harpun_balik"));
					return true;
				}
				if (Harpoon->IsRoping())
				{
					Hold(EKeys::LeftMouseButton, false);
					if (LastShot < Clock - 0.25 && Throws <= 2)
					{
						Shot(TEXT("harpun_atis"));
					}
					return false;
				}
				const int32 Near = Harpoon->GetSchool()->FindNearest(Hero->GetActorLocation());
				if (Near != INDEX_NONE)
				{
					LookAt(Harpoon->GetSchool()->GetFishLocation(Near));
					const bool bFire = Harpoon->GetAim() == EHarpoonAim::Fish && !Down.Contains(EKeys::LeftMouseButton);
					Throws += bFire;
					Hold(EKeys::LeftMouseButton, bFire);
				}
				return false;
			});
			AddCheck(TEXT("harpunla balık tutuldu"), [this]
			{
				Say(FString::Printf(TEXT("harpun: %d atışta %d balık"), Throws, Hero->GetHarpoon()->GetCatch()));
				return Hero->GetHarpoon()->GetCatch() > 0;
			});
		}

		/** Salın çevresinde, güverteyi gören, üstünde durulabilecek iskele ya da kaya arar. */
		bool FindShore(FVector& OutPoint) const
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(Tour), false, Hero);
			TArray<AActor*> Parts;
			Raft->GetAttachedActors(Parts, true, true);
			Params.AddIgnoredActors(Parts);
			Params.AddIgnoredActor(Raft);
			const FVector Deck = Raft->GetDeckLocation();
			for (double Far = 900.0; Far < 2100.0; Far += 100.0)
			{
				for (double Yaw = 0.0; Yaw < 360.0; Yaw += 10.0)
				{
					const FVector Over = Deck + FRotator(0.0, Yaw, 0.0).Vector() * Far;
					FHitResult Ground;
					FHitResult Wall;
					if (World->LineTraceSingleByChannel(Ground, Over + FVector(0.0, 0.0, 600.0), Over + FVector(0.0, 0.0, 40.0), ECC_Visibility, Params) && Ground.ImpactNormal.Z > 0.9f
						&& !World->LineTraceSingleByChannel(Wall, Ground.ImpactPoint + FVector(0.0, 0.0, 120.0), Deck + FVector(0.0, 0.0, 60.0), ECC_Visibility, Params))
					{
						OutPoint = Ground.ImpactPoint;
						return true;
					}
				}
			}
			return false;
		}

		/** Oyuncuyu kıyıya koyar, harpunla kendini sala çektirir. */
		void AddLeap()
		{
			Add(TEXT("harpun: kıyıya çık"), 2.0, [this]
			{
				FVector Shore;
				return FindShore(Shore) && Hero->TeleportTo(Shore + FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator);
			});
			AddWait(0.5);
			Add(TEXT("harpun: sala nişan al"), 6.0, [this]
			{
				LookAt(Raft->GetDeckLocation() + FVector(0.0, 0.0, 5.0));
				return StepTime > 1.0 && Hero->GetHarpoon()->GetAim() == EHarpoonAim::Anchor;
			});
			Add(TEXT("harpun: kendini sala çek"), 6.0, [this]
			{
				Hold(EKeys::RightMouseButton, true);
				if (LastShot < Clock - 0.5)
				{
					Shot(TEXT("harpun_atla"));
				}
				return Raft->IsOnDeck(Feet()) && !Hero->GetHarpoon()->IsRoping();
			});
			AddWait(1.0);
			AddCheck(TEXT("harpunla kıyıdan sala geçildi"), [this] { return Raft->IsOnDeck(Feet()); });
		}

		/** Filmde bakışı değiştirir: birinci şahıs da görünsün. */
		void AddFirstPerson()
		{
			if (IsFilm())
			{
				AddTap(EKeys::C, TEXT("C"));
				AddWait(0.5);
			}
		}

		void PlanFirst()
		{
			// L01: dümenle kapıya, dümensiz akıntıyla iki bariyerden bitişe.
			AddHarpoon();
			AddHelm();
			AddDrive(TEXT("L01 kapıya sür"), 90.0, { { -35000.0, -19900.0 }, { -28000.0, -20000.0 }, { -23400.0, -19900.0 } }, 0.5);
			AddGive<ARaftRudder>(0, TEXT("dümen"));
			AddDrift(TEXT("L01 akıntıyla git"), 240.0, [this] { return Gate(0)->GetState().bDone; });
			AddDone(0);
		}

		void PlanSecond()
		{
			// L02: motoru verir, yan akıntıyı frende bekler.
			AddHelm();
			AddFirstPerson();
			AddDrive(TEXT("L02 havuzu geç"), 120.0, { { -4400.0, -21100.0 }, { -2800.0, -21700.0 }, { -1000.0, -21600.0 }, { 900.0, -21350.0 }, { 2500.0, -20800.0 }, { 4200.0, -19900.0 } }, 0.5, 300.0);
			AddFirstPerson();
			AddGive<ARaftMotor>(1, TEXT("motor"));
			AddDrift(TEXT("L02 kavşağa kadar"), 60.0, [this] { return AtX(9600.0); });
			Add(TEXT("L02 yan akıntı durana kadar frende"), 60.0, [this]
			{
				Brake(true);
				const double Flow = SideFlow();
				bSawFlow = StepTime < 0.1 ? false : bSawFlow || Flow > 0.9;
				return bSawFlow && Flow < 0.05;
			});
			Add(TEXT("L02 freni bırak"), 5.0, [this] { Brake(false); const ARaftBrake* Lever = Raft->FindModule<ARaftBrake>(); return !Lever->IsPulled() && !Down.Contains(EKeys::LeftShift); });
			AddDrift(TEXT("L02 kavşağı geç"), 90.0, [this] { return Gate(1)->GetState().bDone; });
			AddDone(1);
		}

		void PlanThird()
		{
			// L03: freni verir, kanyonu frensiz geçer.
			AddHelm();
			AddDrive(TEXT("L03 kapıya sür"), 60.0, { { 17000.0, -20000.0 }, { 21800.0, -19900.0 } }, 0.5, 300.0);
			AddGive<ARaftBrake>(2, TEXT("fren"));
			AddCheck(TEXT("L03 vinç, çapa: kapı tam açık"), [this] { return Gate(2)->GetOpenness() >= 1.f; });
			AddDrive(TEXT("L03 kanyona gir"), 30.0, { { 23000.0, -19700.0 }, { 25200.0, -19850.0 }, { 26500.0, -19750.0 } }, 0.5);
			AddCheckpoint(2);
			AddDrive(TEXT("L03 kanyon"), 90.0, { { 23000.0, -19700.0 }, { 25200.0, -19850.0 }, { 26500.0, -19750.0 }, { 27500.0, -20000.0 }, { 28500.0, -20250.0 },
				{ 29500.0, -20000.0 }, { 30500.0, -19750.0 }, { 31800.0, -19900.0 }, { 33000.0, -20000.0 }, { 34500.0, -20000.0 } }, 0.55, 200.0);
			AddDone(2);
		}

		void PlanFourth()
		{
			// L04: uzun fırtınalı yol, bataryayı verir, ışıksız doğru kolu bulur.
			AddHelm();
			AddDrive(TEXT("L04 uzun yol"), 120.0, { { 34000.0, -20000.0 }, { 43000.0, -20000.0 }, { 49300.0, -19900.0 } }, 0.8, 500.0);
			AddGive<ARaftBattery>(3, TEXT("batarya"));
			AddCheck(TEXT("L04 jeneratör, kapı: tam açık"), [this] { return Gate(3)->GetOpenness() >= 1.f; });
			const TArray<FVector2D> Branch = { { 51000.0, -19500.0 }, { 52800.0, -19500.0 }, { 54500.0, -18300.0 }, { 56500.0, -18000.0 }, { 58500.0, -18200.0 }, { 60000.0, -18500.0 } };
			AddDrive(TEXT("L04 kola gir"), 30.0, { { 51000.0, -19500.0 }, { 52800.0, -19500.0 }, { 54500.0, -18300.0 } }, 0.5);
			AddCheckpoint(3);
			AddDrive(TEXT("L04 doğru kol"), 90.0, Branch, 0.6, 200.0);
			Add(TEXT("L04 kapısı tamamlansın"), 20.0, [this] { Gas(0.3); Steer(0.0); return Gate(3)->GetState().bDone || Hud->GetPhase() == EPhase::Finished; });
			AddDone(3);
		}

		void PlanEnd()
		{
			AddHelm();
			AddDrive(TEXT("fenere sür"), 60.0, { { 60000.0, -18500.0 }, { 63000.0, -17600.0 }, { 65259.0, -15900.0 } }, 0.5, 900.0);

			// Final: yazı, kararma, ana menü.
			Add(TEXT("bitiş yazısı"), 15.0, [this] { return Hud->GetPhase() == EPhase::Finished && Hud->GetFinishTime() > 3.5f; });
			AddCheck(TEXT("bitiş tetiklendi"), [this] { return Hud->GetPhase() == EPhase::Finished; });
			Add(TEXT("bitiş görüntüsü"), 1.0, [this] { Shot(TEXT("bitis")); return true; });
			Add(TEXT("kararma"), 8.0, [this] { return Hud->GetPhase() != EPhase::Finished || Hud->GetFinishTime() > 8.f; });
			Add(TEXT("kararma görüntüsü"), 1.0, [this] { Shot(TEXT("kararma")); return true; });
			Add(TEXT("ana menüye dönüş"), 60.0, [this] { return Hud->GetPhase() == EPhase::Menu && StepTime > 2.0; });
			AddCheck(TEXT("ana menüye dönüldü, sal limanda"), [this] { return Hud->GetPhase() == EPhase::Menu && Raft->GetDeckLocation().X < -30000.0; });
			Add(TEXT("menü görüntüsü"), 1.0, [this] { Shot(TEXT("menu_son")); return true; });
			AddWait(1.5);
		}

		/** Ayarlar > Görüntü > Kalite: istenen düzeye kadar D'ye basar. */
		void PlanVideo()
		{
			const auto Go = [this](int32 Times)
			{
				for (int32 Index = 0; Index < Times; ++Index)
				{
					AddTap(EKeys::S, TEXT("S"));
					AddWait(0.1);
				}
				AddTap(EKeys::Enter, TEXT("Enter"));
				AddWait(0.5);
			};
			Go(2);
			Go(3);
			AddTap(EKeys::S, TEXT("S"));
			AddTap(EKeys::S, TEXT("S"));
			for (int32 Press = 0; Press < 4; ++Press)
			{
				Add(TEXT("D ile kalite"), 3.0, [this] { return GetLevel() == Quality || Tap(EKeys::D); });
				AddWait(0.1);
			}
			AddWait(3.0);
			AddCheck(TEXT("kalite menüden seçildi"), [this] { return GIsEditor || GetLevel() == Quality; });
			Add(TEXT("görüntü sayfası"), 1.0, [this]
			{
				const UGameUserSettings& Video = *GEngine->GetGameUserSettings();
				Say(FString::Printf(TEXT("kalite %d, çözünürlük %d x %d, tam ekran %d"), GetLevel(), Video.GetScreenResolution().X, Video.GetScreenResolution().Y, int32(Video.GetFullscreenMode())));
				Shot(TEXT("goruntu"));
				return true;
			});
			AddTap(EKeys::Escape, TEXT("Esc"));
			AddWait(0.5);
			AddTap(EKeys::Escape, TEXT("Esc"));
			AddWait(0.5);
			AddTap(EKeys::W, TEXT("W"));
			AddWait(0.1);
			AddTap(EKeys::W, TEXT("W"));
			AddWait(0.1);
		}

		int32 GetLevel() const { return GEngine->GetGameUserSettings()->GetShadowQuality(); }

		/** Kesik akan yan akıntının ortasındaki gücü, 0..1. */
		double SideFlow() const
		{
			for (TActorIterator<ACurrentZone> It(World); It; ++It)
			{
				if (It->IsIntermittent())
				{
					return It->GetWeight(It->GetActorLocation());
				}
			}
			return 0.0;
		}

		// --- Akış ---

		bool Tick(float RealDelta)
		{
			if (!Bind())
			{
				Down.Reset();
				return true;
			}
			// Oyun hızlandırılmışsa (slomo) süreler de oyunun saatiyle ölçülür.
			const float DeltaSeconds = World->IsPaused() ? RealDelta : World->GetDeltaSeconds();
			Clock += DeltaSeconds;
			Measure(DeltaSeconds);
			if (Current >= Steps.Num())
			{
				Finish();
				return false;
			}
			const FStep& Step = Steps[Current];
			if (IsFilm() && StepTime == 0.0 && Step.Name != TEXT("bekle"))
			{
				Say(FString::Printf(TEXT("FİLM kare %d: %s"), RaftFilm::GetFrame(), *Step.Name)); // Kurguda sahne bulmak için.
			}
			bLooked = false;
			const bool bDone = Step.Run();
			if (IsFilm() && !bLooked)
			{
				LookRate *= FMath::Exp(-7.0 * DeltaSeconds); // Fare bırakılınca bakış yumuşakça durur.
				if (LookRate.Size() > 0.5 && Hud->GetPhase() == EPhase::Playing)
				{
					Player->SetControlRotation(Player->GetControlRotation() + FRotator(LookRate.Y * DeltaSeconds, LookRate.X * DeltaSeconds, 0.0));
				}
			}
			StepTime += DeltaSeconds;
			if (!bDone && StepTime < Step.Limit)
			{
				return true;
			}
			if (!bDone)
			{
				++Failures;
				const FVector Deck = Raft->GetDeckLocation();
				Say(FString::Printf(TEXT("KALDI (süre doldu): %s; sal %.0f %.0f, oyuncu %.0f %.0f %.0f"), *Step.Name, Deck.X, Deck.Y, Feet().X, Feet().Y, Feet().Z));
				Shot(TEXT("kaldi"));
				if (Hud->GetPhase() == EPhase::Menu && Current + 1 < Steps.Num())
				{
					Say(TEXT("menüden çıkılamadı, tur durdu (fare menünün üstünde olabilir)"));
					Current = Steps.Num();
				}
			}
			else if (StepTime > 3.0)
			{
				Say(FString::Printf(TEXT("%s: %.1f sn, sal %.0f %.0f"), *Step.Name, StepTime, Raft->GetDeckLocation().X, Raft->GetDeckLocation().Y));
			}
			ReleaseAll();
			Current = FMath::Min(Current + 1, Steps.Num());
			StepTime = 0.0;
			TapStart = -1.0;
			WalkCheck = 0.0;
			Progress = -1.0e6;
			ProgressTime = 0.0;
			BackUntil = 0.0;
			BrakeTime = -1.0;
			return true;
		}

		void Measure(float DeltaSeconds)
		{
			const EPhase Phase = Hud->GetPhase();
			const AStormZone* Storm = Find<AStormZone>();
			const float Strength = Storm ? Storm->GetStrength() : 0.f;
			const TCHAR* Part = Phase == EPhase::Menu ? TEXT("menü") : Phase != EPhase::Playing ? TEXT("diğer") : Strength > 0.9f ? TEXT("fırtına") : TEXT("açık hava");
			Frames.FindOrAdd(Part).Times.Add(FApp::GetDeltaTime() * 1000.f);

			// Denize düşme ve kurtarma dalgası, oyuncunun yaşayacağı aksamalardır.
			const bool bWet = Phase == EPhase::Playing && Feet().Z < Raft->GetDeckLocation().Z - 60.0;
			Falls += bWet && !bWasWet;
			if (bWet && !bWasWet)
			{
				Say(FString::Printf(TEXT("DENİZE DÜŞTÜ %.0f %.0f, adım %s"), Feet().X, Feet().Y, *Steps[FMath::Min(Current, Steps.Num() - 1)].Name));
			}
			bWasWet = bWet;
			const ARescueWave* Wave = Find<ARescueWave>();
			const bool bWave = Wave && Wave->IsRolling();
			Waves += bWave && !bWasWave;
			bWasWave = bWave;

			if (Phase == EPhase::Playing && Clock - LastShot > 12.0)
			{
				Shot(TEXT("yol"));
			}
		}

		void Shot(const FString& Name)
		{
			LastShot = Clock;
			if (IsFilm())
			{
				return;
			}
			FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("%03d_%s.png"), ++Shots, *Name), /*bInShowUI=*/true, /*bAddFilenameSuffix=*/false);
		}

		void Finish()
		{
			for (TPair<FString, FFrames>& Part : Frames)
			{
				TArray<float>& Times = Part.Value.Times;
				Times.Sort();
				double Sum = 0.0;
				for (const float Time : Times)
				{
					Sum += Time;
				}
				const float Slow = Times[FMath::Min(Times.Num() - 1, FMath::FloorToInt(Times.Num() * 0.99f))];
				Say(FString::Printf(TEXT("FPS %s: ortalama %.0f, yüzde 1 en yavaş %.0f, kare %d"), *Part.Key, 1000.0 * Times.Num() / Sum, 1000.f / Slow, Times.Num()));
			}
			Say(FString::Printf(TEXT("SONUÇ kalan %d, takılma %d, denize düşme %d, kurtarma dalgası %d, zıplama %d, süre %.0f sn"), Failures, Stuck, Falls, Waves, Jumps, Clock));
			Say(TEXT("BİTTİ"));
			if (IsFilm())
			{
				RaftFilm::Stop();
				FPlatformMisc::RequestExit(false);
			}
		}

		/** Bu bölüm numarası yalnız harpunu dener. */
		static constexpr int32 HarpoonOnly = 6;

		int32 Quality = INDEX_NONE;
		int32 Section = 1;
		FString Film;
		FVector2D LookRate = FVector2D::ZeroVector;
		bool bLooked = false;
		FString Folder;
		FTSTicker::FDelegateHandle Ticker;

		UWorld* World = nullptr;
		APlayerController* Player = nullptr;
		ARaftDashHUD* Hud = nullptr;
		ARaftCharacter* Hero = nullptr;
		AOceanDriftPlank* Raft = nullptr;
		TArray<TWeakObjectPtr<ARaftGate>> Gates;

		TArray<FStep> Steps;
		int32 Current = 0;
		double Clock = 0.0;
		double StepTime = 0.0;
		TSet<FKey> Down;
		double TapStart = -1.0;
		double WalkCheck = 0.0;
		FVector WalkSpot = FVector::ZeroVector;
		double Progress = -1.0e6;
		double ProgressTime = 0.0;
		double BackUntil = 0.0;
		double BrakeTime = -1.0;
		FVector2D DriftSpot = FVector2D::ZeroVector;
		bool bSawFlow = false;
		bool bShotOpening = false;
		int32 Restores = 0;

		TMap<FString, FFrames> Frames;
		FVector HarpoonGoal = FVector::ZeroVector;
		FVector HarpoonStart = FVector::ZeroVector;
		double HarpoonDrift = 0.0;
		bool bNoRock = false;
		bool bHooked = false;
		int32 Throws = 0;

		int32 Failures = 0;
		int32 Stuck = 0;
		int32 Falls = 0;
		int32 Waves = 0;
		int32 Jumps = 0;
		int32 Shots = 0;
		double LastShot = 0.0;
		double LastTrace = 0.0;
		bool bWasWet = false;
		bool bWasWave = false;
	};

	TUniquePtr<FRaftTour> Tour;

	FAutoConsoleCommand TourCommand(TEXT("Raft.Tur"), TEXT("Oyunu menüden fenere tuşlarla oynar. İsteğe bağlı: menüden seçilecek kalite (0-3)."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			Tour = MakeUnique<FRaftTour>(Args.IsEmpty() ? INDEX_NONE : FCString::Atoi(*Args[0]), Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1, Args.Num() > 2 ? Args[2] : FString());
		}));
}

#endif

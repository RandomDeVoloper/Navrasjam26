#include "RaftSettings.h"

#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "Scalability.h"

void URaftSettings::ApplyVolume(const UWorld& World) const
{
	if (FAudioDeviceHandle Device = World.GetAudioDevice())
	{
		Device->SetTransientPrimaryVolume(Volume);
	}
}

void URaftSettings::ChooseQuality()
{
	UGameUserSettings* Video = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (bQualityChosen || GIsEditor || !Video)
	{
		return;
	}
	// En üst düzey güçlü kartı da zorlar; onu oyuncu isterse menüden açar.
	constexpr int32 HighestAutomatic = 2;
	const int32 Level = FMath::Clamp(Scalability::BenchmarkQualityLevels().GetMinQualityLevel(), 0, HighestAutomatic);
	Video->SetOverallScalabilityLevel(Level);
	Video->SetScreenResolution(Video->GetDesktopResolution()); // Motorun varsayılanı 1280 x 720, büyük ekranda bulanık durur.
	Video->SetFullscreenMode(EWindowMode::WindowedFullscreen);
	Video->ApplySettings(/*bCheckForCommandLineOverrides=*/true);
	bQualityChosen = true;
	SaveConfig();
}

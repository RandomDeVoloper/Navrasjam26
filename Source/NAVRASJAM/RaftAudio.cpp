#include "RaftAudio.h"

#include "Components/AudioComponent.h"
#include "GameFramework/Actor.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

USoundBase* RaftAudio::Load(const TCHAR* Name)
{
	return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/CtrlDrift/Audio/Mekanik/%s.%s"), Name, Name));
}

USoundAttenuation* RaftAudio::LoadRange()
{
	return LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Audio/Mix/ATT_SFX_Default.ATT_SFX_Default"));
}

UAudioComponent* RaftAudio::AddSound(AActor& Owner, USceneComponent* Parent, const TCHAR* ComponentName, const TCHAR* SoundName)
{
	UAudioComponent* Sound = Owner.CreateDefaultSubobject<UAudioComponent>(ComponentName);
	Sound->SetupAttachment(Parent);
	Sound->SetSound(Load(SoundName));
	Sound->AttenuationSettings = LoadRange();
	Sound->bAutoActivate = false;
	return Sound;
}

void RaftAudio::Loop(UAudioComponent& Sound, float Volume)
{
	if (Volume <= 0.01f)
	{
		if (Sound.IsPlaying())
		{
			Sound.Stop();
		}
		return;
	}
	if (!Sound.IsPlaying())
	{
		Sound.Play();
	}
	Sound.SetVolumeMultiplier(Volume);
}

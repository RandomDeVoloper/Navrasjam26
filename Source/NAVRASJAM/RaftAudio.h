#pragma once

#include "CoreMinimal.h"

class UAudioComponent;
class USceneComponent;
class USoundAttenuation;
class USoundBase;

/** Mekanik seslerin yapıcılarda kullanılan ortak yükleyicileri. Sesleri SourceArt/Ses/build_ses.py üretir. */
namespace RaftAudio
{
	/** /Game/CtrlDrift/Audio/Mekanik altındaki ses. */
	USoundBase* Load(const TCHAR* Name);

	/** Efektlerin uzaklıkla kısılma ayarı. */
	USoundAttenuation* LoadRange();

	/** Yapıcıda, kendiliğinden başlamayan ses bileşeni ekler. */
	UAudioComponent* AddSound(AActor& Owner, USceneComponent* Parent, const TCHAR* ComponentName, const TCHAR* SoundName);

	/** Döngüyü istenen ses düzeyinde çalar; 0 olunca durdurur. */
	void Loop(UAudioComponent& Sound, float Volume);
}

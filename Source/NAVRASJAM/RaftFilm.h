#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

/**
 * Oyunu kare kare videoya yazar. Oyun sabit adımla çalıştırılınca (-UseFixedTimeStep -FPS=60 -DeterministicAudio)
 * bilgisayar ne kadar yavaş olursa olsun kare atlanmaz ve ses görüntüyle örtüşür.
 */
namespace RaftFilm
{
	/** Kaydı başlatır: <Folder>/<Name>.mkv ve <Name>.f32 (iki kanal, 48 kHz ham ses). */
	void Start(const UWorld& World, const FString& Folder, const FString& Name);
	void Stop();
	bool IsOn();

	/** Kayda yazılan kare sayısı. */
	int32 GetFrame();
}

#endif

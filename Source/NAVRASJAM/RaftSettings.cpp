#include "RaftSettings.h"

#include "AudioDevice.h"
#include "Engine/World.h"

void URaftSettings::ApplyVolume(const UWorld& World) const
{
	if (FAudioDeviceHandle Device = World.GetAudioDevice())
	{
		Device->SetTransientPrimaryVolume(Volume);
	}
}

#pragma once

#include "CoreMinimal.h"

class UWaterBodyComponent;

/** Okyanus yüzeyini okuyan ortak araçlar. */
namespace OceanWater
{
	/** Haritadaki okyanus, yoksa null. */
	const UWaterBodyComponent* Find(const UWorld& World);

	/** Bu noktadaki su yüksekliği, dalgalar dahil. Okunamazsa boş döner. */
	TOptional<double> GetHeight(const UWaterBodyComponent& Water, const FVector& Location);
}

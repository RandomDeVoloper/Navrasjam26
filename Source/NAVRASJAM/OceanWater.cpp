#include "OceanWater.h"

#include "EngineUtils.h"
#include "WaterBodyComponent.h"
#include "WaterBodyOceanActor.h"
#include "WaterBodyTypes.h"

const UWaterBodyComponent* OceanWater::Find(const UWorld& World)
{
	for (TActorIterator<AWaterBodyOcean> It(&World); It; ++It)
	{
		return It->GetWaterBodyComponent();
	}
	return nullptr;
}

TOptional<double> OceanWater::GetHeight(const UWaterBodyComponent& Water, const FVector& Location)
{
	const auto Query = Water.TryQueryWaterInfoClosestToWorldLocation(Location,
		EWaterBodyQueryFlags::ComputeLocation | EWaterBodyQueryFlags::ComputeDepth | EWaterBodyQueryFlags::IncludeWaves);
	return Query.HasValue() ? TOptional<double>(Query.GetValue().GetWaterSurfaceLocation().Z) : TOptional<double>();
}

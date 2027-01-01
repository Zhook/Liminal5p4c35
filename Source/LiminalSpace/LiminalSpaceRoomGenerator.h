#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LiminalSpaceRoomGenerator.generated.h"

/**
 * Procedural building generator (Seed & Grow per floor, 10/20 cm walls, alternating solid stairs).
 * Moved from the Blueprint graph BP_WorldDoor.GenerateLocalBuildingJson into C++.
 */
UCLASS()
class LIMINALSPACE_API ULiminalSpaceRoomGenerator : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Generates the building JSON for the local procedural generator.
	 * @param WidthM        building width along Y in meters (quantized to 30 cm, clamped to 3 m .. min(10 m, WorldGridSize))
	 * @param DepthM        building depth along X in meters
	 * @param HeightM       building height along Z in meters
	 * @param DoorCount     number of extra WorldDoors (clamped to 2..8)
	 * @param WorldGridSize world grid cell size in meters (SG_GameSettings.world_grid_size, min 20 m)
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Liminal|Generation")
	static FString GenerateLocalBuildingJson(double WidthM, double DepthM, double HeightM, int32 DoorCount, double WorldGridSize);

	/**
	 * Same as GenerateLocalBuildingJson, but selects random surface materials from a theme in Content/Data/Themes/*.json (one theme per file).
	 * @param Theme theme name (key in "themes", e.g. "office"); falls back to default colors when the theme/lists are missing.
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Liminal|Generation")
	static FString GenerateLocalBuildingJsonForTheme(double WidthM, double DepthM, double HeightM, int32 DoorCount, double WorldGridSize, const FString& Theme);
};

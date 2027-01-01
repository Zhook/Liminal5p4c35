#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LiminalSpaceMeshCleaner.generated.h"

/**
 * Post-processes the axis-aligned quad soup of the procedural building buckets:
 *  - removes degenerate and duplicate coplanar quads;
 *  - clips/subtracts coplanar overlaps and fully covered parts;
 *  - merges the remaining visible parts on each plane into non-overlapping rectangles.
 * Non-axis-aligned quads (if any) are passed through unchanged.
 */
UCLASS()
class LIMINALSPACE_API ULiminalSpaceMeshCleaner : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Liminal|Generation")
	static void BeginSolidCollection();

	UFUNCTION(BlueprintCallable, Category = "Liminal|Generation")
	static void RecordSolidBox(double X0, double X1, double Y0, double Y1, double Z0, double Z1);

	UFUNCTION(BlueprintCallable, Category = "Liminal|Generation")
	static void EndSolidCollection();

	UFUNCTION(BlueprintCallable, Category = "Liminal|Generation")
	static void CleanAxisAlignedMesh(
		UPARAM(ref) TArray<FVector>& Vertices,
		UPARAM(ref) TArray<FVector>& Normals,
		UPARAM(ref) TArray<FVector2D>& UVs,
		UPARAM(ref) TArray<int32>& Triangles);
};

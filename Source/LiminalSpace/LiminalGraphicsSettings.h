#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LiminalGraphicsSettings.generated.h"

/**
 * Runtime graphics settings for hardware ray tracing (Lumen HWRT) and DLSS / TSR upscaling.
 * Ray tracing capability is compiled into the project (r.RayTracing=True in DefaultEngine.ini);
 * the setting toggles Lumen hardware ray tracing at runtime.
 * DLSS is applied when the NVIDIA NGX/DLSS UE plugin is loaded (its r.NGX.DLSS.* cvars exist);
 * otherwise the same quality modes drive built-in TSR temporal upscaling as a fallback.
 */
UCLASS()
class LIMINALSPACE_API ULiminalGraphicsSettings : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** True when the current RHI/GPU supports hardware ray tracing (DX12 + DXR). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Graphics")
	static bool IsRayTracingAvailable();

	/** True when the NVIDIA DLSS UE plugin is loaded and exposed its console variables. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Graphics")
	static bool IsDlssAvailable();

	/**
	 * Apply ray tracing and DLSS settings.
	 * DlssMode: 0 = Off, 1 = Auto, 2 = Quality, 3 = Balanced, 4 = Performance, 5 = Ultra Performance.
	 */
	UFUNCTION(BlueprintCallable, Category = "Graphics")
	static void ApplyGraphicsSettings(bool bRayTracing, int32 DlssMode);
};

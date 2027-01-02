#include "LiminalGraphicsSettings.h"

#include "HAL/IConsoleManager.h"
#include "RHIGlobals.h"
#include "UObject/Class.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	IConsoleVariable* FindGraphicsCVar(const TCHAR* Name)
	{
		return IConsoleManager::Get().FindConsoleVariable(Name);
	}

	void SetGraphicsIntCVar(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* CVar = FindGraphicsCVar(Name))
		{
			// GameOverride has higher priority than r.* project settings from DefaultEngine.ini
			CVar->Set(Value, ECVF_SetByGameOverride);
		}
	}

	void SetGraphicsFloatCVar(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* CVar = FindGraphicsCVar(Name))
		{
			// GameOverride has higher priority than r.* project settings from DefaultEngine.ini
			CVar->Set(Value, ECVF_SetByGameOverride);
		}
	}

	/** Class of the optional NVIDIA DLSS Blueprint plugin (DLSSBlueprint module). */
	UClass* FindDlssLibraryClass()
	{
		return FindObject<UClass>(nullptr, TEXT("/Script/DLSSBlueprint.DLSSLibrary"));
	}

	UFunction* FindDlssFunction(UClass* LibraryClass, const TCHAR* FunctionName)
	{
		return LibraryClass ? LibraryClass->FindFunctionByName(FName(FunctionName)) : nullptr;
	}

	/** Calls UDLSSLibrary::EnableDLSS(bool) from the optional NVIDIA plugin via reflection. */
	bool CallDlssEnable(UClass* LibraryClass, bool bEnabled)
	{
		UFunction* Function = FindDlssFunction(LibraryClass, TEXT("EnableDLSS"));
		UObject* Target = LibraryClass ? LibraryClass->GetDefaultObject() : nullptr;
		if (!Function || !Target)
		{
			return false;
		}

		uint8 BoolParam = bEnabled ? 1 : 0;
		Target->ProcessEvent(Function, &BoolParam);
		return true;
	}

	/** Calls a parameterless UDLSSLibrary bool function (e.g. IsDLSSSupported) via reflection. */
	bool CallDlssBoolFunction(UClass* LibraryClass, const TCHAR* FunctionName)
	{
		UFunction* Function = FindDlssFunction(LibraryClass, FunctionName);
		UObject* Target = LibraryClass ? LibraryClass->GetDefaultObject() : nullptr;
		if (!Function || !Target)
		{
			return false;
		}

		uint8 ReturnValue = 0;
		Target->ProcessEvent(Function, &ReturnValue);
		return ReturnValue != 0;
	}

	/** Screen percentage used for each DLSS quality preset (and for the TSR fallback). */
	float DlssScreenPercentage(int32 DlssMode)
	{
		switch (DlssMode)
		{
		case 1: return 66.7f; // Auto
		case 2: return 66.7f; // Quality
		case 3: return 58.0f; // Balanced
		case 4: return 50.0f; // Performance
		case 5: return 33.3f; // Ultra Performance
		default: return 100.0f; // Off
		}
	}
}

bool ULiminalGraphicsSettings::IsRayTracingAvailable()
{
	return GRHISupportsRayTracing && GRHISupportsRayTracingShaders;
}

bool ULiminalGraphicsSettings::IsDlssAvailable()
{
	UClass* LibraryClass = FindDlssLibraryClass();
	if (LibraryClass == nullptr
		|| FindDlssFunction(LibraryClass, TEXT("EnableDLSS")) == nullptr
		|| FindGraphicsCVar(TEXT("r.NGX.DLSS.Enable")) == nullptr)
	{
		return false;
	}

	// The plugin reports false on non-RTX GPUs, outdated drivers or unsupported OS.
	if (FindDlssFunction(LibraryClass, TEXT("IsDLSSSupported")) != nullptr)
	{
		return CallDlssBoolFunction(LibraryClass, TEXT("IsDLSSSupported"));
	}
	return true;
}

void ULiminalGraphicsSettings::ApplyGraphicsSettings(bool bRayTracing, int32 DlssMode)
{
	const bool bUseRayTracing = bRayTracing && IsRayTracingAvailable();

	// r.RayTracing itself is read-only after startup (enabled in DefaultEngine.ini);
	// toggle Lumen hardware ray tracing and all ray traced effects at runtime.
	SetGraphicsIntCVar(TEXT("r.Lumen.HardwareRayTracing"), bUseRayTracing ? 1 : 0);
	SetGraphicsIntCVar(TEXT("r.RayTracing.ForceAllRayTracingEffects"), bUseRayTracing ? -1 : 0);

	const int32 Mode = FMath::Clamp(DlssMode, 0, 5);
	const bool bDlssAvailable = IsDlssAvailable();

	bool bDlssActive = false;
	if (bDlssAvailable)
	{
		UClass* LibraryClass = FindDlssLibraryClass();
		if (Mode > 0)
		{
			bDlssActive = CallDlssEnable(LibraryClass, true);
		}
		else
		{
			CallDlssEnable(LibraryClass, false);
		}

		if (IConsoleVariable* DlssEnable = FindGraphicsCVar(TEXT("r.NGX.DLSS.Enable")))
		{
			DlssEnable->Set(bDlssActive ? 1 : 0, ECVF_SetByGameOverride);
		}
	}

	// TSR is the temporal upscaler that the NVIDIA DLSS plugin replaces when active.
	// Without the plugin the same quality modes drive built-in TSR at matching screen percentages.
	SetGraphicsIntCVar(TEXT("r.AntiAliasingMethod"), 4);
	float ScreenPercentage = DlssScreenPercentage(Mode);
	if (!bDlssActive && ScreenPercentage < 50.0f)
	{
		// TSR does not go below 50% render resolution
		ScreenPercentage = 50.0f;
	}
	SetGraphicsFloatCVar(TEXT("r.ScreenPercentage"), ScreenPercentage);
}

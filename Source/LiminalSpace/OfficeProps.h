#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OfficeProps.generated.h"

class UStaticMeshComponent;
class URectLightComponent;
class UMaterialInstanceDynamic;

/**
 * Base actor for simple two-color recolorable office furniture (chair, table, shelf).
 * Material slot 0 = PrimaryColor, material slot 1 = SecondaryColor (both use M_OfficeFurniture with a "Color" vector parameter).
 */
UCLASS(Blueprintable)
class LIMINALSPACE_API AOfficeFurnitureActor : public AActor
{
	GENERATED_BODY()

public:
	AOfficeFurnitureActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Office Furniture")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** Static mesh asset to display (set per Blueprint subclass). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Office Furniture")
	TObjectPtr<UStaticMesh> MeshAsset;

	/** Color for material slot 0 (seat/tabletop/shelves). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Office Furniture")
	FLinearColor PrimaryColor;

	/** Color for material slot 1 (frame/legs/side panels). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Office Furniture")
	FLinearColor SecondaryColor;

	/** Mass of the simulated rigid body in kilograms. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Office Furniture", meta = (ClampMin = "0.1"))
	float PhysicsMassKg = 10.0f;

	/** Simulate rigid-body physics at BeginPlay so furniture can be pushed and knocked over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Office Furniture")
	bool bSimulatePhysics = true;

	/** Enables rigid-body simulation on MeshComponent (collision, mass and damping). */
	UFUNCTION(BlueprintCallable, Category = "Office Furniture")
	void EnableFurniturePhysics();

	/** Runtime recolor: sets both colors and updates the dynamic material instances. */
	UFUNCTION(BlueprintCallable, Category = "Office Furniture")
	void SetFurnitureColors(FLinearColor NewPrimaryColor, FLinearColor NewSecondaryColor);

	/** Applies PrimaryColor/SecondaryColor to slot 0 and slot 1 via dynamic material instances. */
	UFUNCTION(BlueprintCallable, Category = "Office Furniture")
	void RefreshColors();

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PrimaryMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SecondaryMID;
};

/**
 * Office ceiling light: a square matte glowing panel (emissive diffuser + frame) with a RectLight underneath.
 */
UCLASS(Blueprintable)
class LIMINALSPACE_API AOfficeCeilingLightActor : public AActor
{
	GENERATED_BODY()

public:
	AOfficeCeilingLightActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Office Light")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Office Light")
	TObjectPtr<URectLightComponent> RectLightComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Office Light")
	TObjectPtr<UStaticMesh> MeshAsset;

	/** Color of the glowing panel and the emitted light. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Office Light")
	FLinearColor PanelColor;

	/** Emissive multiplier for the panel material. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Office Light", meta = (ClampMin = "0.0"))
	float PanelEmissiveStrength;

	/** Color of the frame (uses M_OfficeFurniture "Color" parameter). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Office Light")
	FLinearColor FrameColor;

	/** RectLight intensity in lumens. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Office Light", meta = (ClampMin = "0.0"))
	float LightIntensity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Office Light", meta = (ClampMin = "0.0"))
	float LightAttenuationRadius;

	/** Runtime control: panel color, emissive strength and RectLight intensity. */
	UFUNCTION(BlueprintCallable, Category = "Office Light")
	void SetPanelSettings(FLinearColor NewPanelColor, float NewEmissiveStrength, float NewLightIntensity);

	UFUNCTION(BlueprintCallable, Category = "Office Light")
	void SetLightEnabled(bool bEnabled);

	UFUNCTION(BlueprintCallable, Category = "Office Light")
	void RefreshLight();

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PanelMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FrameMID;

	bool bLightEnabled = true;
};

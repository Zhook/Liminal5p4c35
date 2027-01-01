#include "OfficeProps.h"

#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Scene.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const TCHAR* GFurnitureMaterialPath = TEXT("/Game/Furniture/Materials/M_OfficeFurniture.M_OfficeFurniture");
	const TCHAR* GPanelMaterialPath = TEXT("/Game/Furniture/Materials/M_OfficeLightPanel.M_OfficeLightPanel");
}

AOfficeFurnitureActor::AOfficeFurnitureActor()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = MeshComponent;
	// Movable so MeshAsset can be assigned at runtime (SpawnActorFromClass) as well as in the editor
	MeshComponent->SetMobility(EComponentMobility::Movable);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionObjectType(ECC_WorldDynamic);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);

	PrimaryColor = FLinearColor(0.30f, 0.34f, 0.36f, 1.0f);
	SecondaryColor = FLinearColor(0.045f, 0.05f, 0.055f, 1.0f);
}

void AOfficeFurnitureActor::EnableFurniturePhysics()
{
	if (!MeshComponent)
	{
		return;
	}
	// physics needs a movable, fully colliding body; the static meshes carry box simple collision
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionObjectType(ECC_WorldDynamic);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);
	MeshComponent->SetSimulatePhysics(true);
	MeshComponent->SetEnableGravity(true);
	MeshComponent->SetMassOverrideInKg(NAME_None, FMath::Max(0.1f, PhysicsMassKg), true);
	// damping keeps pushed furniture from sliding/spinning forever and makes stacks settle
	MeshComponent->SetLinearDamping(0.5f);
	MeshComponent->SetAngularDamping(1.0f);
}

void AOfficeFurnitureActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (MeshAsset)
	{
		MeshComponent->SetStaticMesh(MeshAsset);
	}
	RefreshColors();
}

void AOfficeFurnitureActor::BeginPlay()
{
	Super::BeginPlay();
	if (MeshAsset)
	{
		MeshComponent->SetStaticMesh(MeshAsset);
	}
	RefreshColors();
	if (bSimulatePhysics)
	{
		EnableFurniturePhysics();
	}
}

void AOfficeFurnitureActor::RefreshColors()
{
	if (!MeshComponent)
	{
		return;
	}
	if (MeshAsset && MeshComponent->GetStaticMesh() != MeshAsset)
	{
		MeshComponent->SetStaticMesh(MeshAsset);
	}

	UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, GFurnitureMaterialPath);
	if (!BaseMat)
	{
		return;
	}

	if (!PrimaryMID)
	{
		PrimaryMID = UMaterialInstanceDynamic::Create(BaseMat, this);
	}
	if (!SecondaryMID)
	{
		SecondaryMID = UMaterialInstanceDynamic::Create(BaseMat, this);
	}

	if (PrimaryMID)
	{
		PrimaryMID->SetVectorParameterValue(TEXT("Color"), PrimaryColor);
		MeshComponent->SetMaterial(0, PrimaryMID);
	}
	if (SecondaryMID)
	{
		SecondaryMID->SetVectorParameterValue(TEXT("Color"), SecondaryColor);
		MeshComponent->SetMaterial(1, SecondaryMID);
	}
}

void AOfficeFurnitureActor::SetFurnitureColors(FLinearColor NewPrimaryColor, FLinearColor NewSecondaryColor)
{
	PrimaryColor = NewPrimaryColor;
	SecondaryColor = NewSecondaryColor;
	RefreshColors();
}

AOfficeCeilingLightActor::AOfficeCeilingLightActor()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = MeshComponent;
	// Movable so MeshAsset can be assigned at runtime (SpawnActorFromClass) as well as in the editor
	MeshComponent->SetMobility(EComponentMobility::Movable);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionObjectType(ECC_WorldStatic);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);

	RectLightComponent = CreateDefaultSubobject<URectLightComponent>(TEXT("RectLight"));
	RectLightComponent->SetupAttachment(MeshComponent);
	RectLightComponent->SetRelativeLocation(FVector(0.0f, 0.0f, -12.0f));
	RectLightComponent->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	RectLightComponent->SetMobility(EComponentMobility::Movable);
	RectLightComponent->SourceWidth = 55.0f;
	RectLightComponent->SourceHeight = 55.0f;
	RectLightComponent->IntensityUnits = ELightUnits::Lumens;
	RectLightComponent->SetIntensity(1200.0f);
	RectLightComponent->SetAttenuationRadius(2000.0f);
	RectLightComponent->CastShadows = true;

	PanelColor = FLinearColor(1.0f, 0.93f, 0.82f, 1.0f);
	PanelEmissiveStrength = 8.0f;
	FrameColor = FLinearColor(0.72f, 0.73f, 0.75f, 1.0f);
	LightIntensity = 1200.0f;
	LightAttenuationRadius = 2000.0f;
	bLightEnabled = true;
}

void AOfficeCeilingLightActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (MeshAsset)
	{
		MeshComponent->SetStaticMesh(MeshAsset);
	}
	RefreshLight();
}

void AOfficeCeilingLightActor::BeginPlay()
{
	Super::BeginPlay();
	if (MeshAsset)
	{
		MeshComponent->SetStaticMesh(MeshAsset);
	}
	RefreshLight();
}

void AOfficeCeilingLightActor::RefreshLight()
{
	if (!MeshComponent)
	{
		return;
	}
	if (MeshAsset && MeshComponent->GetStaticMesh() != MeshAsset)
	{
		MeshComponent->SetStaticMesh(MeshAsset);
	}

	if (UMaterialInterface* PanelBase = LoadObject<UMaterialInterface>(nullptr, GPanelMaterialPath))
	{
		if (!PanelMID)
		{
			PanelMID = UMaterialInstanceDynamic::Create(PanelBase, this);
		}
		if (PanelMID)
		{
			PanelMID->SetVectorParameterValue(TEXT("EmissiveColor"), PanelColor);
			PanelMID->SetScalarParameterValue(TEXT("EmissiveStrength"), PanelEmissiveStrength);
			MeshComponent->SetMaterial(0, PanelMID);
		}
	}

	if (UMaterialInterface* FrameBase = LoadObject<UMaterialInterface>(nullptr, GFurnitureMaterialPath))
	{
		if (!FrameMID)
		{
			FrameMID = UMaterialInstanceDynamic::Create(FrameBase, this);
		}
		if (FrameMID)
		{
			FrameMID->SetVectorParameterValue(TEXT("Color"), FrameColor);
			MeshComponent->SetMaterial(1, FrameMID);
		}
	}

	if (RectLightComponent)
	{
		RectLightComponent->SetIntensity(LightIntensity);
		RectLightComponent->SetAttenuationRadius(LightAttenuationRadius);
		RectLightComponent->SetLightColor(PanelColor);
		RectLightComponent->SetVisibility(bLightEnabled);
	}
}

void AOfficeCeilingLightActor::SetPanelSettings(FLinearColor NewPanelColor, float NewEmissiveStrength, float NewLightIntensity)
{
	PanelColor = NewPanelColor;
	PanelEmissiveStrength = NewEmissiveStrength;
	LightIntensity = NewLightIntensity;
	RefreshLight();
}

void AOfficeCeilingLightActor::SetLightEnabled(bool bEnabled)
{
	bLightEnabled = bEnabled;
	if (RectLightComponent)
	{
		RectLightComponent->SetVisibility(bLightEnabled);
	}
}

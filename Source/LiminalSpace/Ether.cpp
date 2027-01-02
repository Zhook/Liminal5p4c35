#include "Ether.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectGlobals.h"

UEther::UEther()
{
	Mass = 90.0f;
	Density = 1.0f;
	Durability = 1.0f;
	Hardness = 1.0f;
	Flexibility = 1.0f;
	Life = 0.01f;
}

UEtherCharacterComponent::UEtherCharacterComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	BodyEther = CreateDefaultSubobject<UEther>(TEXT("BodyEther"));
}

void UEtherCharacterComponent::OnRegister()
{
	Super::OnRegister();
	EnsureDefaultPart();
}

void UEtherCharacterComponent::BeginPlay()
{
	Super::BeginPlay();
	EnsureDefaultPart();
}

void UEtherCharacterComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Catches direct list/field edits (e.g. Blueprint array nodes or changing a part's properties) as well.
	UpdateBodyEtherIfChanged();
}

uint64 UEtherCharacterComponent::ComputePartsSignature() const
{
	uint64 Hash = 1469598103934665603ull;
	auto Mix = [&Hash](uint64 Value)
	{
		Hash ^= Value;
		Hash *= 1099511628211ull;
	};
	auto MixFloat = [&Mix](float Value)
	{
		uint32 Bits = 0;
		FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
		Mix(static_cast<uint64>(Bits));
	};

	for (const UEther* Part : EtherParts)
	{
		Mix(static_cast<uint64>(reinterpret_cast<uintptr_t>(Part)));
		if (!Part)
		{
			continue;
		}
		MixFloat(Part->Mass);
		MixFloat(Part->Density);
		MixFloat(Part->Durability);
		MixFloat(Part->Hardness);
		MixFloat(Part->Flexibility);
		MixFloat(Part->Life);
	}
	return Hash;
}

void UEtherCharacterComponent::UpdateBodyEtherIfChanged()
{
	if (!BodyEther || ComputePartsSignature() != PartsSignature)
	{
		RecalculateBodyEther();
	}
}

void UEtherCharacterComponent::EnsureDefaultPart()
{
	if (EtherParts.Num() == 0)
	{
		UEther* DefaultPart = NewObject<UEther>(this, MakeUniqueObjectName(this, UEther::StaticClass(), TEXT("EtherPart")));
		EtherParts.Add(DefaultPart);
	}
	RecalculateBodyEther();
}

TArray<UEther*> UEtherCharacterComponent::GetEtherParts()
{
	if (EtherParts.Num() == 0)
	{
		EnsureDefaultPart();
	}
	else
	{
		UpdateBodyEtherIfChanged();
	}

	TArray<UEther*> Result;
	Result.Reserve(EtherParts.Num());
	for (UEther* Part : EtherParts)
	{
		if (IsValid(Part))
		{
			Result.Add(Part);
		}
	}
	if (Result.Num() == 0)
	{
		EnsureDefaultPart();
		for (UEther* Part : EtherParts)
		{
			if (IsValid(Part))
			{
				Result.Add(Part);
			}
		}
	}
	return Result;
}

UEther* UEtherCharacterComponent::GetBodyEther()
{
	UpdateBodyEtherIfChanged();
	if (!BodyEther)
	{
		BodyEther = NewObject<UEther>(this, MakeUniqueObjectName(this, UEther::StaticClass(), TEXT("BodyEther")));
		RecalculateBodyEther();
	}
	return BodyEther;
}

UEther* UEtherCharacterComponent::AddEtherPart()
{
	EnsureDefaultPart();
	UEther* NewPart = NewObject<UEther>(this, MakeUniqueObjectName(this, UEther::StaticClass(), TEXT("EtherPart")));
	EtherParts.Add(NewPart);
	RecalculateBodyEther();
	return NewPart;
}

bool UEtherCharacterComponent::RemoveEtherPart(UEther* Part)
{
	if (EtherParts.Remove(Part) > 0)
	{
		RecalculateBodyEther();
		return true;
	}
	return false;
}

bool UEtherCharacterComponent::RemoveEtherPartAt(int32 Index)
{
	if (EtherParts.IsValidIndex(Index))
	{
		EtherParts.RemoveAt(Index);
		RecalculateBodyEther();
		return true;
	}
	return false;
}

void UEtherCharacterComponent::ClearEtherParts()
{
	EtherParts.Reset();
	RecalculateBodyEther();
}

void UEtherCharacterComponent::RecalculateBodyEther()
{
	if (!BodyEther)
	{
		BodyEther = NewObject<UEther>(this, MakeUniqueObjectName(this, UEther::StaticClass(), TEXT("BodyEther")));
	}

	float TotalMass = 0.0f;
	float TotalSpecificVolume = 0.0f; // sum(Mass_i / Density_i)
	float TotalDurability = 0.0f;
	float TotalHardness = 0.0f;
	float TotalFlexibility = 0.0f;
	float TotalLife = 0.0f;

	for (const UEther* Part : EtherParts)
	{
		if (!IsValid(Part))
		{
			continue;
		}
		TotalMass += Part->Mass;
		if (Part->Density > KINDA_SMALL_NUMBER)
		{
			TotalSpecificVolume += Part->Mass / Part->Density;
		}
		TotalDurability += Part->Durability;
		TotalHardness += Part->Hardness;
		TotalFlexibility += Part->Flexibility;
		TotalLife += Part->Life;
	}

	BodyEther->Mass = TotalMass;
	BodyEther->Density = (TotalSpecificVolume > KINDA_SMALL_NUMBER) ? (TotalMass / TotalSpecificVolume) : 0.0f;
	BodyEther->Durability = TotalDurability;
	BodyEther->Hardness = TotalHardness;
	BodyEther->Flexibility = TotalFlexibility;
	BodyEther->Life = TotalLife;

	PartsSignature = ComputePartsSignature();
}

UEtherCharacterComponent* ULiminalEtherLibrary::GetPlayerEtherComponent(UObject* WorldContextObject)
{
	if (!WorldContextObject || !GEngine)
	{
		return nullptr;
	}

	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	if (!World)
	{
		return nullptr;
	}

	APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
	if (!Pawn)
	{
		return nullptr;
	}

	UEtherCharacterComponent* Component = Pawn->FindComponentByClass<UEtherCharacterComponent>();
	if (!Component)
	{
		// Fallback for pawns without the component added in Blueprint.
		Component = NewObject<UEtherCharacterComponent>(Pawn, TEXT("EtherCharacterComponent"));
		Component->RegisterComponent();
	}
	return Component;
}

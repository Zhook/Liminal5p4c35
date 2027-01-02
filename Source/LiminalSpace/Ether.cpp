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
	Strength = 1.0f;
	Hardness = 1.0f;
	Flexibility = 1.0f;
	Life = 0.01f;
}

UEtherCharacterComponent::UEtherCharacterComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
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

void UEtherCharacterComponent::EnsureDefaultPart()
{
	if (EtherParts.Num() == 0)
	{
		UEther* DefaultPart = NewObject<UEther>(this, MakeUniqueObjectName(this, UEther::StaticClass(), TEXT("EtherPart")));
		EtherParts.Add(DefaultPart);
	}
}

TArray<UEther*> UEtherCharacterComponent::GetEtherParts()
{
	EnsureDefaultPart();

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

UEther* UEtherCharacterComponent::AddEtherPart()
{
	EnsureDefaultPart();
	UEther* NewPart = NewObject<UEther>(this, MakeUniqueObjectName(this, UEther::StaticClass(), TEXT("EtherPart")));
	EtherParts.Add(NewPart);
	return NewPart;
}

void UEtherCharacterComponent::ClearEtherParts()
{
	EtherParts.Reset();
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

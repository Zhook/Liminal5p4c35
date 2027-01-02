#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UObject/Object.h"
#include "Ether.generated.h"

/** Ether part data object: six float characteristics. Defaults match the default character ether part. */
UCLASS(BlueprintType, Blueprintable)
class LIMINALSPACE_API UEther : public UObject
{
	GENERATED_BODY()

public:
	UEther();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	float Mass = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	float Density = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	float Strength = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	float Hardness = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	float Flexibility = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	float Life = 0.01f;
};

/**
 * Character-owned container of Ether parts. By default it holds one part
 * (Mass 90.0, Density 1.0, Strength 1.0, Hardness 1.0, Flexibility 1.0, Life 0.01).
 */
UCLASS(ClassGroup = (Liminal), meta = (BlueprintSpawnableComponent))
class LIMINALSPACE_API UEtherCharacterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEtherCharacterComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Instanced, Category = "Ether")
	TArray<TObjectPtr<UEther>> EtherParts;

	/** Creates the default ether part when the list is empty. */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	void EnsureDefaultPart();

	/** Returns valid ether parts (creates the default part first if needed). */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	TArray<UEther*> GetEtherParts();

	/** Adds a new ether part with default field values and returns it. */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	UEther* AddEtherPart();

	UFUNCTION(BlueprintCallable, Category = "Ether")
	void ClearEtherParts();

protected:
	virtual void OnRegister() override;
	virtual void BeginPlay() override;
};

/** Blueprint helpers for ether data access. */
UCLASS()
class LIMINALSPACE_API ULiminalEtherLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Finds (or lazily creates) the ether component on the local player pawn. */
	UFUNCTION(BlueprintCallable, Category = "Ether", meta = (WorldContext = "WorldContextObject"))
	static UEtherCharacterComponent* GetPlayerEtherComponent(UObject* WorldContextObject);
};

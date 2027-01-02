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
	float Durability = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	float Hardness = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	float Flexibility = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	float Life = 0.01f;
};

/**
 * Character-owned container of Ether parts. By default it holds one part
 * (Mass 90.0, Density 1.0, Durability 1.0, Hardness 1.0, Flexibility 1.0, Life 0.01).
 */
UCLASS(ClassGroup = (Liminal), meta = (BlueprintSpawnableComponent))
class LIMINALSPACE_API UEtherCharacterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEtherCharacterComponent();

	/** Character's Ether parts (the "Ether parts" list). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Instanced, Category = "Ether")
	TArray<TObjectPtr<UEther>> EtherParts;

	/** Stored composite "Body Ether" object; recalculated whenever EtherParts changes. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Instanced, Category = "Ether")
	TObjectPtr<UEther> BodyEther;

	/** Creates the default ether part when the list is empty and recalculates BodyEther. */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	void EnsureDefaultPart();

	/** Returns valid ether parts (creates the default part first if needed). */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	TArray<UEther*> GetEtherParts();

	/** Returns the stored composite Body Ether object (recalculates it first if EtherParts changed). */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	UEther* GetBodyEther();

	/** Adds a new ether part with default field values, recalculates BodyEther and returns the new part. */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	UEther* AddEtherPart();

	/** Removes the given ether part from the list and recalculates BodyEther. */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	bool RemoveEtherPart(UEther* Part);

	/** Removes the ether part at Index from the list and recalculates BodyEther. */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	bool RemoveEtherPartAt(int32 Index);

	/** Clears the ether parts list and recalculates BodyEther (zero values). */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	void ClearEtherParts();

	/**
	 * Recalculates the stored BodyEther from EtherParts:
	 * Mass/Durability/Hardness/Flexibility/Life are sums, Density is the composite body density
	 * rho = sum(Mass_i) / sum(Mass_i / Density_i).
	 */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	void RecalculateBodyEther();

protected:
	virtual void OnRegister() override;
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	uint64 PartsSignature = 0;

	uint64 ComputePartsSignature() const;
	void UpdateBodyEtherIfChanged();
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

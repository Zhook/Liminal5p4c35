#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ChairEnemy.generated.h"

class UBoxComponent;
class USkeletalMeshComponent;
class USkeletalMesh;
class UAnimSequence;
class UMaterialInstanceDynamic;

/** Animation states for the animated enemy office chair (skeletal mesh in /Game/Furniture/ChairEnemy). */
UENUM(BlueprintType)
enum class EChairEnemyAnimState : uint8
{
	Idle,
	Hop,
	Kick,
	Bash
};

/**
 * Enemy chair prototype: skeletal mesh + imported animations (Idle / Hop / Kick / Bash).
 * No health, damage, or AI yet: by default it plays a harmless demo loop (Idle -> Hop -> Kick -> Bash).
 * The skeletal animation only changes the mesh pose; the collision box stays at the actor origin.
 */
UCLASS(Blueprintable)
class LIMINALSPACE_API AChairEnemyActor : public AActor
{
	GENERATED_BODY()

public:
	AChairEnemyActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chair Enemy")
	TObjectPtr<USceneComponent> RootScene;

	/** Simple blocking box used for collisions/aim traces; stays at the actor transform while bones animate. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chair Enemy")
	TObjectPtr<UBoxComponent> CollisionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chair Enemy")
	TObjectPtr<USkeletalMeshComponent> MeshComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chair Enemy")
	TObjectPtr<USkeletalMesh> ChairMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chair Enemy")
	TObjectPtr<UAnimSequence> IdleAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chair Enemy")
	TObjectPtr<UAnimSequence> HopAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chair Enemy")
	TObjectPtr<UAnimSequence> KickAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chair Enemy")
	TObjectPtr<UAnimSequence> BashAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chair Enemy")
	FLinearColor PrimaryColor = FLinearColor(0.18f, 0.24f, 0.30f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chair Enemy")
	FLinearColor SecondaryColor = FLinearColor(0.04f, 0.04f, 0.045f, 1.0f);

	/** When true (default), cycles Idle -> Hop -> Kick -> Bash as a harmless visual demo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chair Enemy")
	bool bEnableDemoAnimationLoop = true;

	UPROPERTY(BlueprintReadOnly, Category = "Chair Enemy")
	EChairEnemyAnimState CurrentAnimationState = EChairEnemyAnimState::Idle;

	/** Plays one of the chair animations immediately (single-node animation mode). */
	UFUNCTION(BlueprintCallable, Category = "Chair Enemy")
	void PlayChairAnimation(EChairEnemyAnimState NewState);

	/** Applies PrimaryColor/SecondaryColor to material slots 0/1 via dynamic material instances. */
	UFUNCTION(BlueprintCallable, Category = "Chair Enemy")
	void RefreshChairColors();

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PrimaryMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SecondaryMID;

	float StateElapsed = 0.0f;
	float StateDuration = 2.0f;
};

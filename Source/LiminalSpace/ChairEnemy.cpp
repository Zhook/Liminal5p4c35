#include "ChairEnemy.h"

#include "Animation/AnimSequence.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AChairEnemyActor::AChairEnemyActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	RootComponent = RootScene;

	CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionBox"));
	CollisionBox->SetupAttachment(RootScene);
	CollisionBox->SetRelativeLocation(FVector(0.0f, 0.0f, 46.5f));
	CollisionBox->SetBoxExtent(FVector(24.0f, 24.0f, 46.5f));
	CollisionBox->SetCollisionProfileName(TEXT("BlockAll"));
	CollisionBox->SetCanEverAffectNavigation(false);

	MeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("MeshComponent"));
	MeshComponent->SetupAttachment(RootScene);
	MeshComponent->SetRelativeLocation(FVector::ZeroVector);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponent->SetGenerateOverlapEvents(false);
	MeshComponent->SetCastShadow(true);
	MeshComponent->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> ChairMeshFinder(TEXT("/Game/Furniture/ChairEnemy/SK_OfficeChairEnemy.SK_OfficeChairEnemy"));
	if (ChairMeshFinder.Succeeded())
	{
		ChairMesh = ChairMeshFinder.Object;
		MeshComponent->SetSkeletalMeshAsset(ChairMesh);
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleFinder(TEXT("/Game/Furniture/ChairEnemy/A_Chair_Idle.A_Chair_Idle"));
	if (IdleFinder.Succeeded())
	{
		IdleAnimation = IdleFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> HopFinder(TEXT("/Game/Furniture/ChairEnemy/A_Chair_Hop.A_Chair_Hop"));
	if (HopFinder.Succeeded())
	{
		HopAnimation = HopFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> KickFinder(TEXT("/Game/Furniture/ChairEnemy/A_Chair_Kick.A_Chair_Kick"));
	if (KickFinder.Succeeded())
	{
		KickAnimation = KickFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> BashFinder(TEXT("/Game/Furniture/ChairEnemy/A_Chair_Bash.A_Chair_Bash"));
	if (BashFinder.Succeeded())
	{
		BashAnimation = BashFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FurnitureMatFinder(TEXT("/Game/Furniture/Materials/M_OfficeFurniture.M_OfficeFurniture"));
	if (FurnitureMatFinder.Succeeded() && MeshComponent)
	{
		MeshComponent->SetMaterial(0, FurnitureMatFinder.Object);
		MeshComponent->SetMaterial(1, FurnitureMatFinder.Object);
	}
}

void AChairEnemyActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshChairColors();
}

void AChairEnemyActor::BeginPlay()
{
	Super::BeginPlay();

	if (MeshComponent)
	{
		MeshComponent->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	}
	RefreshChairColors();
	PlayChairAnimation(EChairEnemyAnimState::Idle);
}

void AChairEnemyActor::RefreshChairColors()
{
	if (!MeshComponent)
	{
		return;
	}

	if (!PrimaryMID)
	{
		PrimaryMID = MeshComponent->CreateDynamicMaterialInstance(0);
	}
	if (!SecondaryMID)
	{
		SecondaryMID = MeshComponent->CreateDynamicMaterialInstance(1);
	}

	if (PrimaryMID)
	{
		PrimaryMID->SetVectorParameterValue(TEXT("Color"), PrimaryColor);
	}
	if (SecondaryMID)
	{
		SecondaryMID->SetVectorParameterValue(TEXT("Color"), SecondaryColor);
	}
}

void AChairEnemyActor::PlayChairAnimation(EChairEnemyAnimState NewState)
{
	if (!MeshComponent)
	{
		return;
	}

	UAnimSequence* Sequence = nullptr;
	bool bLoop = false;
	switch (NewState)
	{
	case EChairEnemyAnimState::Idle:
		Sequence = IdleAnimation;
		bLoop = true;
		break;
	case EChairEnemyAnimState::Hop:
		Sequence = HopAnimation;
		bLoop = true;
		break;
	case EChairEnemyAnimState::Kick:
		Sequence = KickAnimation;
		bLoop = false;
		break;
	case EChairEnemyAnimState::Bash:
		Sequence = BashAnimation;
		bLoop = false;
		break;
	default:
		break;
	}

	CurrentAnimationState = NewState;
	StateElapsed = 0.0f;
	StateDuration = Sequence ? Sequence->GetPlayLength() : 1.0f;

	if (Sequence)
	{
		MeshComponent->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		MeshComponent->PlayAnimation(Sequence, bLoop);
	}
}

void AChairEnemyActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bEnableDemoAnimationLoop)
	{
		return;
	}

	StateElapsed += DeltaSeconds;
	// One-shot Kick/Bash stop on their last frame: keep a short hold before switching to the next state.
	const float HoldTime = (CurrentAnimationState == EChairEnemyAnimState::Idle) ? 0.0f : 0.6f;
	if (StateElapsed < StateDuration + HoldTime)
	{
		return;
	}

	switch (CurrentAnimationState)
	{
	case EChairEnemyAnimState::Idle:
		PlayChairAnimation(EChairEnemyAnimState::Hop);
		break;
	case EChairEnemyAnimState::Hop:
		PlayChairAnimation(EChairEnemyAnimState::Kick);
		break;
	case EChairEnemyAnimState::Kick:
		PlayChairAnimation(EChairEnemyAnimState::Bash);
		break;
	default:
		PlayChairAnimation(EChairEnemyAnimState::Idle);
		break;
	}
}

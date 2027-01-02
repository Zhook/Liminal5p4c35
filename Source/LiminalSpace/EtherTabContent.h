#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EtherTabContent.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class UVerticalBox;
class UEther;
class UEtherTabContentWidget;

/** Row widget for one Ether object in the Character tab list; reports hover to the tab content. */
UCLASS()
class LIMINALSPACE_API UEtherPartRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetupRow(int32 InPartIndex, const FText& InLabel, UEtherTabContentWidget* InOwnerTab);

	UFUNCTION()
	void HandleRowHovered();

	UFUNCTION()
	void HandleRowUnhovered();

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> RowButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> RowLabel;

private:
	int32 PartIndex = 0;
	TWeakObjectPtr<UEtherTabContentWidget> OwnerTab;
	bool bHoverBound = false;
};

/**
 * C++ base for WBP_CharacterTabContent: shows character Ether parts on the left and summed fields on the right.
 * Hovering a part row for TooltipDelay seconds (1 second by default) shows a tooltip with that part's field values.
 */
UCLASS(Blueprintable)
class LIMINALSPACE_API UEtherTabContentWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UEtherTabContentWidget(const FObjectInitializer& ObjectInitializer);

	/** Localized row/tooltip name prefix, e.g. "Ether part" / "Часть эфира". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	FText PartNamePrefix;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	FText FieldMassLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	FText FieldDensityLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	FText FieldStrengthLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	FText FieldHardnessLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	FText FieldFlexibilityLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether")
	FText FieldLifeLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ether", meta = (ClampMin = "0.1"))
	float TooltipDelay = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Ether")
	int32 HoveredPartIndex = -1;

	UPROPERTY(EditAnywhere, Category = "Ether")
	TSubclassOf<UEtherPartRowWidget> PartRowClass;

	/**
	 * Rebuilds the part list and refreshes the right-side field values from the player character's ether component.
	 * Mass/Strength/Hardness/Flexibility/Life are sums; Density is the composite body density:
	 * rho = sum(Mass_i) / sum(Mass_i / Density_i).
	 */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	void RefreshEtherUI();

	/** Cancels hover/tooltip state (used when closing or refreshing the tab). */
	UFUNCTION(BlueprintCallable, Category = "Ether")
	void ResetEtherTooltip();

	UFUNCTION(BlueprintCallable, Category = "Ether")
	void NotifyPartHovered(int32 InPartIndex);

	UFUNCTION(BlueprintCallable, Category = "Ether")
	void NotifyPartUnhovered(int32 InPartIndex);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> PartsRows;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UBorder> TooltipPanel;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> EtherTooltipText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SumMassValue;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SumDensityValue;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SumStrengthValue;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SumHardnessValue;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SumFlexibilityValue;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SumLifeValue;

private:
	float HoverElapsed = 0.0f;
	bool bTooltipPending = false;

	void HideTooltip();
	void ShowTooltip(int32 PartIndex, const TArray<UEther*>& Parts);
	static FString FormatEtherValue(float Value);
};

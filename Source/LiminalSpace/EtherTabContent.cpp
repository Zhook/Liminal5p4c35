#include "EtherTabContent.h"

#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Ether.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	FString FormatEtherNumber(float Value)
	{
		// Round to 3 decimals, keep at least one fractional digit: 90 -> "90.0", 1.05263 -> "1.053", 0.01 -> "0.01"
		const float Rounded = FMath::RoundToFloat(Value * 1000.0f) / 1000.0f;
		return FString::SanitizeFloat(Rounded, 1);
	}

	FText FormatEtherValueText(float Value)
	{
		return FText::FromString(FormatEtherNumber(Value));
	}
}

// ---------------------------------------------------------------- row widget

void UEtherPartRowWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (RowButton && !bHoverBound)
	{
		RowButton->OnHovered.AddDynamic(this, &UEtherPartRowWidget::HandleRowHovered);
		RowButton->OnUnhovered.AddDynamic(this, &UEtherPartRowWidget::HandleRowUnhovered);
		bHoverBound = true;
	}
}

void UEtherPartRowWidget::SetupRow(int32 InPartIndex, const FText& InLabel, UEtherTabContentWidget* InOwnerTab)
{
	PartIndex = InPartIndex;
	OwnerTab = InOwnerTab;
	if (RowLabel)
	{
		RowLabel->SetText(InLabel);
	}
}

void UEtherPartRowWidget::HandleRowHovered()
{
	if (OwnerTab.IsValid())
	{
		OwnerTab->NotifyPartHovered(PartIndex);
	}
}

void UEtherPartRowWidget::HandleRowUnhovered()
{
	if (OwnerTab.IsValid())
	{
		OwnerTab->NotifyPartUnhovered(PartIndex);
	}
}

// ---------------------------------------------------------------- content widget

UEtherTabContentWidget::UEtherTabContentWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PartNamePrefix = NSLOCTEXT("Ether", "PartNamePrefix", "Ether part");
	FieldMassLabel = NSLOCTEXT("Ether", "FieldMass", "Mass");
	FieldDensityLabel = NSLOCTEXT("Ether", "FieldDensity", "Density");
	FieldDurabilityLabel = NSLOCTEXT("Ether", "FieldDurability", "Durability");
	FieldHardnessLabel = NSLOCTEXT("Ether", "FieldHardness", "Hardness");
	FieldFlexibilityLabel = NSLOCTEXT("Ether", "FieldFlexibility", "Flexibility");
	FieldMindLabel = NSLOCTEXT("Ether", "FieldMind", "Mind");
	TooltipDelay = 1.0f;

	static ConstructorHelpers::FClassFinder<UEtherPartRowWidget> RowClassFinder(TEXT("/Game/UI/WBP_EtherPartRow.WBP_EtherPartRow_C"));
	if (RowClassFinder.Succeeded())
	{
		PartRowClass = RowClassFinder.Class;
	}
}

void UEtherTabContentWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshEtherUI();
}

void UEtherTabContentWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!bTooltipPending || HoveredPartIndex < 0)
	{
		return;
	}

	HoverElapsed += InDeltaTime;
	if (HoverElapsed < TooltipDelay)
	{
		return;
	}

	bTooltipPending = false;
	if (UEtherCharacterComponent* Component = ULiminalEtherLibrary::GetPlayerEtherComponent(this))
	{
		const TArray<UEther*> Parts = Component->GetEtherParts();
		if (Parts.IsValidIndex(HoveredPartIndex))
		{
			ShowTooltip(HoveredPartIndex, Parts);
		}
	}
}

FString UEtherTabContentWidget::FormatEtherValue(float Value)
{
	return FormatEtherNumber(Value);
}

void UEtherTabContentWidget::HideTooltip()
{
	if (TooltipPanel)
	{
		TooltipPanel->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UEtherTabContentWidget::ResetEtherTooltip()
{
	HoveredPartIndex = -1;
	HoverElapsed = 0.0f;
	bTooltipPending = false;
	HideTooltip();
}

void UEtherTabContentWidget::NotifyPartHovered(int32 InPartIndex)
{
	if (InPartIndex < 0)
	{
		return;
	}
	if (bTooltipPending && HoveredPartIndex == InPartIndex)
	{
		return;
	}
	HoveredPartIndex = InPartIndex;
	HoverElapsed = 0.0f;
	bTooltipPending = true;
	HideTooltip();
}

void UEtherTabContentWidget::NotifyPartUnhovered(int32 InPartIndex)
{
	if (HoveredPartIndex == InPartIndex)
	{
		HoveredPartIndex = -1;
		HoverElapsed = 0.0f;
		bTooltipPending = false;
		HideTooltip();
	}
}

void UEtherTabContentWidget::ShowTooltip(int32 PartIndex, const TArray<UEther*>& Parts)
{
	if (!TooltipPanel || !EtherTooltipText || !Parts.IsValidIndex(PartIndex))
	{
		return;
	}

	const UEther* Part = Parts[PartIndex];
	if (!Part)
	{
		return;
	}

	FString Text = FString::Printf(TEXT("%s %d"), *PartNamePrefix.ToString(), PartIndex + 1);
	Text += FString::Printf(TEXT("\n%s: %s"), *FieldMassLabel.ToString(), *FormatEtherValue(Part->Mass));
	Text += FString::Printf(TEXT("\n%s: %s"), *FieldDensityLabel.ToString(), *FormatEtherValue(Part->Density));
	Text += FString::Printf(TEXT("\n%s: %s"), *FieldDurabilityLabel.ToString(), *FormatEtherValue(Part->Durability));
	Text += FString::Printf(TEXT("\n%s: %s"), *FieldHardnessLabel.ToString(), *FormatEtherValue(Part->Hardness));
	Text += FString::Printf(TEXT("\n%s: %s"), *FieldFlexibilityLabel.ToString(), *FormatEtherValue(Part->Flexibility));
	Text += FString::Printf(TEXT("\n%s: %s"), *FieldMindLabel.ToString(), *FormatEtherValue(Part->Mind));

	EtherTooltipText->SetText(FText::FromString(Text));
	TooltipPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UEtherTabContentWidget::RefreshEtherUI()
{
	ResetEtherTooltip();

	TArray<UEther*> Parts;
	UEther* Body = nullptr;
	if (UEtherCharacterComponent* Component = ULiminalEtherLibrary::GetPlayerEtherComponent(this))
	{
		Parts = Component->GetEtherParts();
		// Body Ether is a stored object on the character component; it is recalculated whenever EtherParts changes.
		Body = Component->GetBodyEther();
	}

	if (SumMassValue) { SumMassValue->SetText(FormatEtherValueText(Body ? Body->Mass : 0.0f)); }
	if (SumDensityValue) { SumDensityValue->SetText(FormatEtherValueText(Body ? Body->Density : 0.0f)); }
	if (SumDurabilityValue) { SumDurabilityValue->SetText(FormatEtherValueText(Body ? Body->Durability : 0.0f)); }
	if (SumHardnessValue) { SumHardnessValue->SetText(FormatEtherValueText(Body ? Body->Hardness : 0.0f)); }
	if (SumFlexibilityValue) { SumFlexibilityValue->SetText(FormatEtherValueText(Body ? Body->Flexibility : 0.0f)); }
	if (SumMindValue) { SumMindValue->SetText(FormatEtherValueText(Body ? Body->Mind : 0.0f)); }

	if (!PartsRows)
	{
		return;
	}

	if (!PartRowClass)
	{
		PartRowClass = LoadClass<UEtherPartRowWidget>(nullptr, TEXT("/Game/UI/WBP_EtherPartRow.WBP_EtherPartRow_C"));
	}

	PartsRows->ClearChildren();
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (!PartRowClass)
		{
			break;
		}
		UEtherPartRowWidget* Row = CreateWidget<UEtherPartRowWidget>(this, PartRowClass);
		if (!Row)
		{
			continue;
		}
		const FText RowLabel = FText::FromString(FString::Printf(TEXT("%s %d"), *PartNamePrefix.ToString(), Index + 1));
		Row->SetupRow(Index, RowLabel, this);
		PartsRows->AddChildToVerticalBox(Row);
	}
}

#include "MdlShop.h"

#include "MdlData.h"
#include "MdlGameMode.h"
#include "MdlPanels.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor Dim(0.55f, 0.55f, 0.55f);
	const FLinearColor Gold(1.f, 0.78f, 0.25f);

	using MdlUi::MakeText;

	FText DescribeValue(const FMdlToolDef& Tool, int32 Level)
	{
		const float Value = Tool.GetValue(Level);
		if (Value <= 0.f)
		{
			return FMdlStrings::Get(TEXT("shop.value.none"));
		}
		// 숫자로 말하기 어려운 단계는 따로 적은 문구 사용
		const FString LevelKey = FString::Printf(TEXT("shop.value.%s.%d"), *Tool.Id.ToString(), Level);
		if (FMdlStrings::Contains(LevelKey))
		{
			return FMdlStrings::Get(LevelKey);
		}
		const bool bWhole = FMath::IsNearlyEqual(Value, FMath::RoundToFloat(Value), 0.001f);
		const FString Number = bWhole ? FString::FromInt(FMath::RoundToInt32(Value)) : FString::Printf(TEXT("%.2f"), Value);
		return FText::Format(FMdlStrings::Get(TEXT("shop.value.") + Tool.Id.ToString()), FText::FromString(Number));
	}
}

void SMdlShop::Construct(const FArguments& Args, AMdlGameMode* InMode)
{
	Mode = InMode;
	// 한 줄에 3장
	const TSharedRef<SGridPanel> Cards = SNew(SGridPanel);
	for (const FMdlToolDef* Tool : InMode->GetShopTools())
	{
		const int32 Index = Buttons.Num();
		Cards->AddSlot(Index % 3, Index / 3).Padding(12.f, 8.f)[MakeCard(*Tool)];
	}

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.OnMouseButtonDown_Lambda([this](const FGeometry&, const FPointerEvent&)
		{
			if (Mode.IsValid())
			{
				Mode->SetShopOpen(false);
			}
			return FReply::Handled();
		})
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.025f, 0.95f))
			.Padding(FMargin(36.f, 30.f))
			.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[MakeText(34, FMdlStrings::Get(TEXT("shop.title")))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 26.f)[Cards]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[MakeText(17, FMdlStrings::Get(TEXT("shop.close")), FSlateColor(Dim))]
			]
		]
	];
}

TSharedRef<SWidget> SMdlShop::MakeCard(const FMdlToolDef& Tool)
{
	// 도구 표는 게임모드가 끝까지 들고 있음
	const TWeakObjectPtr<AMdlGameMode> WeakMode = Mode;
	const FMdlToolDef* Def = &Tool;
	const auto Bind = [WeakMode, Def](TFunction<FText(const AMdlGameMode&, const FMdlToolOffer&)> Read)
	{
		return TAttribute<FText>::CreateLambda([WeakMode, Def, Read]()
		{
			return WeakMode.IsValid() ? Read(*WeakMode, WeakMode->GetOffer(*Def)) : FText::GetEmpty();
		});
	};

	const TAttribute<FText> Level = Bind([](const AMdlGameMode&, const FMdlToolOffer& Offer)
	{
		return FText::Format(FMdlStrings::Get(TEXT("shop.level")), Offer.Level, Offer.MaxLevel);
	});
	const TAttribute<FText> Change = Bind([Def](const AMdlGameMode&, const FMdlToolOffer& Offer)
	{
		return Offer.IsMaxed() ? DescribeValue(*Def, Offer.Level)
			: FText::Format(FMdlStrings::Get(TEXT("shop.change")), DescribeValue(*Def, Offer.Level), DescribeValue(*Def, Offer.Level + 1));
	});
	const TAttribute<FText> Action = Bind([](const AMdlGameMode&, const FMdlToolOffer& Offer)
	{
		if (Offer.IsMaxed())
		{
			return FMdlStrings::Get(TEXT("shop.max"));
		}
		if (Offer.IsLocked())
		{
			return FMdlStrings::Get(TEXT("shop.locked"));
		}
		if (Offer.Cost == 0)
		{
			return FMdlStrings::Get(TEXT("shop.free"));
		}
		return Offer.Short > 0 ? FText::Format(FMdlStrings::Get(TEXT("shop.short")), Offer.Cost, Offer.Short)
			: FText::Format(FMdlStrings::Get(TEXT("shop.buy")), Offer.Cost);
	});
	// 남은 조건만 한 줄씩
	const TAttribute<FText> Lock = Bind([Def](const AMdlGameMode& GameMode, const FMdlToolOffer& Offer)
	{
		TArray<FText> Lines;
		if (Offer.bNeedsStage)
		{
			Lines.Add(FText::Format(FMdlStrings::Get(TEXT("shop.need_stage")), Def->UnlockStage));
		}
		if (Offer.bNeedsTool)
		{
			Lines.Add(FText::Format(FMdlStrings::Get(TEXT("shop.need_tool")), GameMode.GetToolName(Def->RequiredTool), Def->RequiredLevel));
		}
		return FText::Join(FText::FromString(TEXT("\n")), Lines);
	});

	TSharedPtr<SButton> Button;
	const TSharedRef<SWidget> Card = SNew(SBox)
		.WidthOverride(350.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.07f, 0.07f, 0.08f))
			.Padding(FMargin(20.f, 14.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[MdlUi::MakeImage(TEXT("T_icon_") + Tool.Id.ToString(), FVector2D(104.0, 104.0))]
				+ SVerticalBox::Slot().AutoHeight()[MakeText(26, FMdlStrings::Get(Tool.NameKey))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 8.f)[MakeText(16, Level, FSlateColor(Dim))]
				+ SVerticalBox::Slot().AutoHeight()[MakeText(17, FMdlStrings::Get(TEXT("shop.effect.") + Tool.Id.ToString()), FSlateColor(Dim))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 4.f)[MakeText(22, Change)]
				+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(50.f).VAlign(VAlign_Center)[MakeText(17, Lock, FSlateColor(Gold))]]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SAssignNew(Button, SButton)
					// 포커스를 가져가면 Tab 키가 게임에 닿지 않음
					.IsFocusable(false)
					.ClickMethod(EButtonClickMethod::MouseDown)
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					.ContentPadding(FMargin(8.f, 14.f))
					.IsEnabled_Lambda([WeakMode, Def]() { return WeakMode.IsValid() && WeakMode->GetOffer(*Def).CanBuy(); })
					.OnClicked_Lambda([WeakMode, Def]()
					{
						if (WeakMode.IsValid())
						{
							WeakMode->BuyTool(Def->Id);
						}
						return FReply::Handled();
					})
					[
						MakeText(19, Action)
					]
				]
			]
		];
	Buttons.Add(Button);
	return Card;
}

FVector2D SMdlShop::GetButtonCenter(int32 Index) const
{
	return MdlUi::GetCenter(*Buttons[Index]);
}

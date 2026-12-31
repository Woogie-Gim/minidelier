#include "MdlPanels.h"

#include "MdlData.h"
#include "MdlGameMode.h"
#include "MdlSettings.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor Ink(0.06f, 0.04f, 0.03f);
	const FLinearColor Paper(0.86f, 0.78f, 0.62f);
	const FLinearColor Dark(0.02f, 0.02f, 0.025f, 0.95f);

	/** 화면 전체를 덮어 뒤쪽 클릭을 막고 가운데에 종이 한 장을 놓음 */
	TSharedRef<SWidget> MakeSheet(const FLinearColor& Color, float Width, TSharedRef<SWidget> Content)
	{
		const auto Block = [](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); };
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnMouseButtonDown_Lambda(Block)
			[
				SNew(SBox)
				.WidthOverride(Width)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(Color)
					.Padding(FMargin(56.f, 44.f))
					[
						Content
					]
				]
			];
	}

	TFunction<void()> CloseScreen(AMdlGameMode* Mode)
	{
		return [WeakMode = TWeakObjectPtr<AMdlGameMode>(Mode)]()
		{
			if (WeakMode.IsValid())
			{
				WeakMode->CloseScreen();
			}
		};
	}
}

TSharedRef<STextBlock> MdlUi::MakeText(int32 Size, TAttribute<FText> Text, TAttribute<FSlateColor> Color)
{
	return SNew(STextBlock)
		.Font(FCoreStyle::GetDefaultFontStyle("Bold", Size))
		.ColorAndOpacity(MoveTemp(Color))
		.Justification(ETextJustify::Center)
		.Text(MoveTemp(Text));
}

TSharedRef<SWidget> MdlUi::MakeButton(TAttribute<FText> Text, TFunction<void()> OnClick)
{
	return SNew(SButton)
		.IsFocusable(false)
		.ClickMethod(EButtonClickMethod::MouseDown)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.ContentPadding(FMargin(36.f, 14.f))
		.OnClicked_Lambda([OnClick]()
		{
			OnClick();
			return FReply::Handled();
		})
		[
			MakeText(22, MoveTemp(Text))
		];
}

FVector2D MdlUi::GetCenter(const SWidget& Widget)
{
	const FGeometry& Geometry = Widget.GetTickSpaceGeometry();
	return FVector2D(Geometry.LocalToAbsolute(Geometry.GetLocalSize() * 0.5f));
}

void SMdlPostcard::Construct(const FArguments& Args, AMdlGameMode* InMode)
{
	const FMdlStageDef& Stage = InMode->GetStage();
	const TSharedRef<STextBlock> Letter = MdlUi::MakeText(24, FMdlStrings::Get(Stage.PostcardKey), FSlateColor(Ink));
	Letter->SetAutoWrapText(true);
	Letter->SetJustification(ETextJustify::Left);
	Button = MdlUi::MakeButton(FMdlStrings::Get(TEXT("postcard.start")), CloseScreen(InMode));

	ChildSlot
	[
		MakeSheet(Paper, 880.f,
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[MdlUi::MakeText(17, FText::Format(FMdlStrings::Get(TEXT("postcard.number")), Stage.Number), FSlateColor(Ink))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 30.f)[MdlUi::MakeText(40, InMode->GetStageName(), FSlateColor(Ink))]
			+ SVerticalBox::Slot().AutoHeight()[Letter]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 32.f)[MdlUi::MakeText(19, FMdlStrings::Get(TEXT("rule.") + Stage.NewRule), FSlateColor(FLinearColor(0.32f, 0.1f, 0.04f)))]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Button.ToSharedRef()])
	];
}

void SMdlGift::Construct(const FArguments& Args, AMdlGameMode* InMode)
{
	const TSharedRef<SVerticalBox> Tools = SNew(SVerticalBox);
	for (const FMdlToolDef* Tool : InMode->GetGiftTools())
	{
		const FMdlToolOffer Offer = InMode->GetOffer(*Tool);
		const FText Note = Tool->Costs[0] > 0 ? FMdlStrings::Get(TEXT("gift.shop"))
			: Offer.bNeedsTool ? FText::Format(FMdlStrings::Get(TEXT("gift.need_tool")), InMode->GetToolName(Tool->RequiredTool), Tool->RequiredLevel)
			: FMdlStrings::Get(TEXT("gift.free"));
		Tools->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 26.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[MdlUi::MakeText(38, FMdlStrings::Get(Tool->NameKey))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f)[MdlUi::MakeText(22, FMdlStrings::Get(TEXT("gift.") + Tool->Id.ToString()))]
			+ SVerticalBox::Slot().AutoHeight()[MdlUi::MakeText(17, Note, FSlateColor(FLinearColor(1.f, 0.78f, 0.25f)))]
		];
	}
	Button = MdlUi::MakeButton(FMdlStrings::Get(TEXT("gift.take")), CloseScreen(InMode));

	ChildSlot
	[
		MakeSheet(Dark, 760.f,
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 30.f)[MdlUi::MakeText(24, FMdlStrings::Get(TEXT("gift.title")))]
			+ SVerticalBox::Slot().AutoHeight()[Tools]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Button.ToSharedRef()])
	];
}

void SMdlPause::Construct(const FArguments& Args, AMdlGameMode* InMode)
{
	const TWeakObjectPtr<AMdlGameMode> WeakMode(InMode);
	const TAttribute<FText> Volume = TAttribute<FText>::CreateLambda([]()
	{
		return FText::Format(FMdlStrings::Get(TEXT("pause.volume")), FMath::RoundToInt32(FMdlSettings::GetVolume() * 100.f));
	});
	const TAttribute<FText> Window = TAttribute<FText>::CreateLambda([]()
	{
		return FMdlStrings::Get(FMdlSettings::IsFullscreen() ? TEXT("pause.windowed") : TEXT("pause.fullscreen"));
	});

	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 30.f)[MdlUi::MakeText(34, FMdlStrings::Get(TEXT("pause.title")))]
		+ SVerticalBox::Slot().AutoHeight()[MdlUi::MakeText(20, Volume)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 30.f)
		[
			SNew(SSlider)
			.IsFocusable(false)
			.Value_Lambda([]() { return FMdlSettings::GetVolume(); })
			.OnValueChanged_Lambda([](float Value) { FMdlSettings::SetVolume(Value); })
			.OnMouseCaptureEnd_Lambda([WeakMode]()
			{
				FMdlSettings::Save();
				if (WeakMode.IsValid())
				{
					WeakMode->PlaySfx(TEXT("place"));
				}
			})
		];
	if (FMdlSettings::CanChangeWindow())
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)[MdlUi::MakeButton(Window, []() { FMdlSettings::ToggleFullscreen(); })];
	}
	Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)[MdlUi::MakeButton(FMdlStrings::Get(TEXT("pause.resume")), CloseScreen(InMode))];
	Rows->AddSlot().AutoHeight()[MdlUi::MakeButton(FMdlStrings::Get(TEXT("pause.quit")), [WeakMode]()
	{
		if (WeakMode.IsValid())
		{
			WeakMode->QuitGame();
		}
	})];

	ChildSlot[MakeSheet(Dark, 560.f, Rows)];
}

#include "MdlPanels.h"

#include "MdlData.h"
#include "MdlGameMode.h"
#include "Engine/Texture2D.h"
#include "MdlSettings.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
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

TSharedRef<SWidget> MdlUi::MakeImage(const FString& Name, const FVector2D& Size)
{
	UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Texture)
	{
		return SNullWidget::NullWidget;
	}
	const TSharedRef<ISlateBrushSource> Brush = FDeferredCleanupSlateBrush::CreateBrush(Texture, Size);
	return SNew(SBox)
		.WidthOverride(static_cast<float>(Size.X))
		.HeightOverride(static_cast<float>(Size.Y))
		[
			SNew(SImage).Image_Lambda([Brush]() { return Brush->GetSlateBrush(); })
		];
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
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 20.f)[MdlUi::MakeText(36, InMode->GetStageName(), FSlateColor(Ink))]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 26.f)[MdlUi::MakeImage(TEXT("T_postcard_") + Stage.Id.ToString(), FVector2D(704.0, 396.0))]
			+ SVerticalBox::Slot().AutoHeight()[Letter]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 24.f)[MdlUi::MakeText(19, FMdlStrings::Get(TEXT("rule.") + Stage.NewRule), FSlateColor(FLinearColor(0.32f, 0.1f, 0.04f)))]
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
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 12.f)[MdlUi::MakeImage(TEXT("T_icon_") + Tool->Id.ToString(), FVector2D(220.0, 220.0))]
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
	const TAttribute<FText> Music = TAttribute<FText>::CreateLambda([]()
	{
		return FText::Format(FMdlStrings::Get(TEXT("pause.music")), FMath::RoundToInt32(FMdlSettings::GetMusicVolume() * 100.f));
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
					WeakMode->PlaySfx(TEXT("step"));
				}
			})
		]
		+ SVerticalBox::Slot().AutoHeight()[MdlUi::MakeText(20, Music)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 30.f)
		[
			SNew(SSlider)
			.IsFocusable(false)
			.Value_Lambda([]() { return FMdlSettings::GetMusicVolume(); })
			.OnValueChanged_Lambda([](float Value) { FMdlSettings::SetMusicVolume(Value); })
			.OnMouseCaptureEnd_Lambda([]() { FMdlSettings::Save(); })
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

void SMdlEnding::Construct(const FArguments& Args, AMdlGameMode* InMode)
{
	const TWeakObjectPtr<AMdlGameMode> WeakMode(InMode);
	const TSharedRef<STextBlock> Letter = MdlUi::MakeText(24, FMdlStrings::Get(TEXT("ending.letter")), FSlateColor(Ink));
	Letter->SetAutoWrapText(true);
	Letter->SetJustification(ETextJustify::Left);
	const TAttribute<FText> Reset = TAttribute<FText>::CreateLambda([this]()
	{
		return FMdlStrings::Get(bAskedReset ? TEXT("ending.reset_sure") : TEXT("ending.reset"));
	});

	ChildSlot
	[
		MakeSheet(Paper, 880.f,
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 26.f)[MdlUi::MakeText(36, FMdlStrings::Get(TEXT("ending.title")), FSlateColor(Ink))]
			+ SVerticalBox::Slot().AutoHeight()[Letter]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 26.f)[MdlUi::MakeText(19, FMdlStrings::Get(TEXT("ending.thanks")), FSlateColor(FLinearColor(0.32f, 0.1f, 0.04f)))]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[MdlUi::MakeButton(FMdlStrings::Get(TEXT("ending.stay")), CloseScreen(InMode))]
				+ SHorizontalBox::Slot().AutoWidth().Padding(16.f, 0.f)[MdlUi::MakeButton(FMdlStrings::Get(TEXT("pause.quit")), [WeakMode]()
				{
					if (WeakMode.IsValid())
					{
						WeakMode->QuitGame();
					}
				})]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 16.f, 0.f, 0.f)[MdlUi::MakeButton(Reset, [this, WeakMode]()
			{
				if (bAskedReset && WeakMode.IsValid())
				{
					WeakMode->ResetProgress();
				}
				bAskedReset = true;
			})])
	];
}

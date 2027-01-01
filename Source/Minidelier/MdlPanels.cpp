#include "MdlPanels.h"

#include "MdlData.h"
#include "MdlGameMode.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor Ink(0.06f, 0.04f, 0.03f);
	const FLinearColor Paper(0.86f, 0.78f, 0.62f);
	const FLinearColor Dark(0.02f, 0.02f, 0.025f, 0.95f);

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

TSharedRef<SWidget> MdlUi::MakeSheet(const FLinearColor& Color, float Width, TSharedRef<SWidget> Content)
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

void MdlUi::SendClick(const FVector2D& At)
{
	FSlateApplication& Slate = FSlateApplication::Get();
	const auto MakeEvent = [&At](const TSet<FKey>& Pressed)
	{
		return FPointerEvent(0, At, At, Pressed, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
	};
	Slate.ProcessMouseMoveEvent(MakeEvent({}));
	Slate.ProcessMouseButtonDownEvent(nullptr, MakeEvent({ EKeys::LeftMouseButton }));
	Slate.ProcessMouseButtonUpEvent(MakeEvent({}));
}

#if !UE_BUILD_SHIPPING
namespace
{
	TMap<FName, TWeakPtr<SWidget>> Tagged;
}

void MdlUi::SendMouse(const FVector2D& At, bool bDown, bool bUp, float Wheel)
{
	FSlateApplication& Slate = FSlateApplication::Get();
	const TSet<FKey> Left = { EKeys::LeftMouseButton };
	const TSet<FKey> None;
	Slate.ProcessMouseMoveEvent(FPointerEvent(0, At, At, None, FKey(), 0.f, FModifierKeysState()));
	if (bDown)
	{
		Slate.ProcessMouseButtonDownEvent(nullptr, FPointerEvent(0, At, At, Left, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
	}
	if (bUp)
	{
		Slate.ProcessMouseButtonUpEvent(FPointerEvent(0, At, At, None, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
	}
	for (int32 Notch = 0; Notch < FMath::Abs(FMath::RoundToInt32(Wheel)); ++Notch)
	{
		Slate.ProcessMouseWheelOrGestureEvent(FPointerEvent(0, At, At, None, FKey(), FMath::Sign(Wheel), FModifierKeysState()), nullptr);
	}
}

bool MdlUi::ClickTagged(FName Name, float Side)
{
	const TSharedPtr<SWidget> Widget = Tagged.FindRef(Name).Pin();
	if (!Widget.IsValid())
	{
		return false;
	}
	const FGeometry& Geometry = Widget->GetTickSpaceGeometry();
	SendClick(FVector2D(Geometry.LocalToAbsolute(Geometry.GetLocalSize() * FVector2f(Side, 0.5f))));
	return true;
}
#endif

TSharedRef<SWidget> MdlUi::Tag(FName Name, TSharedRef<SWidget> Widget)
{
#if !UE_BUILD_SHIPPING
	Tagged.Add(Name, Widget);
#endif
	return Widget;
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
		MdlUi::MakeSheet(Paper, 880.f,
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
		const TSharedRef<STextBlock> About = MdlUi::MakeText(22, FMdlStrings::Get(TEXT("gift.") + Tool->Id.ToString()));
		About->SetAutoWrapText(true);
		Tools->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 26.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 12.f)[MdlUi::MakeImage(TEXT("T_icon_") + Tool->Id.ToString(), FVector2D(220.0, 220.0))]
			+ SVerticalBox::Slot().AutoHeight()[MdlUi::MakeText(38, FMdlStrings::Get(Tool->NameKey))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f)[About]
			+ SVerticalBox::Slot().AutoHeight()[MdlUi::MakeText(17, Note, FSlateColor(FLinearColor(1.f, 0.78f, 0.25f)))]
		];
	}
	Button = MdlUi::MakeButton(FMdlStrings::Get(TEXT("gift.take")), CloseScreen(InMode));

	ChildSlot
	[
		MdlUi::MakeSheet(Dark, 760.f,
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 30.f)[MdlUi::MakeText(24, FMdlStrings::Get(TEXT("gift.title")))]
			+ SVerticalBox::Slot().AutoHeight()[Tools]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Button.ToSharedRef()])
	];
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
		MdlUi::MakeSheet(Paper, 880.f,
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

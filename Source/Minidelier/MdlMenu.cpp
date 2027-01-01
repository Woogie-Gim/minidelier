#include "MdlMenu.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "MdlData.h"
#include "MdlGameMode.h"
#include "MdlPanels.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Colors/SComplexGradient.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor Night(0.024f, 0.017f, 0.012f, 0.97f);
	const FLinearColor Cream(0.93f, 0.85f, 0.70f);
	const FLinearColor Soft(0.62f, 0.54f, 0.43f);
	const FLinearColor Gold(1.f, 0.72f, 0.26f);
	const FLinearColor Warning(1.f, 0.42f, 0.28f);

	const FButtonStyle& GetStyle()
	{
		static const FButtonStyle Style = []()
		{
			const auto Brush = [](const FLinearColor& Color) { return FSlateRoundedBoxBrush(Color, 10.f, FLinearColor(0.9f, 0.7f, 0.4f, 0.25f), 1.5f); };
			FButtonStyle Made;
			Made.SetNormal(Brush(FLinearColor(0.12f, 0.075f, 0.045f, 0.92f)));
			Made.SetHovered(Brush(FLinearColor(0.38f, 0.22f, 0.09f, 0.96f)));
			Made.SetPressed(Brush(FLinearColor(0.5f, 0.3f, 0.12f, 1.f)));
			Made.SetDisabled(Brush(FLinearColor(0.06f, 0.045f, 0.035f, 0.55f)));
			return Made;
		}();
		return Style;
	}

	const FSliderStyle& GetSliderStyle()
	{
		static const FSliderStyle Style = []()
		{
			const auto Bar = [](const FLinearColor& Color) { return FSlateRoundedBoxBrush(Color, 4.f); };
			const auto Thumb = [](const FLinearColor& Color) { return FSlateRoundedBoxBrush(Color, 14.f, FVector2f(28.f, 28.f)); };
			FSliderStyle Made;
			Made.SetNormalBarImage(Bar(Soft)).SetHoveredBarImage(Bar(Soft)).SetDisabledBarImage(Bar(Soft));
			Made.SetNormalThumbImage(Thumb(Gold)).SetHoveredThumbImage(Thumb(Cream)).SetDisabledThumbImage(Thumb(Soft));
			Made.SetBarThickness(8.f);
			return Made;
		}();
		return Style;
	}

	TSharedRef<STextBlock> MakeLeft(int32 Size, const FText& Text, const FLinearColor& Color = Cream)
	{
		const TSharedRef<STextBlock> Block = MdlUi::MakeText(Size, Text, FSlateColor(Color));
		Block->SetJustification(ETextJustify::Left);
		return Block;
	}

	FText GetText(const TCHAR* Key)
	{
		return FMdlStrings::Get(Key);
	}
}

void SMdlMenu::Construct(const FArguments& Args, AMdlGameMode* InMode)
{
	Mode = InMode;
	// 다시 만들지 살피려면 접지 않고 켜 두어야 함
	SetVisibility(EVisibility::SelfHitTestInvisible);
	SetCanTick(true);
	Rebuild();
}

void SMdlMenu::Tick(const FGeometry& Geometry, const double Now, const float DeltaSeconds)
{
	SCompoundWidget::Tick(Geometry, Now, DeltaSeconds);
	if (Mode.IsValid() && Mode->GetMenuVersion() != ShownVersion)
	{
		Rebuild();
	}
}

void SMdlMenu::Rebuild()
{
	ShownVersion = Mode->GetMenuVersion();
	const TSharedRef<SOverlay> Layers = SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible);
	if (Mode->IsTitle() && !Mode->IsViewing())
	{
		Layers->AddSlot()[MakeTitle()];
	}
	switch (Mode->GetMenu())
	{
	case EMdlMenu::Pause:
		Layers->AddSlot()[MakePause()];
		break;
	case EMdlMenu::SlotsNew:
	case EMdlMenu::SlotsLoad:
	case EMdlMenu::SlotsSave:
		Layers->AddSlot()[MakeSlots()];
		break;
	case EMdlMenu::Settings:
		Layers->AddSlot()[MakeSettings()];
		break;
	case EMdlMenu::Help:
		Layers->AddSlot()[MakeHelp()];
		break;
	case EMdlMenu::Gallery:
		Layers->AddSlot()[MakeGallery()];
		break;
	case EMdlMenu::Viewer:
		if (!Mode->IsViewBare())
		{
			Layers->AddSlot()[MakeViewer()];
		}
		break;
	default:
		break;
	}
	if (Mode->GetAsk())
	{
		Layers->AddSlot()[MakeAsk()];
	}
	ChildSlot[Layers];
}

TSharedRef<SWidget> SMdlMenu::MakeButton(FName Id, const FText& Text, TFunction<void(AMdlGameMode&)> OnClick, float Width, TAttribute<bool> bEnabled) const
{
	const TAttribute<FSlateColor> Color = TAttribute<FSlateColor>::CreateLambda([bEnabled]() { return FSlateColor(bEnabled.Get() ? Cream : Soft.CopyWithNewOpacity(0.45f)); });
	return MdlUi::Tag(Id,
		SNew(SBox)
		.WidthOverride(Width)
		.HeightOverride(62.f)
		[
			SNew(SButton)
			.ButtonStyle(&GetStyle())
			.IsFocusable(false)
			.IsEnabled(bEnabled)
			// 누르는 순간 처리해 게임 클릭으로 넘어가지 않음
			.ClickMethod(EButtonClickMethod::MouseDown)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked_Lambda([WeakMode = Mode, OnClick]()
			{
				if (WeakMode.IsValid())
				{
					WeakMode->PlaySfx(TEXT("drop"), 1.2f, 0.6f);
					OnClick(*WeakMode);
				}
				return FReply::Handled();
			})
			[
				MdlUi::MakeText(22, Text, Color)
			]
		]);
}

TSharedRef<SWidget> SMdlMenu::MakeTitle()
{
	const auto Open = [](EMdlMenu Menu) { return [Menu](AMdlGameMode& InMode) { InMode.OpenMenu(Menu); }; };
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 82))
			.ColorAndOpacity(Cream)
			.ShadowOffset(FVector2D(3.0, 4.0))
			.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f))
			.Text(GetText(TEXT("title.name")))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 4.f, 0.f, 56.f)[MakeLeft(22, GetText(TEXT("title.sub")), Gold)];
	const auto Add = [&List](TSharedRef<SWidget> Button) { List->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(4.f, 0.f, 0.f, 14.f)[Button]; };
	Add(MakeButton(TEXT("new"), GetText(TEXT("title.new")), Open(EMdlMenu::SlotsNew)));
	Add(MakeButton(TEXT("continue"), GetText(TEXT("title.continue")), Open(EMdlMenu::SlotsLoad), 380.f, Mode->CanContinue()));
	Add(MakeButton(TEXT("gallery"), GetText(TEXT("title.gallery")), Open(EMdlMenu::Gallery)));
	Add(MakeButton(TEXT("settings"), GetText(TEXT("title.settings")), Open(EMdlMenu::Settings)));
	Add(MakeButton(TEXT("help"), GetText(TEXT("title.help")), Open(EMdlMenu::Help)));
	Add(MakeButton(TEXT("quit"), GetText(TEXT("title.quit")), [](AMdlGameMode& InMode) { InMode.QuitGame(); }));

	// 메뉴가 열리면 뒤에 제목이 반쯤 비치지 않게 숨김
	List->SetVisibility(Mode->GetMenu() == EMdlMenu::None ? EVisibility::SelfHitTestInvisible : EVisibility::Hidden);

	// 왼쪽은 글자가 읽히게 어둡게
	const TArray<FLinearColor> Shade = { FLinearColor(0.01f, 0.006f, 0.004f, 0.86f), FLinearColor(0.01f, 0.006f, 0.004f, 0.55f), FLinearColor(0.01f, 0.006f, 0.004f, 0.f), FLinearColor(0.01f, 0.006f, 0.004f, 0.f) };
	return SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Night.CopyWithNewOpacity(1.f))
			.Padding(0.f)
			[
				// 화면을 빈틈없이 채우고 넘치는 쪽을 자름
				SNew(SScaleBox)
				.Stretch(EStretch::ScaleToFill)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.Clipping(EWidgetClipping::ClipToBounds)
				[
					MdlUi::MakeImage(TEXT("T_title"), FVector2D(2560.0, 1080.0))
				]
			]
		]
		+ SOverlay::Slot()[SNew(SComplexGradient).GradientColors(Shade).Orientation(Orient_Vertical)]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(120.f, 0.f, 0.f, 0.f)[List];
}

TSharedRef<SWidget> SMdlMenu::MakePause()
{
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 30.f)[MdlUi::MakeText(34, GetText(TEXT("pause.title")), FSlateColor(Cream))];
	const auto Add = [&List](TSharedRef<SWidget> Button) { List->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 14.f)[Button]; };
	const auto Open = [](EMdlMenu Menu) { return [Menu](AMdlGameMode& InMode) { InMode.OpenMenu(Menu); }; };
	Add(MakeButton(TEXT("resume"), GetText(TEXT("pause.resume")), [](AMdlGameMode& InMode) { InMode.BackMenu(); }));
	Add(MakeButton(TEXT("save"), GetText(TEXT("pause.save")), Open(EMdlMenu::SlotsSave)));
	Add(MakeButton(TEXT("settings"), GetText(TEXT("title.settings")), Open(EMdlMenu::Settings)));
	Add(MakeButton(TEXT("help"), GetText(TEXT("title.help")), Open(EMdlMenu::Help)));
	Add(MakeButton(TEXT("title"), GetText(TEXT("pause.title_screen")), [](AMdlGameMode& InMode) { InMode.GoToTitle(); }));
	Add(MakeButton(TEXT("quit"), GetText(TEXT("pause.quit")), [](AMdlGameMode& InMode) { InMode.QuitGame(); }));
	if (!Mode->GetNotice().IsEmpty())
	{
		List->AddSlot().AutoHeight()[MdlUi::MakeText(17, Mode->GetNotice(), FSlateColor(Warning))];
	}
	return MdlUi::MakeSheet(Night, 540.f, List);
}

TSharedRef<SWidget> SMdlMenu::MakeSlots()
{
	const EMdlMenu Menu = Mode->GetMenu();
	const TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
	for (int32 Slot = 0; Slot < FMdlSaveStore::NumSlots; ++Slot)
	{
		Cards->AddSlot().AutoWidth().Padding(14.f, 0.f)[MakeSlot(Slot)];
	}
	const FText& Notice = Mode->GetNotice();
	const FText Note = !Notice.IsEmpty() ? Notice : Menu == EMdlMenu::SlotsSave ? GetText(TEXT("slots.save_note")) : GetText(TEXT("slots.auto"));
	return MdlUi::MakeSheet(Night, 1300.f,
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 30.f)[MdlUi::MakeText(30, GetText(Menu == EMdlMenu::SlotsNew ? TEXT("slots.new") : Menu == EMdlMenu::SlotsLoad ? TEXT("slots.load") : TEXT("slots.save")), FSlateColor(Cream))]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Cards]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 26.f)[MdlUi::MakeText(18, Note, FSlateColor(Notice.IsEmpty() ? Soft : Gold))]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[MakeButton(TEXT("back"), GetText(TEXT("menu.back")), [](AMdlGameMode& InMode) { InMode.BackMenu(); }, 260.f)]);
}

TSharedRef<SWidget> SMdlMenu::MakeSlot(int32 Slot)
{
	const FMdlSlotInfo& Info = Mode->GetSlotInfo(Slot);
	const FVector2D Size(336.0, 189.0);
	const FText Number = FText::AsNumber(Slot + 1);
	const bool bEmpty = Info.State == EMdlSaveState::Empty;
	const bool bCurrent = Mode->GetActiveSlot() == Slot;

	TSharedRef<SWidget> Image = SNullWidget::NullWidget;
	if (UTexture2D* Texture = Mode->GetSlotPicture(Slot))
	{
		Pictures[Slot] = FSlateBrush();
		Pictures[Slot].SetResourceObject(Texture);
		Pictures[Slot].ImageSize = FVector2f(Size);
		Image = SNew(SImage).Image(&Pictures[Slot]);
	}
	else if (Info.CanLoad())
	{
		Image = MdlUi::MakeImage(TEXT("T_postcard_") + Info.StageId.ToString(), Size);
	}

	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)[MdlUi::MakeText(19, FText::Format(GetText(bCurrent ? TEXT("slots.current") : TEXT("slots.number")), Number), FSlateColor(Gold))]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(static_cast<float>(Size.X))
			.HeightOverride(static_cast<float>(Size.Y))
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.01f, 0.008f, 0.006f, 0.8f))
				.Padding(0.f)
				[
					Image
				]
			]
		];
	const auto AddLine = [&Lines](int32 TextSize, const FText& Text, const FLinearColor& Color)
	{
		const TSharedRef<STextBlock> Line = MdlUi::MakeText(TextSize, Text, FSlateColor(Color));
		Line->SetAutoWrapText(true);
		Lines->AddSlot().AutoHeight().Padding(0.f, 7.f, 0.f, 0.f)[Line];
	};
	if (Info.CanLoad())
	{
		const int32 Minutes = FMath::FloorToInt32(Info.Seconds / 60.f);
		AddLine(22, FText::Format(GetText(TEXT("slots.stage")), Info.StageNumber, Info.StageName), Cream);
		AddLine(17, Info.Remaining > 0 ? FText::Format(GetText(TEXT("slots.left")), Info.Remaining, Info.Total) : GetText(TEXT("slots.done")), Cream);
		AddLine(17, Minutes >= 60 ? FText::Format(GetText(TEXT("slots.time")), Minutes / 60, Minutes % 60) : FText::Format(GetText(TEXT("slots.minutes")), Minutes), Cream);
		AddLine(15, FText::Format(GetText(TEXT("slots.saved")), FText::FromString(Info.SavedAt.ToString(TEXT("%Y-%m-%d %H:%M")))), Soft);
		if (Info.State == EMdlSaveState::Recovered)
		{
			AddLine(14, GetText(TEXT("slots.recovered")), Warning);
		}
	}
	else
	{
		AddLine(20, GetText(bEmpty ? TEXT("slots.empty") : TEXT("slots.broken")), bEmpty ? Soft : Warning);
	}

	const bool bCanClick = Mode->GetMenu() != EMdlMenu::SlotsLoad || Info.CanLoad();
	const TSharedRef<SWidget> Card = MdlUi::Tag(*FString::Printf(TEXT("slot%d"), Slot + 1),
		SNew(SBox)
		.WidthOverride(372.f)
		.HeightOverride(454.f)
		[
			SNew(SButton)
			.ButtonStyle(&GetStyle())
			.IsFocusable(false)
			.IsEnabled(bCanClick)
			.ClickMethod(EButtonClickMethod::MouseDown)
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Top)
			.ContentPadding(FMargin(16.f, 16.f))
			.OnClicked_Lambda([WeakMode = Mode, Slot]()
			{
				if (WeakMode.IsValid())
				{
					WeakMode->PlaySfx(TEXT("drop"), 1.2f, 0.6f);
					WeakMode->ClickSlot(Slot);
				}
				return FReply::Handled();
			})
			[
				Lines
			]
		]);
	// 하고 있는 칸은 게임 안에서 지울 수 없음
	const bool bCanDelete = !bEmpty && !bCurrent;
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Card]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f, 0.f, 0.f)
		[
			MakeButton(*FString::Printf(TEXT("delete%d"), Slot + 1), GetText(TEXT("slots.delete")), [Slot](AMdlGameMode& InMode) { InMode.ClickDeleteSlot(Slot); }, 160.f, bCanDelete)
		];
}

TSharedRef<SWidget> SMdlMenu::MakeSettings()
{
	Video = FMdlSettings::GetVideo();
	Sizes = FMdlSettings::GetSizes();
	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 30.f)[MdlUi::MakeText(34, GetText(TEXT("settings.title")), FSlateColor(Cream))];
	const auto AddRow = [&Rows](const TCHAR* Key, TSharedRef<SWidget> Control)
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 20.f)
		[
			SNew(SBox)
			.HeightOverride(62.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(0.36f).VAlign(VAlign_Center)[MakeLeft(20, GetText(Key))]
				+ SHorizontalBox::Slot().FillWidth(0.64f).VAlign(VAlign_Center)[Control]
			]
		];
	};
	const auto MakeSlider = [](FName Id, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<float()> Shown, TFunction<void()> OnDone)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				MdlUi::Tag(Id,
					SNew(SSlider)
					.IsFocusable(false)
					.Style(&GetSliderStyle())
					.Value_Lambda([Get]() { return Get(); })
					.OnValueChanged_Lambda([Set](float Value) { Set(Value); })
					.OnMouseCaptureEnd_Lambda([OnDone]()
					{
						FMdlSettings::Save();
						OnDone();
					}))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(110.f)
				[
					MdlUi::MakeText(20, TAttribute<FText>::CreateLambda([Shown]() { return FText::Format(GetText(TEXT("settings.percent")), FMath::RoundToInt32(Shown() * 100.f)); }), FSlateColor(Cream))
				]
			];
	};
	const TWeakObjectPtr<AMdlGameMode> WeakMode = Mode;
	AddRow(TEXT("settings.music"), MakeSlider(TEXT("music"), &FMdlSettings::GetMusicVolume, &FMdlSettings::SetMusicVolume, &FMdlSettings::GetMusicVolume, []() {}));
	AddRow(TEXT("settings.volume"), MakeSlider(TEXT("volume"), &FMdlSettings::GetVolume, &FMdlSettings::SetVolume, &FMdlSettings::GetVolume, [WeakMode]()
	{
		if (WeakMode.IsValid())
		{
			WeakMode->PlaySfx(TEXT("step"));
		}
	}));
	constexpr float Range = FMdlSettings::MaxCameraSpeed - FMdlSettings::MinCameraSpeed;
	AddRow(TEXT("settings.camera"), MakeSlider(TEXT("camera"),
		[]() { return (FMdlSettings::GetCameraSpeed() - FMdlSettings::MinCameraSpeed) / Range; },
		[](float Value) { FMdlSettings::SetCameraSpeed(FMath::RoundToFloat((FMdlSettings::MinCameraSpeed + Value * Range) * 20.f) / 20.f); },
		&FMdlSettings::GetCameraSpeed, []() {}));

	if (FMdlSettings::CanChangeWindow())
	{
		const auto MakeChoice = [this](const TCHAR* Id, TAttribute<FText> Shown, TFunction<void(int32)> Step)
		{
			const FString Name(Id);
			return SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(*(Name + TEXT("_prev")), FText::FromString(TEXT("<")), [Step](AMdlGameMode&) { Step(-1); }, 62.f)]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[MdlUi::MakeText(20, Shown, FSlateColor(Cream))]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(*(Name + TEXT("_next")), FText::FromString(TEXT(">")), [Step](AMdlGameMode&) { Step(1); }, 62.f)];
		};
		AddRow(TEXT("settings.screen"), MakeChoice(TEXT("full"), TAttribute<FText>::CreateLambda([this]() { return GetText(Video.bFull ? TEXT("settings.full") : TEXT("settings.window")); }), [this](int32) { Video.bFull = !Video.bFull; }));
		AddRow(TEXT("settings.size"), MakeChoice(TEXT("size"),
			TAttribute<FText>::CreateLambda([this]() { return FText::Format(GetText(TEXT("settings.size_value")), FText::FromString(FString::FromInt(Video.Size.X)), FText::FromString(FString::FromInt(Video.Size.Y))); }),
			[this](int32 Step) { Video.Size = Sizes[FMath::Clamp(Sizes.IndexOfByKey(Video.Size) + Step, 0, Sizes.Num() - 1)]; }));
		// 화면 크기와 달리 고르는 즉시 적용하고 저장
		AddRow(TEXT("settings.fps"), MakeChoice(TEXT("fps"),
			TAttribute<FText>::CreateLambda([]()
			{
				const int32 Limit = FMdlSettings::GetFrameLimit();
				return Limit > 0 ? FText::Format(GetText(TEXT("settings.fps_value")), FText::AsNumber(Limit)) : GetText(TEXT("settings.fps_none"));
			}),
			[](int32 Step)
			{
				const TConstArrayView<int32> Limits = FMdlSettings::GetFrameLimits();
				FMdlSettings::SetFrameLimit(Limits[FMath::Clamp(Limits.Find(FMdlSettings::GetFrameLimit()) + Step, 0, Limits.Num() - 1)]);
				FMdlSettings::Save();
			}));
		Rows->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 14.f)
		[
			MakeButton(TEXT("apply"), GetText(TEXT("settings.apply")), [this](AMdlGameMode&) { FMdlSettings::ApplyVideo(Video); }, 380.f, TAttribute<bool>::CreateLambda([this]() { return Video != FMdlSettings::GetVideo(); }))
		];
	}
	else
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 24.f)[MdlUi::MakeText(17, GetText(TEXT("settings.editor")), FSlateColor(Soft))];
	}
	Rows->AddSlot().AutoHeight().HAlign(HAlign_Center)[MakeButton(TEXT("back"), GetText(TEXT("menu.back")), [](AMdlGameMode& InMode) { InMode.BackMenu(); })];
	return MdlUi::MakeSheet(Night, 900.f, Rows);
}

TSharedRef<SWidget> SMdlMenu::MakeHelp()
{
	const TSharedRef<STextBlock> About = MakeLeft(19, FText::FromString(FMdlStrings::Get(TEXT("help.about")).ToString().Replace(TEXT("\\n"), TEXT("\n"))));
	About->SetAutoWrapText(true);
	const TSharedRef<SGridPanel> Keys = SNew(SGridPanel).FillColumn(1, 1.f);
	int32 Row = 0;
	// 조작을 바꾸면 AMdlWorkbenchPawn::SetupPlayerInputComponent와 함께 고침
	for (const TCHAR* Key : { TEXT("click"), TEXT("cancel"), TEXT("drag"), TEXT("right"), TEXT("flip"), TEXT("move"), TEXT("zoom"), TEXT("turn"), TEXT("home"), TEXT("shop"), TEXT("menu") })
	{
		Keys->AddSlot(0, Row).Padding(0.f, 0.f, 26.f, 15.f)[MakeLeft(18, FMdlStrings::Get(FString(TEXT("help.key.")) + Key), Gold)];
		Keys->AddSlot(1, Row++).Padding(0.f, 0.f, 0.f, 15.f)[MakeLeft(18, FMdlStrings::Get(FString(TEXT("help.do.")) + Key))];
	}
	const bool bFirst = Mode->IsFirstHelp();
	return MdlUi::MakeSheet(Night, 1420.f,
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 34.f)[MdlUi::MakeText(34, GetText(TEXT("help.title")), FSlateColor(Cream))]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(0.4f).Padding(0.f, 0.f, 56.f, 0.f)[About]
			+ SHorizontalBox::Slot().FillWidth(0.6f)[Keys]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 26.f, 0.f, 0.f)[MakeButton(TEXT("back"), GetText(bFirst ? TEXT("help.start") : TEXT("menu.back")), [](AMdlGameMode& InMode) { InMode.BackMenu(); })]);
}

TSharedRef<SWidget> SMdlMenu::MakeGallery()
{
	const FVector2D Size(288.0, 162.0);
	static const FSlateRoundedBoxBrush Ring(FLinearColor::Transparent, 20.f, Soft, 7.f);
	static const FSlateRoundedBoxBrush Body(Soft, 8.f);
	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	TSharedPtr<SHorizontalBox> Line;
	for (int32 Index = 0; Index < Mode->GetStages().Num(); ++Index)
	{
		if (Index % 4 == 0)
		{
			Lines->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 20.f)[SAssignNew(Line, SHorizontalBox)];
		}
		const FMdlStageDef& Stage = Mode->GetStages()[Index];
		const bool bOpen = Index < Mode->GetNumHouses();
		// 아직 짓지 않은 집은 그림과 이름을 미리 보여 주지 않음
		const TSharedRef<SWidget> Image = bOpen ? MdlUi::MakeImage(TEXT("T_postcard_") + Stage.Id.ToString(), Size) : StaticCastSharedRef<SWidget>(
			SNew(SBox)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(58.f)
				.HeightOverride(70.f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top)[SNew(SBox).WidthOverride(40.f).HeightOverride(54.f)[SNew(SImage).Image(&Ring)]]
					+ SOverlay::Slot().VAlign(VAlign_Bottom)[SNew(SBox).HeightOverride(40.f)[SNew(SImage).Image(&Body)]]
				]
			]);
		const FText Name = bOpen ? FText::Format(GetText(TEXT("gallery.name")), Stage.Number, FMdlStrings::Get(Stage.NameKey)) : FText::Format(GetText(TEXT("gallery.locked")), Stage.Number);
		Line->AddSlot().AutoWidth().Padding(10.f, 0.f)
		[
			MdlUi::Tag(*FString::Printf(TEXT("house%d"), Index + 1),
				SNew(SBox)
				.WidthOverride(316.f)
				.HeightOverride(252.f)
				[
					SNew(SButton)
					.ButtonStyle(&GetStyle())
					.IsFocusable(false)
					.IsEnabled(bOpen)
					.ClickMethod(EButtonClickMethod::MouseDown)
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					.ContentPadding(FMargin(8.f))
					.OnClicked_Lambda([WeakMode = Mode, Index]()
					{
						if (WeakMode.IsValid())
						{
							WeakMode->PlaySfx(TEXT("postcard"));
							WeakMode->OpenViewer(Index);
						}
						return FReply::Handled();
					})
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).WidthOverride(static_cast<float>(Size.X)).HeightOverride(static_cast<float>(Size.Y))[Image]]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)[MdlUi::MakeText(18, Name, FSlateColor(bOpen ? Cream : Soft))]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)[MdlUi::MakeText(13, bOpen ? FText::GetEmpty() : GetText(TEXT("gallery.locked_note")), FSlateColor(Soft))]
					]
				])
		];
	}
	return MdlUi::MakeSheet(Night, 1460.f,
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 26.f)[MdlUi::MakeText(30, GetText(TEXT("gallery.title")), FSlateColor(Cream))]
		+ SVerticalBox::Slot().AutoHeight()[Lines]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 20.f)[MdlUi::MakeText(17, GetText(TEXT("gallery.note")), FSlateColor(Soft))]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[MakeButton(TEXT("back"), GetText(TEXT("menu.back")), [](AMdlGameMode& InMode) { InMode.BackMenu(); }, 260.f)]);
}

TSharedRef<SWidget> SMdlMenu::MakeViewer()
{
	static const FSlateRoundedBoxBrush Plate(FLinearColor(0.024f, 0.017f, 0.012f, 0.78f), 12.f);
	const bool bTurning = Mode->IsViewTurning();
	// 단추 밖은 드래그가 게임에 닿게 비워 둠
	return SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(36.f, 30.f)
		[
			SNew(SBorder).BorderImage(&Plate).Padding(FMargin(24.f, 12.f)).Visibility(EVisibility::HitTestInvisible)[MakeLeft(28, Mode->GetViewedName())]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 30.f)
		[
			SNew(SBorder)
			.BorderImage(&Plate)
			.Padding(FMargin(26.f, 16.f))
			.Visibility(EVisibility::SelfHitTestInvisible)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[MdlUi::MakeText(17, GetText(TEXT("gallery.guide")), FSlateColor(Cream))]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[MakeButton(TEXT("back"), GetText(TEXT("menu.back")), [](AMdlGameMode& InMode) { InMode.BackMenu(); }, 180.f)]
					+ SHorizontalBox::Slot().AutoWidth().Padding(14.f, 0.f)[MakeButton(TEXT("turn"), GetText(bTurning ? TEXT("gallery.turn_on") : TEXT("gallery.turn_off")), [](AMdlGameMode& InMode) { InMode.ToggleViewTurning(); }, 300.f)]
					+ SHorizontalBox::Slot().AutoWidth()[MakeButton(TEXT("bare"), GetText(TEXT("gallery.bare")), [](AMdlGameMode& InMode) { InMode.SetViewBare(true); }, 320.f)]
				]
				+ SVerticalBox::Slot().AutoHeight()[MdlUi::MakeText(14, GetText(TEXT("gallery.bare_note")), FSlateColor(Soft))]
			]
		];
}

TSharedRef<SWidget> SMdlMenu::MakeAsk()
{
	const FMdlAsk& Ask = *Mode->GetAsk();
	const TSharedRef<STextBlock> Text = MdlUi::MakeText(22, Ask.Text, FSlateColor(Cream));
	Text->SetAutoWrapText(true);
	return MdlUi::MakeSheet(Night, 760.f,
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 34.f)[Text]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 20.f, 0.f)[MakeButton(TEXT("no"), GetText(TEXT("menu.cancel")), [](AMdlGameMode& InMode) { InMode.AnswerAsk(false); }, 280.f)]
			+ SHorizontalBox::Slot().AutoWidth()[MakeButton(TEXT("yes"), Ask.Yes, [](AMdlGameMode& InMode) { InMode.AnswerAsk(true); }, 280.f)]
		]);
}

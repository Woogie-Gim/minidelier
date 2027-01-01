#include "MdlHud.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "MdlGameMode.h"
#include "MdlMenu.h"
#include "MdlPanels.h"
#include "MdlShowcase.h"
#include "MdlShop.h"
#include "MdlWorkbenchPawn.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Engine/UserInterfaceSettings.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	TSharedRef<STextBlock> MakeHudText(int32 Size, TAttribute<FText> Text, const FLinearColor& Color = FLinearColor::White)
	{
		return SNew(STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", Size))
			.ColorAndOpacity(Color)
			.Visibility(EVisibility::HitTestInvisible)
			.ShadowOffset(FVector2D(1.5, 1.5))
			.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.6f))
			.Text(MoveTemp(Text));
	}

	/** 1080 높이를 기준으로 그리고, 좁은 화면에서는 가로에 맞춤 */
	float GetUiScale(const FVector2D& Size)
	{
		return FMath::Max(0.4f, static_cast<float>(FMath::Min(Size.Y / 1080.0, Size.X / 1600.0)));
	}
}

void AMdlHud::BeginPlay()
{
	Super::BeginPlay();

	AMdlGameMode* GameMode = GetWorld()->GetAuthGameMode<AMdlGameMode>();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!GameMode || (!GameMode->IsReady() && !GameMode->IsTitle()) || !Viewport)
	{
		return;
	}

	const TWeakObjectPtr<AMdlGameMode> WeakMode(GameMode);
	const TWeakObjectPtr<AMdlHud> WeakHud(this);
	const TWeakObjectPtr<UGameViewportClient> WeakViewport(Viewport);
	const TAttribute<float> Scale = TAttribute<float>::CreateLambda([WeakViewport]()
	{
		FVector2D Size(1920.0, 1080.0);
		if (WeakViewport.IsValid())
		{
			WeakViewport->GetViewportSize(Size);
		}
		// 엔진이 화면 전체에 곱하는 배율은 빼고 계산
		const float Engine = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(FIntPoint(FMath::RoundToInt32(Size.X), FMath::RoundToInt32(Size.Y)));
		return GetUiScale(Size) / FMath::Max(0.1f, Engine);
	});
	if (GameMode->IsTitle())
	{
		Root = SNew(SDPIScaler)
			.Visibility(EVisibility::SelfHitTestInvisible)
			.DPIScale(Scale)
			[
				SNew(SMdlMenu, GameMode)
			];
		Viewport->AddViewportWidgetContent(Root.ToSharedRef());
		return;
	}
	const auto Number = [WeakMode](const TCHAR* Key, TFunction<int32(const FMdlSortSession&)> Read)
	{
		return TAttribute<FText>::CreateLambda([WeakMode, Format = FMdlStrings::Get(Key), Read]()
		{
			return WeakMode.IsValid() ? FText::Format(Format, FText::AsNumber(Read(WeakMode->GetSession()))) : FText::GetEmpty();
		});
	};

	const TSharedRef<STextBlock> Coins = MakeHudText(34, Number(TEXT("hud.coins"), [](const FMdlSortSession& Session) { return Session.GetCoins(); }), FLinearColor(1.f, 0.78f, 0.25f));
	Coins->SetRenderTransformPivot(FVector2D(1.0, 0.5));
	Coins->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([WeakHud]()
	{
		const float Pulse = WeakHud.IsValid() ? WeakHud->CoinPulse : 0.f;
		return TOptional<FSlateRenderTransform>(FSlateRenderTransform(1.f + 0.18f * Pulse));
	}));

	const auto ShowOn = [WeakMode](EMdlScreen Screen)
	{
		return TAttribute<EVisibility>::CreateLambda([WeakMode, Screen]() { return WeakMode.IsValid() && WeakMode->GetScreen() == Screen ? EVisibility::Visible : EVisibility::Collapsed; });
	};

	const TAttribute<EVisibility> OnBench = TAttribute<EVisibility>::CreateLambda([WeakMode]()
	{
		const bool bAway = WeakMode.IsValid() && (WeakMode->GetScreen() == EMdlScreen::Showcase || WeakMode->GetScreen() == EMdlScreen::Ending);
		return bAway ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible;
	});

	// 손에 든 부품 옆을 따라다니는 F 표시
	static const FSlateRoundedBoxBrush KeyBrush(FLinearColor(0.93f, 0.85f, 0.70f), 6.f);
	static const FSlateRoundedBoxBrush PlateBrush(FLinearColor(0.03f, 0.022f, 0.016f, 0.85f), 10.f);
	const TSharedRef<SWidget> Badge = SNew(SBorder)
		.BorderImage(&PlateBrush)
		.Padding(FMargin(7.f, 5.f, 10.f, 5.f))
		.Visibility_Lambda([WeakHud]()
		{
			FVector2D Spot;
			const AMdlWorkbenchPawn* Pawn = WeakHud.IsValid() ? Cast<AMdlWorkbenchPawn>(WeakHud->GetOwningPawn()) : nullptr;
			return Pawn && Pawn->GetFlipSpot(Spot) ? EVisibility::HitTestInvisible : EVisibility::Hidden;
		})
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 7.f, 0.f)
			[
				SNew(SBorder).BorderImage(&KeyBrush).Padding(FMargin(9.f, 1.f))
				[
					SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 15)).ColorAndOpacity(FLinearColor(0.06f, 0.04f, 0.03f)).Text(FText::FromString(EKeys::F.ToString()))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MakeHudText(13, FMdlStrings::Get(TEXT("hud.flip")))]
		];
	Badge->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([WeakHud, WeakViewport]()
	{
		FVector2D Spot = FVector2D::ZeroVector;
		FVector2D Size(1920.0, 1080.0);
		if (const AMdlWorkbenchPawn* Pawn = WeakHud.IsValid() ? Cast<AMdlWorkbenchPawn>(WeakHud->GetOwningPawn()) : nullptr)
		{
			Pawn->GetFlipSpot(Spot);
		}
		if (WeakViewport.IsValid())
		{
			WeakViewport->GetViewportSize(Size);
		}
		// 화면 오른쪽과 아래 끝에서도 잘리지 않게 안쪽으로
		const double UiScale = GetUiScale(Size);
		const FVector2D Local = Spot / UiScale + FVector2D(34.0, 18.0);
		return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FVector2f(FVector2D::Min(Local, Size / UiScale - FVector2D(130.0, 44.0)))));
	}));

	LastCoins = GameMode->GetSession().GetCoins();
	Root = SNew(SDPIScaler)
		.Visibility(EVisibility::SelfHitTestInvisible)
		.DPIScale(Scale)
		[
			SNew(SOverlay)
			.Visibility(EVisibility::SelfHitTestInvisible)
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(36.f, 28.f)
			[
				SNew(SBox)
				.Visibility(OnBench)
				[
					MakeHudText(34, Number(TEXT("hud.remaining"), [](const FMdlSortSession& Session) { return Session.GetRemaining(); }))
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(36.f, 28.f)
			[
				SNew(SVerticalBox)
				.Visibility(OnBench)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[Coins]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 8.f, 0.f, 0.f)
				[
					// 여백 클릭이 게임으로 새지 않게 버튼이 상자를 꽉 채움
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.Padding(0.f)
					.BorderBackgroundColor_Lambda([WeakMode, WeakHud]() -> FSlateColor
					{
						const bool bHovered = WeakHud.IsValid() && WeakHud->OpenButton.IsValid() && WeakHud->OpenButton->IsHovered();
						const FLinearColor Base = bHovered ? FLinearColor(0.16f, 0.16f, 0.18f, 0.9f) : FLinearColor(0.03f, 0.03f, 0.035f, 0.75f);
						if (!WeakMode.IsValid() || !WeakMode->CanBuyAny())
						{
							return Base;
						}
						const float Glow = 0.5f - 0.5f * static_cast<float>(FMath::Cos(FPlatformTime::Seconds() * 2.6));
						return FMath::Lerp(Base, FLinearColor(0.75f, 0.5f, 0.1f, 0.95f), 0.25f + 0.5f * Glow);
					})
					[
						SAssignNew(OpenButton, SButton)
						.ButtonStyle(FCoreStyle::Get(), "NoBorder")
						.IsFocusable(false)
						// 누르는 순간 처리해 게임 클릭으로 넘어가지 않음
						.ClickMethod(EButtonClickMethod::MouseDown)
						.ContentPadding(FMargin(20.f, 10.f))
						.OnClicked_Lambda([WeakMode]()
						{
							if (WeakMode.IsValid())
							{
								WeakMode->SetShopOpen(true);
							}
							return FReply::Handled();
						})
						[
							MakeHudText(22, FMdlStrings::Get(TEXT("hud.shop")))
						]
					]
				]
			]
			// 집은 왼쪽에 있으므로 오른쪽에 둠
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 36.f, 36.f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f))
				.Padding(FMargin(60.f, 30.f))
				.Visibility_Lambda([WeakMode]() { return WeakMode.IsValid() && WeakMode->IsFinished() && WeakMode->IsTourDone() && !WeakMode->IsScreenOpen() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						MakeHudText(54, FText::Format(FMdlStrings::Get(TEXT("hud.complete")), GameMode->GetStageName()))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f, 0.f, 0.f)
					[
						SNew(SBox)
						.Visibility_Lambda([WeakMode]() { return WeakMode.IsValid() && WeakMode->GetPaidBonus() > 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
						[
							MakeHudText(28, TAttribute<FText>::CreateLambda([WeakMode]()
							{
								return FText::Format(FMdlStrings::Get(TEXT("hud.bonus")), WeakMode.IsValid() ? WeakMode->GetPaidBonus() : 0);
							}), FLinearColor(1.f, 0.78f, 0.25f))
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f, 0.f, 0.f)
					[
						MakeHudText(20, FMdlStrings::Get(GameMode->HasNextStage() ? TEXT("hud.next") : TEXT("hud.last")), FLinearColor(0.8f, 0.8f, 0.8f))
					]
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)[Badge]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 44.f)
			[
				SNew(SBorder)
				.BorderImage(&PlateBrush)
				.Padding(FMargin(28.f, 15.f))
				.Visibility_Lambda([WeakMode]() { return WeakMode.IsValid() && !WeakMode->GetHint().IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					MakeHudText(22, TAttribute<FText>::CreateLambda([WeakMode]() { return WeakMode.IsValid() ? WeakMode->GetHint() : FText::GetEmpty(); }), FLinearColor(1.f, 0.9f, 0.68f))
				]
			]
			+ SOverlay::Slot()
			[
				SAssignNew(Shop, SMdlShop, GameMode)
				.Visibility(ShowOn(EMdlScreen::Shop))
			]
			+ SOverlay::Slot()
			[
				SAssignNew(Postcard, SMdlPostcard, GameMode)
				.Visibility(ShowOn(EMdlScreen::Postcard))
			]
			+ SOverlay::Slot()
			[
				SAssignNew(Gift, SMdlGift, GameMode)
				.Visibility(ShowOn(EMdlScreen::Gift))
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 40.f)
			[
				// 진열장에서는 화면 어디든 클릭할 수 있게 안내만 띄움
				SNew(SBox)
				.Visibility_Lambda([WeakMode]() { return WeakMode.IsValid() && WeakMode->GetScreen() == EMdlScreen::Showcase && WeakMode->GetMenu() == EMdlMenu::None ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					MakeHudText(24, TAttribute<FText>::CreateLambda([WeakMode]()
					{
						const bool bEnding = WeakMode.IsValid() && !WeakMode->HasNextStage();
						const bool bLit = WeakMode.IsValid() && WeakMode->GetShowcase() && WeakMode->GetShowcase()->IsDone();
						return FMdlStrings::Get(!bEnding ? TEXT("showcase.next") : bLit ? TEXT("showcase.letter") : TEXT("showcase.ending"));
					}))
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.f, 32.f, 36.f, 0.f)
			[
				SNew(SBox)
				.Visibility_Lambda([WeakMode]() { return WeakMode.IsValid() && WeakMode->GetScreen() == EMdlScreen::Showcase && WeakMode->GetMenu() == EMdlMenu::None ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
				[
					MdlUi::Tag(TEXT("gallery"), MdlUi::MakeButton(FMdlStrings::Get(TEXT("gallery.open")), [WeakMode]()
					{
						if (WeakMode.IsValid())
						{
							WeakMode->OpenMenu(EMdlMenu::Gallery);
						}
					}))
				]
			]
			+ SOverlay::Slot()
			[
				SNew(SMdlEnding, GameMode)
				.Visibility(ShowOn(EMdlScreen::Ending))
			]
			+ SOverlay::Slot()
			[
				SNew(SMdlMenu, GameMode)
			]
		];
	Viewport->AddViewportWidgetContent(Root.ToSharedRef());
}

void AMdlHud::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Root.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(Root.ToSharedRef());
		}
		OpenButton.Reset();
		Shop.Reset();
		Postcard.Reset();
		Gift.Reset();
		Root.Reset();
	}
	Super::EndPlay(Reason);
}

void AMdlHud::ClickOpenButton() const
{
	if (OpenButton.IsValid())
	{
		const FGeometry& Geometry = OpenButton->GetTickSpaceGeometry();
		MdlUi::SendClick(FVector2D(Geometry.LocalToAbsolute(Geometry.GetLocalSize() * 0.5f)));
	}
}

void AMdlHud::ClickShopButton(int32 Index) const
{
	if (Shop.IsValid())
	{
		MdlUi::SendClick(Shop->GetButtonCenter(Index));
	}
}

void AMdlHud::ClickContinue() const
{
	const AMdlGameMode* GameMode = GetWorld()->GetAuthGameMode<AMdlGameMode>();
	if (Postcard.IsValid() && GameMode->GetScreen() == EMdlScreen::Postcard)
	{
		MdlUi::SendClick(Postcard->GetButtonCenter());
	}
	else if (Gift.IsValid() && GameMode->GetScreen() == EMdlScreen::Gift)
	{
		MdlUi::SendClick(Gift->GetButtonCenter());
	}
}

void AMdlHud::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	CoinPulse = FMath::Max(0.f, CoinPulse - DeltaSeconds * 6.f);
	if (AMdlGameMode* GameMode = GetWorld()->GetAuthGameMode<AMdlGameMode>())
	{
		const int32 Coins = GameMode->GetSession().GetCoins();
		CoinPulse = Coins > LastCoins ? 1.f : CoinPulse;
		LastCoins = Coins;
	}
}

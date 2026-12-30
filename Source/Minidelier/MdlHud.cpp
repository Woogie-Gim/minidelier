#include "MdlHud.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "MdlGameMode.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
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
			.ShadowOffset(FVector2D(1.5, 1.5))
			.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.6f))
			.Text(MoveTemp(Text));
	}
}

void AMdlHud::BeginPlay()
{
	Super::BeginPlay();

	AMdlGameMode* GameMode = GetWorld()->GetAuthGameMode<AMdlGameMode>();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!GameMode || !GameMode->IsReady() || !Viewport)
	{
		return;
	}

	const TWeakObjectPtr<AMdlGameMode> WeakMode(GameMode);
	const TWeakObjectPtr<AMdlHud> WeakHud(this);
	const TWeakObjectPtr<UGameViewportClient> WeakViewport(Viewport);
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

	Root = SNew(SDPIScaler)
		.Visibility(EVisibility::HitTestInvisible)
		.DPIScale_Lambda([WeakViewport]()
		{
			FVector2D Size(1920.0, 1080.0);
			if (WeakViewport.IsValid())
			{
				WeakViewport->GetViewportSize(Size);
			}
			return FMath::Max(0.4f, static_cast<float>(Size.Y / 1080.0));
		})
		[
			SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(36.f, 28.f)
			[
				MakeHudText(34, Number(TEXT("hud.remaining"), [](const FMdlSortSession& Session) { return Session.GetRemaining(); }))
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(36.f, 28.f)
			[
				Coins
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f))
				.Padding(FMargin(60.f, 30.f))
				.Visibility_Lambda([WeakMode]() { return WeakMode.IsValid() && WeakMode->IsFinished() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						MakeHudText(54, FText::Format(FMdlStrings::Get(TEXT("hud.complete")), GameMode->GetStageName()))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 12.f, 0.f, 0.f)
					[
						MakeHudText(20, FMdlStrings::Get(TEXT("hud.restart")), FLinearColor(0.8f, 0.8f, 0.8f))
					]
				]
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
		Root.Reset();
	}
	Super::EndPlay(Reason);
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

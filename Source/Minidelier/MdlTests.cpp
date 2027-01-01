#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "MdlData.h"
#include "MdlDrawerCabinet.h"
#include "MdlHeightField.h"
#include "MdlHints.h"
#include "MdlHouse.h"
#include "MdlHouseSettle.h"
#include "MdlPace.h"
#include "Kismet/GameplayStatics.h"
#include "MdlPartPile.h"
#include "MdlSaveGame.h"
#include "MdlSaveStore.h"
#include "MdlSettings.h"
#include "MdlSortSession.h"
#include "MdlUpgrades.h"
#include "MdlViewRange.h"
#include "Misc/AutomationTest.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** 더미와 손과 서랍의 합이 전체와 같은지 */
	bool IsConserved(const FMdlSortSession& Session)
	{
		int32 Sum = Session.GetHeldCount();
		for (int32 Kind = 0; Kind < Session.GetNumKinds(); ++Kind)
		{
			Sum += Session.GetInPile(Kind) + Session.GetDeposited(Kind);
		}
		return Sum == Session.GetTotal();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlSessionPickTest, "Minidelier.SortSession.Pick", TestFlags)
bool FMdlSessionPickTest::RunTest(const FString& Parameters)
{
	FMdlSortSession Session;
	Session.Init({ 3, 1 }, 2, 4);

	TestFalse(TEXT("없는 종류는 집지 못함"), Session.TryPick(5));
	TestTrue(TEXT("첫 부품 집기"), Session.TryPick(0));
	TestFalse(TEXT("다른 종류는 함께 못 듦"), Session.TryPick(1));
	TestTrue(TEXT("같은 종류 연속 집기"), Session.TryPick(0));
	TestFalse(TEXT("손 용량 초과"), Session.TryPick(0));
	TestEqual(TEXT("더미 수량"), Session.GetInPile(0), 1);
	TestTrue(TEXT("수량 보존"), IsConserved(Session));

	TestEqual(TEXT("내려놓은 수"), Session.DropAll(), 2);
	TestEqual(TEXT("더미로 복귀"), Session.GetInPile(0), 3);
	TestEqual(TEXT("손 비움"), Session.GetHeldKind(), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("빈손 내려놓기"), Session.DropAll(), 0);

	Session.SetHandCapacity(3);
	TestTrue(TEXT("용량을 늘리면 3개까지"), Session.TryPick(0) && Session.TryPick(0) && Session.TryPick(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlSessionClickTest, "Minidelier.SortSession.Click", TestFlags)
bool FMdlSessionClickTest::RunTest(const FString& Parameters)
{
	constexpr int32 None = INDEX_NONE;
	for (const int32 Capacity : { 1, 3, 6 })
	{
		FMdlSortSession Session;
		Session.Init({ 10, 10 }, Capacity, 4);
		TestTrue(TEXT("빈손으로 부품 클릭은 집기"), Session.GetClickAction(None, 0) == EMdlClickAction::Pick);
		TestTrue(TEXT("빈손으로 빈 곳 클릭은 무시"), Session.GetClickAction(None, None) == EMdlClickAction::None);
		TestTrue(TEXT("빈손으로 서랍 클릭은 무시"), Session.GetClickAction(0, None) == EMdlClickAction::None);

		for (int32 Count = 1; Count <= Capacity; ++Count)
		{
			Session.TryPick(0);
			const EMdlClickAction Same = Count < Capacity ? EMdlClickAction::Pick : EMdlClickAction::Cancel;
			TestTrue(TEXT("같은 종류는 여유가 있으면 집기, 가득 차면 취소"), Session.GetClickAction(None, 0) == Same);
			TestTrue(TEXT("다른 종류 클릭은 취소"), Session.GetClickAction(None, 1) == EMdlClickAction::Cancel);
			TestTrue(TEXT("빈 곳 클릭은 취소"), Session.GetClickAction(None, None) == EMdlClickAction::Cancel);
			TestTrue(TEXT("맞는 서랍 클릭은 넣기"), Session.GetClickAction(0, None) == EMdlClickAction::Deposit);
			TestTrue(TEXT("틀린 서랍 클릭도 넣기"), Session.GetClickAction(1, 0) == EMdlClickAction::Deposit);
		}

		// 가득 찬 채 끌면 집기만 거절되고 손은 그대로
		TestFalse(TEXT("가득 차면 더 집지 않음"), Session.TryPick(0));
		TestEqual(TEXT("손에 유지"), Session.GetHeldCount(), Capacity);
		TestEqual(TEXT("모두 취소"), Session.DropAll(), Capacity);
		TestEqual(TEXT("더미 수량 복구"), Session.GetInPile(0), 10);
		TestEqual(TEXT("코인 변화 없음"), Session.GetCoins(), 0);
		TestTrue(TEXT("수량 보존"), IsConserved(Session));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlPileRestoreTest, "Minidelier.PartPile.Restore", TestFlags)
bool FMdlPileRestoreTest::RunTest(const FString& Parameters)
{
	FMdlDatabase Database;
	FString Error;
	if (!TestTrue(TEXT("데이터 읽기"), Database.Load(Error)))
	{
		return false;
	}
	const FMdlStageDef& Stage = Database.Stages[0];
	TArray<FMdlPartDef> Kinds;
	for (const FName PartId : Stage.PartIds)
	{
		Kinds.Add(*Database.FindPart(PartId));
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	AMdlPartPile* Pile = World->SpawnActor<AMdlPartPile>();
	Pile->Build(Kinds, Stage.Counts, Stage.PileSeed, Stage.PileCenter, Stage.PileHalf);

	int32 Total = 0;
	for (const int32 Count : Stage.Counts)
	{
		Total += Count;
	}
	const auto Settle = [this, Pile]()
	{
		for (int32 Frame = 0; Frame < 1800 && Pile->IsSettling(); ++Frame)
		{
			Pile->Tick(1.f / 60.f);
		}
		TestFalse(TEXT("더미가 멈춤"), Pile->IsSettling());
	};
	Settle();

	TArray<FVector> Before;
	for (int32 Item = 0; Item < Total; ++Item)
	{
		Before.Add(Pile->GetItemLocation(Item));
	}

	const FTransform Hand(FQuat::Identity, FVector(-40.0, -30.0, 14.0));
	for (const int32 Capacity : { 1, 3, 6 })
	{
		for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
		{
			TArray<int32> Taken;
			TArray<FTransform> Poses;
			for (int32 Item = 0; Item < Total && Taken.Num() < Capacity; ++Item)
			{
				if (Pile->GetKind(Item) == Kind)
				{
					Taken.Add(Item);
					Poses.Add(Pile->Take(Item));
					// 위 부품이 내려앉는 도중에도 이어서 집음
					Pile->Tick(1.f / 60.f);
				}
			}
			for (const int32 Item : Taken)
			{
				Pile->Restore(Item, Hand);
			}
			Settle();

			int32 Moved = 0;
			for (int32 Item = 0; Item < Total; ++Item)
			{
				Moved += !Pile->GetItemLocation(Item).Equals(Before[Item], 0.05);
			}
			TestEqual(FString::Printf(TEXT("손 %d개, 종류 %d: 자리가 바뀐 부품"), Capacity, Kind), Moved, 0);

			// 자석 범위 판정
			const FVector2D Center(Before[Taken[0]]);
			for (const double Radius : { 6.0, 10.0, 15.0, 22.0 })
			{
				int32 Expected = 0;
				for (int32 Item = 0; Item < Total; ++Item)
				{
					Expected += Pile->GetKind(Item) == Kind && FVector2D::Distance(FVector2D(Before[Item]), Center) <= Radius;
				}
				const TArray<int32> Near = Pile->FindNear(Kind, Center, Radius);
				TestEqual(TEXT("범위 안 같은 종류 수"), Near.Num(), Expected);
				TestEqual(TEXT("가장 가까운 것이 먼저"), Near[0], Taken[0]);
			}

			const FTransform Again = Pile->Take(Taken[0]);
			TestTrue(TEXT("방향도 그대로"), Again.GetRotation().AngularDistance(Poses[0].GetRotation()) < 0.03);
			Pile->Restore(Taken[0], Again);
			Settle();
		}
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlSessionDepositTest, "Minidelier.SortSession.Deposit", TestFlags)
bool FMdlSessionDepositTest::RunTest(const FString& Parameters)
{
	FMdlSortSession Session;
	Session.Init({ 2, 2 }, 5, 4);

	TestTrue(TEXT("빈손 넣기는 무시"), Session.TryDeposit(0) == EMdlDepositResult::Ignored);
	Session.TryPick(0);
	Session.TryPick(0);
	TestTrue(TEXT("없는 서랍은 무시"), Session.TryDeposit(9) == EMdlDepositResult::Ignored);
	TestEqual(TEXT("무시하면 손에 유지"), Session.GetHeldCount(), 2);

	TestTrue(TEXT("정답"), Session.TryDeposit(0) == EMdlDepositResult::Correct);
	TestEqual(TEXT("코인 1개"), Session.GetCoins(), 1);
	TestEqual(TEXT("연속 1"), Session.GetStreak(), 1);

	TestTrue(TEXT("오답"), Session.TryDeposit(1) == EMdlDepositResult::Wrong);
	TestEqual(TEXT("오답은 코인 유지"), Session.GetCoins(), 1);
	TestEqual(TEXT("오답은 연속 초기화"), Session.GetStreak(), 0);
	TestEqual(TEXT("오답 부품은 더미로"), Session.GetInPile(0), 1);
	TestEqual(TEXT("남은 수"), Session.GetRemaining(), 3);
	TestTrue(TEXT("수량 보존"), IsConserved(Session));

	Session.TryPick(0);
	TestTrue(TEXT("종류 완료"), Session.TryDeposit(0) == EMdlDepositResult::KindCompleted);
	TestTrue(TEXT("완료 표시"), Session.IsKindComplete(0));
	TestFalse(TEXT("스테이지는 진행 중"), Session.IsStageComplete());
	TestEqual(TEXT("절반이면 2단계"), Session.GetHouseStep(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlSessionStageTest, "Minidelier.SortSession.FullStage", TestFlags)
bool FMdlSessionStageTest::RunTest(const FString& Parameters)
{
	FMdlDatabase Database;
	FString Error;
	if (!TestTrue(TEXT("데이터 읽기"), Database.Load(Error)))
	{
		AddError(Error);
		return false;
	}

	const FMdlStageDef& Stage = Database.Stages[0];
	FMdlSortSession Session;
	Session.Init(Stage.Counts, Database.GetBaseHandCapacity(), Stage.HouseSteps);
	TestEqual(TEXT("1스테이지 부품 수"), Session.GetTotal(), 120);
	TestEqual(TEXT("1스테이지 종류 수"), Session.GetNumKinds(), 8);
	TestEqual(TEXT("1스테이지 집 단계"), Session.GetHouseSteps(), 4);

	// 오답을 섞어 끝까지 진행
	FRandomStream Random(7);
	int32 Guard = 0;
	int32 KindsDone = 0;
	int32 StagesDone = 0;
	int32 LastStep = 0;
	while (!Session.IsStageComplete() && ++Guard < 100000)
	{
		const int32 Kind = Random.RandHelper(Session.GetNumKinds());
		while (Session.TryPick(Kind)) {}
		while (Session.GetHeldCount() > 0)
		{
			const int32 Drawer = Random.FRand() < 0.2f ? Random.RandHelper(Session.GetNumKinds()) : Kind;
			const EMdlDepositResult Result = Session.TryDeposit(Drawer);
			KindsDone += Result == EMdlDepositResult::KindCompleted || Result == EMdlDepositResult::StageCompleted;
			StagesDone += Result == EMdlDepositResult::StageCompleted;
		}
		if (!IsConserved(Session) || Session.GetHouseStep() < LastStep)
		{
			AddError(TEXT("수량 또는 집 단계가 어긋남"));
			return false;
		}
		LastStep = Session.GetHouseStep();
	}

	TestTrue(TEXT("스테이지 완료"), Session.IsStageComplete());
	TestEqual(TEXT("종류 완료 횟수"), KindsDone, 8);
	TestEqual(TEXT("스테이지 완료 횟수"), StagesDone, 1);
	TestEqual(TEXT("코인은 부품 수와 같음"), Session.GetCoins(), 120);
	TestEqual(TEXT("남은 부품 없음"), Session.GetRemaining(), 0);
	TestEqual(TEXT("집 완성"), Session.GetHouseStep(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlSessionHouseStepTest, "Minidelier.SortSession.HouseStep", TestFlags)
bool FMdlSessionHouseStepTest::RunTest(const FString& Parameters)
{
	// 8종 균등이면 한 종류마다 12.5%
	FMdlSortSession Session;
	Session.Init({ 1, 1, 1, 1, 1, 1, 1, 1 }, 1, 8);
	for (int32 Kind = 0; Kind < 8; ++Kind)
	{
		TestEqual(TEXT("완료 전 단계"), Session.GetHouseStep(), Kind);
		Session.TryPick(Kind);
		Session.TryDeposit(Kind);
	}
	TestEqual(TEXT("최종 단계"), Session.GetHouseStep(), 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlUpgradesTest, "Minidelier.Upgrades", TestFlags)
bool FMdlUpgradesTest::RunTest(const FString& Parameters)
{
	FMdlDatabase Database;
	FString Error;
	if (!TestTrue(TEXT("데이터 읽기"), Database.Load(Error)))
	{
		AddError(Error);
		return false;
	}
	const FMdlToolDef& Palm = *Database.FindTool(TEXT("palm"));
	const FMdlToolDef& Tweezers = *Database.FindTool(TEXT("tweezers"));
	const FMdlToolDef& Magnet = *Database.FindTool(TEXT("magnet"));

	const TArray<float> Intervals = { 0.35f, 0.26f, 0.19f, 0.14f, 0.10f };
	const TArray<float> Radii = { 0.f, 6.f, 10.f, 15.f, 22.f };
	const TArray<float> Hands = { 1.f, 3.f, 6.f, 10.f, 15.f, 25.f };
	for (int32 Level = 0; Level < 5; ++Level)
	{
		TestEqual(TEXT("핀셋 간격"), Tweezers.GetValue(Level), Intervals[Level]);
		TestEqual(TEXT("자석 반경"), Magnet.GetValue(Level), Radii[Level]);
	}
	for (int32 Level = 0; Level < 6; ++Level)
	{
		TestEqual(TEXT("손바닥 개수"), Palm.GetValue(Level), Hands[Level]);
	}

	FMdlUpgrades Upgrades;
	int32 Coins = 1000;
	TestFalse(TEXT("손바닥 없이 핀셋 구매 불가"), Upgrades.TryBuy(Tweezers, 2, Coins));
	TestFalse(TEXT("손바닥 없이 자석 구매 불가"), Upgrades.TryBuy(Magnet, 2, Coins));
	TestEqual(TEXT("거절되면 코인 유지"), Coins, 1000);
	TestTrue(TEXT("1스테이지 자석은 조건 둘 다 표시"), Upgrades.GetOffer(Magnet, 1, Coins).bNeedsStage && Upgrades.GetOffer(Magnet, 1, Coins).bNeedsTool);

	Coins = 19;
	TestFalse(TEXT("코인이 모자라면 구매 불가"), Upgrades.TryBuy(Palm, 1, Coins));
	TestEqual(TEXT("모자란 수"), Upgrades.GetOffer(Palm, 1, Coins).Short, 1);
	Coins = 20;
	TestTrue(TEXT("딱 맞으면 구매"), Upgrades.TryBuy(Palm, 1, Coins));
	TestEqual(TEXT("비용 차감"), Coins, 0);

	Coins = 1000;
	TestFalse(TEXT("1스테이지에서 자석 구매 불가"), Upgrades.TryBuy(Magnet, 1, Coins));
	TestTrue(TEXT("손바닥 뒤에는 핀셋 구매"), Upgrades.TryBuy(Tweezers, 1, Coins));
	TestTrue(TEXT("2스테이지에서 자석 구매"), Upgrades.TryBuy(Magnet, 2, Coins));
	TestEqual(TEXT("비용 합계"), Coins, 1000 - 25);
	TestEqual(TEXT("자석 첫 단계"), Upgrades.GetLevel(Magnet.Id), 1);

	Coins = 100000;
	while (Upgrades.TryBuy(Palm, 1, Coins)) {}
	TestEqual(TEXT("마지막 단계까지"), Upgrades.GetLevel(Palm.Id), 5);
	TestEqual(TEXT("손바닥 나머지 비용"), 100000 - Coins, 1100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlSaveTest, "Minidelier.Save", TestFlags)
bool FMdlSaveTest::RunTest(const FString& Parameters)
{
	FMdlDatabase Database;
	FString Error;
	if (!TestTrue(TEXT("데이터 읽기"), Database.Load(Error)))
	{
		return false;
	}
	for (const FMdlStageDef& Stage : Database.Stages)
	{
		// 서랍마다 다르게 채우고 첫 서랍은 끝까지
		FMdlSortSession Session;
		Session.Init(Stage.Counts, 1, Stage.HouseSteps);
		for (int32 Kind = 0; Kind < Stage.Counts.Num(); ++Kind)
		{
			const int32 Count = Kind == 0 ? Stage.Counts[0] : Kind % Stage.Counts[Kind];
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Session.TryPick(Kind);
				Session.TryDeposit(Kind);
			}
		}
		// 손에 든 부품은 더미로 저장
		Session.TryPick(1);
		FMdlUpgrades Upgrades;
		Upgrades.SetLevel(*Database.FindTool(TEXT("palm")), 2);
		Upgrades.SetLevel(*Database.FindTool(TEXT("magnet")), 1);

		UMdlSaveGame* Save = NewObject<UMdlSaveGame>();
		Save->Write(Stage, Session, Upgrades);
		Save->bIntroSeen = true;
		Save->ActiveSeconds = 754.f;
		Save->bBonusPaid = true;
		Save->SeenHints = { TEXT("hint.mark") };
		TArray<uint8> Bytes;
		TestTrue(TEXT("저장"), UGameplayStatics::SaveGameToMemory(Save, Bytes));
		const UMdlSaveGame* Loaded = Cast<UMdlSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
		if (!TestNotNull(TEXT("불러오기"), Loaded))
		{
			return false;
		}

		FMdlSortSession Restored;
		Restored.Init(Stage.Counts, 1, Stage.HouseSteps);
		FMdlUpgrades RestoredUpgrades;
		Loaded->Read(Database, Stage, Restored, RestoredUpgrades);
		TestTrue(TEXT("스테이지"), Loaded->StageId == Stage.Id);
		TestTrue(TEXT("엽서를 본 기록"), Loaded->bIntroSeen);
		TestEqual(TEXT("조작 시간"), Loaded->ActiveSeconds, 754.f);
		TestTrue(TEXT("보너스를 받은 기록"), Loaded->bBonusPaid);
		TestTrue(TEXT("본 안내"), Loaded->SeenHints == TArray<FName>({ TEXT("hint.mark") }));
		TestEqual(TEXT("완성 전의 집 수"), Loaded->CountHouses(Database), Stage.Number - 1);
		for (int32 Kind = 0; Kind < Stage.Counts.Num(); ++Kind)
		{
			TestEqual(TEXT("서랍 수량"), Restored.GetDeposited(Kind), Session.GetDeposited(Kind));
		}
		TestEqual(TEXT("남은 수"), Restored.GetRemaining(), Session.GetRemaining());
		TestEqual(TEXT("코인"), Restored.GetCoins(), Session.GetCoins());
		TestEqual(TEXT("집 단계"), Restored.GetHouseStep(), Session.GetHouseStep());
		TestEqual(TEXT("손바닥 단계"), RestoredUpgrades.GetLevel(TEXT("palm")), 2);
		TestEqual(TEXT("자석 단계"), RestoredUpgrades.GetLevel(TEXT("magnet")), 1);
		TestTrue(TEXT("수량 보존"), IsConserved(Restored));

		for (int32 Kind = 0; Kind < Stage.Counts.Num(); ++Kind)
		{
			Save->Deposited.Add(Stage.PartIds[Kind], Stage.Counts[Kind]);
		}
		TestEqual(TEXT("완성한 뒤의 집 수"), Save->CountHouses(Database), Stage.Number);
		// 가격이 바뀌어도 산 단계는 그대로
		FMdlUpgrades Full;
		for (const FMdlToolDef& Tool : Database.Tools)
		{
			Save->ToolLevels.Add(Tool.Id, Tool.Costs.Num());
		}
		Save->Read(Database, Stage, Restored, Full);
		for (const FMdlToolDef& Tool : Database.Tools)
		{
			TestEqual(TEXT("끝까지 산 도구"), Full.GetLevel(Tool.Id), Tool.Costs.Num());
		}
		Save->StageId = TEXT("unknown");
		TestEqual(TEXT("모르는 스테이지의 집 수"), Save->CountHouses(Database), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlSaveStoreTest, "Minidelier.SaveStore", TestFlags)
bool FMdlSaveStoreTest::RunTest(const FString& Parameters)
{
	AddExpectedMessagePlain(TEXT("저장 파일을 읽지 못함"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
	const FString Name = TEXT("MdlTest_A");
	const FString Other = TEXT("MdlTest_B");
	const FString Old = TEXT("MdlTest_Old");
	const auto Clean = [&]()
	{
		for (const FString& Each : { Name, Other, Old })
		{
			FMdlSaveStore::Delete(Each);
		}
	};
	const auto Make = [](int32 Coins)
	{
		UMdlSaveGame* Game = NewObject<UMdlSaveGame>();
		Game->StageId = TEXT("country_cabin");
		Game->Deposited.Add(TEXT("brick_red"), 7);
		Game->ToolLevels.Add(TEXT("palm"), 1);
		Game->Coins = Coins;
		Game->ActiveSeconds = 90.f;
		Game->TotalSeconds = 4000.f;
		Game->SavedAt = FDateTime(2026, 12, 31, 19, 41);
		Game->Picture = { 1, 2, 3, 250 };
		return Game;
	};
	EMdlSaveState State = EMdlSaveState::Ok;
	Clean();
	TestNull(TEXT("빈 칸"), FMdlSaveStore::Load(Name, State));
	TestTrue(TEXT("빈 칸 상태"), State == EMdlSaveState::Empty);

	// 적은 그대로 돌아오고 다른 칸은 그대로
	TestTrue(TEXT("저장"), FMdlSaveStore::Save(Name, *Make(10)));
	TestTrue(TEXT("다른 칸 저장"), FMdlSaveStore::Save(Other, *Make(99)));
	const UMdlSaveGame* Loaded = FMdlSaveStore::Load(Name, State);
	if (!TestNotNull(TEXT("불러오기"), Loaded))
	{
		return false;
	}
	TestTrue(TEXT("정상 상태"), State == EMdlSaveState::Ok);
	TestEqual(TEXT("스테이지"), Loaded->StageId, FName(TEXT("country_cabin")));
	TestEqual(TEXT("수량"), Loaded->Deposited.FindRef(TEXT("brick_red")), 7);
	TestEqual(TEXT("도구"), Loaded->ToolLevels.FindRef(TEXT("palm")), 1);
	TestEqual(TEXT("코인"), Loaded->Coins, 10);
	TestEqual(TEXT("플레이 시간"), Loaded->TotalSeconds, 4000.f);
	TestTrue(TEXT("저장 시각"), Loaded->SavedAt == FDateTime(2026, 12, 31, 19, 41));
	TestTrue(TEXT("그림"), Loaded->Picture == TArray<uint8>({ 1, 2, 3, 250 }));

	// 어디가 깨져도 멈추지 않고 앞 저장으로 돌아감
	TestTrue(TEXT("두 번째 저장"), FMdlSaveStore::Save(Name, *Make(20)));
	const FString Path = FMdlSaveStore::GetPath(Name);
	TArray<uint8> Good;
	FFileHelper::LoadFileToArray(Good, *Path);
	for (int32 At = 0; At < Good.Num(); At += 13)
	{
		TArray<uint8> Bad = Good;
		Bad[At] ^= 0x5A;
		FFileHelper::SaveArrayToFile(Bad, *Path);
		Loaded = FMdlSaveStore::Load(Name, State);
		TestTrue(FString::Printf(TEXT("%d번째 값이 바뀐 파일"), At), Loaded && Loaded->Coins == 10 && State == EMdlSaveState::Recovered);
		Bad = TArray<uint8>(Good.GetData(), At);
		FFileHelper::SaveArrayToFile(Bad, *Path);
		Loaded = FMdlSaveStore::Load(Name, State);
		TestTrue(FString::Printf(TEXT("%d에서 잘린 파일"), At), Loaded && Loaded->Coins == 10 && State == EMdlSaveState::Recovered);
	}
	// 깨진 파일 위에 저장해도 멀쩡한 앞 저장을 버리지 않음
	TestTrue(TEXT("깨진 뒤 저장"), FMdlSaveStore::Save(Name, *Make(30)));
	Loaded = FMdlSaveStore::Load(Name, State);
	TestTrue(TEXT("새 저장"), Loaded && Loaded->Coins == 30 && State == EMdlSaveState::Ok);
	FFileHelper::SaveStringToFile(TEXT("broken"), *Path);
	Loaded = FMdlSaveStore::Load(Name, State);
	TestTrue(TEXT("앞 저장이 남음"), Loaded && Loaded->Coins == 10);
	FFileHelper::SaveStringToFile(TEXT("broken"), *(Path + TEXT(".bak")));
	TestNull(TEXT("둘 다 깨짐"), FMdlSaveStore::Load(Name, State));
	TestTrue(TEXT("깨진 상태"), State == EMdlSaveState::Broken);
	Loaded = FMdlSaveStore::Load(Other, State);
	TestTrue(TEXT("다른 칸은 그대로"), Loaded && Loaded->Coins == 99 && State == EMdlSaveState::Ok);
	FMdlSaveStore::Delete(Name);
	FMdlSaveStore::Load(Name, State);
	TestTrue(TEXT("삭제"), State == EMdlSaveState::Empty);

	// 칸이 생기기 전의 저장
	UMdlSaveGame* Before = Make(55);
	Before->SavedAt = FDateTime();
	Before->TotalSeconds = 0.f;
	Before->Picture.Reset();
	TArray<uint8> Raw;
	UGameplayStatics::SaveGameToMemory(Before, Raw);
	FFileHelper::SaveArrayToFile(Raw, *FMdlSaveStore::GetPath(Old));
	TestFalse(TEXT("쓰고 있는 칸으로는 옮기지 않음"), FMdlSaveStore::MoveOld(Old, Other));
	TestTrue(TEXT("빈 칸으로 옮김"), FMdlSaveStore::MoveOld(Old, Name));
	Loaded = FMdlSaveStore::Load(Name, State);
	TestTrue(TEXT("옮긴 저장"), Loaded && Loaded->Coins == 55 && State == EMdlSaveState::Ok);
	TestTrue(TEXT("옮긴 저장의 시간"), Loaded && Loaded->TotalSeconds == 90.f && (FDateTime::Now() - Loaded->SavedAt).GetDuration() < FTimespan::FromMinutes(5));
	FMdlSaveStore::Load(Old, State);
	TestTrue(TEXT("옛 자리는 비움"), State == EMdlSaveState::Empty);
	TestFalse(TEXT("두 번 옮기지 않음"), FMdlSaveStore::MoveOld(Old, Name));
	for (int32 Size = 0; Size < Raw.Num(); Size += 7)
	{
		FFileHelper::SaveArrayToFile(TArray<uint8>(Raw.GetData(), Size), *Path);
		TestNull(FString::Printf(TEXT("%d에서 잘린 옛 저장"), Size), FMdlSaveStore::Load(Name, State));
	}
	Clean();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlSettingsTest, "Minidelier.Settings", TestFlags)
bool FMdlSettingsTest::RunTest(const FString& Parameters)
{
	FMdlSettings::Load();
	const float Before[] = { FMdlSettings::GetVolume(), FMdlSettings::GetMusicVolume(), FMdlSettings::GetCameraSpeed() };
	const bool bSeen = FMdlSettings::IsHelpSeen();
	const int32 FrameLimit = FMdlSettings::GetFrameLimit();
	const auto Set = [](float Volume, float Music, float Speed, bool bHelp)
	{
		FMdlSettings::SetVolume(Volume);
		FMdlSettings::SetMusicVolume(Music);
		FMdlSettings::SetCameraSpeed(Speed);
		FMdlSettings::SetHelpSeen(bHelp);
	};
	Set(0.35f, 0.15f, 1.65f, true);
	FMdlSettings::SetFrameLimit(30);
	FMdlSettings::Save();
	Set(1.f, 1.f, 1.f, false);
	FMdlSettings::SetFrameLimit(0);
	TestEqual(TEXT("프레임 제한 없음"), FMdlSettings::GetFrameLimit(), 0);
	FMdlSettings::Load();
	TestEqual(TEXT("효과음"), FMdlSettings::GetVolume(), 0.35f, 0.001f);
	TestEqual(TEXT("배경음악"), FMdlSettings::GetMusicVolume(), 0.15f, 0.001f);
	TestEqual(TEXT("카메라 속도"), FMdlSettings::GetCameraSpeed(), 1.65f, 0.001f);
	TestEqual(TEXT("프레임 제한"), FMdlSettings::GetFrameLimit(), 30);
	TestTrue(TEXT("게임 방법을 본 기록"), FMdlSettings::IsHelpSeen());
	// 쓰는 도중에 꺼져 파일이 깨지거나 없어져도 앞 설정을 읽음
	Set(0.5f, 0.5f, 1.f, true);
	FMdlSettings::Save();
	const FString Path = FMdlSaveStore::GetPath(TEXT("MdlSettings"));
	FFileHelper::SaveStringToFile(TEXT("broken"), *Path);
	FMdlSettings::Load();
	TestEqual(TEXT("깨진 뒤 효과음"), FMdlSettings::GetVolume(), 0.35f, 0.001f);
	IFileManager::Get().Delete(*Path, false, false, true);
	FMdlSettings::Load();
	TestEqual(TEXT("없어진 뒤 카메라 속도"), FMdlSettings::GetCameraSpeed(), 1.65f, 0.001f);
	Set(9.f, -9.f, 9.f, false);
	TestEqual(TEXT("효과음 한계"), FMdlSettings::GetVolume(), 1.f);
	TestEqual(TEXT("배경음악 한계"), FMdlSettings::GetMusicVolume(), 0.f);
	TestEqual(TEXT("카메라 속도 한계"), FMdlSettings::GetCameraSpeed(), FMdlSettings::MaxCameraSpeed);
	FMdlSettings::SetFrameLimit(45);
	TestEqual(TEXT("목록에 없는 프레임 제한"), FMdlSettings::GetFrameLimit(), 60);
	// 프레임 제한이 없던 때의 설정 파일
	const FTCHARToUTF8 Old(TEXT("EffectVolume=0.5\nMusicVolume=0.5\nCameraSpeed=1.0\nHelpSeen=1\n"));
	FMdlSaveStore::WriteBytes(TEXT("MdlSettings"), TArray<uint8>(reinterpret_cast<const uint8*>(Old.Get()), Old.Length()));
	FMdlSettings::SetFrameLimit(0);
	FMdlSettings::Load();
	TestEqual(TEXT("앞 버전 설정의 프레임 제한"), FMdlSettings::GetFrameLimit(), 60);
	FMdlSettings::SetFrameLimit(FrameLimit);
	Set(Before[0], Before[1], Before[2], bSeen);
	FMdlSettings::Save();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlDesignDataTest, "Minidelier.DesignData", TestFlags)
bool FMdlDesignDataTest::RunTest(const FString& Parameters)
{
	FMdlDatabase Database;
	FString Error;
	if (!TestTrue(TEXT("데이터 읽기"), Database.Load(Error)))
	{
		AddError(Error);
		return false;
	}

	// 기획서 강화 표와 대조
	const TArray<TPair<FName, int32>> ToolCosts = {
		{ TEXT("palm"), 1120 }, { TEXT("tweezers"), 695 }, { TEXT("magnet"), 1090 },
		{ TEXT("magnifier"), 250 }, { TEXT("tray"), 1600 }, { TEXT("autosorter"), 1800 } };
	int32 Sum = 0;
	for (const TPair<FName, int32>& Expected : ToolCosts)
	{
		const FMdlToolDef* Tool = Database.FindTool(Expected.Key);
		if (!TestNotNull(*Expected.Key.ToString(), Tool))
		{
			continue;
		}
		int32 Cost = 0;
		for (const int32 Value : Tool->Costs)
		{
			Cost += Value;
		}
		// 선물 상자로 받는 도구는 첫 단계가 무료
		TestEqual(TEXT("첫 단계 무료 여부"), Tool->Costs[0] == 0, Tool->UnlockStage > 1);
		TestEqual(*FString::Printf(TEXT("%s 비용 합계"), *Expected.Key.ToString()), Cost, Expected.Value);
		Sum += Cost;
	}
	TestEqual(TEXT("전체 강화 비용"), Sum, 6555);
	const TMap<FName, TArray<int32>> Prices = {
		{ TEXT("palm"), { 20, 50, 130, 300, 620 } }, { TEXT("tweezers"), { 25, 70, 180, 420 } }, { TEXT("magnet"), { 0, 120, 320, 650 } },
		{ TEXT("magnifier"), { 0, 250 } }, { TEXT("tray"), { 0, 600, 1000 } }, { TEXT("autosorter"), { 0, 700, 1100 } } };
	for (const TPair<FName, TArray<int32>>& Price : Prices)
	{
		TestTrue(Price.Key.ToString() + TEXT(" 단계별 비용"), Database.FindTool(Price.Key)->Costs == Price.Value);
	}
	// 부품 수의 10%. 마지막 스테이지는 없음
	const int32 Bonuses[] = { 12, 36, 60, 90, 130, 190, 0 };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Bonuses); ++Index)
	{
		TestEqual(FString::Printf(TEXT("%d스테이지 완성 보너스"), Index + 1), Database.GetClearBonus(Index), Bonuses[Index]);
	}
	// 기획서 스테이지 표와 대조
	const TArray<TTuple<int32, int32, int32, float>> Stages = {
		{ 120, 8, 4, 10.f }, { 360, 14, 8, 22.f }, { 600, 20, 8, 30.f }, { 900, 26, 8, 35.f }, { 1300, 32, 8, 38.f }, { 1900, 38, 8, 42.f }, { 2800, 46, 8, 48.f } };
	if (!TestEqual(TEXT("스테이지 수"), Database.Stages.Num(), Stages.Num()))
	{
		return false;
	}
	for (int32 Index = 0; Index < Stages.Num(); ++Index)
	{
		const FMdlStageDef& Stage = Database.Stages[Index];
		const FString Name = Stage.Id.ToString();
		TestEqual(*(Name + TEXT(" 부품 수")), Stage.GetTotal(), Stages[Index].Get<0>());
		TestEqual(*(Name + TEXT(" 종류 수")), Stage.PartIds.Num(), Stages[Index].Get<1>());
		TestEqual(*(Name + TEXT(" 집 단계")), Stage.HouseSteps, Stages[Index].Get<2>());
		TestEqual(*(Name + TEXT(" 평균 시간")), Stage.AverageMinutes, Stages[Index].Get<3>());
		// 짝은 바로 옆 서랍이고 같은 줄
		const int32 Columns = FMath::DivideAndRoundUp(Stage.PartIds.Num(), Stage.CabinetRows);
		for (int32 Kind = 0; Kind < Stage.PartIds.Num(); ++Kind)
		{
			const FName Pair = Database.FindPart(Stage.PartIds[Kind])->Pair;
			const int32 Other = Pair.IsNone() ? INDEX_NONE : Stage.PartIds.Find(Pair);
			if (Other != INDEX_NONE)
			{
				TestEqual(*(Name + TEXT(" 짝 서랍 간격")), FMath::Abs(Other - Kind), 1);
				TestEqual(*(Name + TEXT(" 짝 서랍 줄")), Other / Columns, Kind / Columns);
			}
		}
	}
	TestEqual(TEXT("처음 드는 개수"), Database.GetBaseHandCapacity(), 1);
	TestEqual(TEXT("처음 넣는 간격"), Database.GetBaseDepositInterval(), 0.35f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlHeightFieldTest, "Minidelier.HeightField", TestFlags)
bool FMdlHeightFieldTest::RunTest(const FString& Parameters)
{
	FMdlHeightField Field;
	Field.Init(FBox2D(FVector2D(-10, -10), FVector2D(10, 10)), 1.0);
	Field.Stamp(FVector2D::ZeroVector, 0.0, FVector2D(4, 1), 3.f);
	TestEqual(TEXT("겹치면 위에 얹힘"), Field.GetSupport(FVector2D(3, 0), 0.0, FVector2D(1, 1)), 3.f);
	TestEqual(TEXT("떨어지면 바닥"), Field.GetSupport(FVector2D(0, 5), 0.0, FVector2D(1, 1)), 0.f);
	TestEqual(TEXT("돌리기 전에는 닿지 않음"), Field.GetSupport(FVector2D(0, 5), 0.0, FVector2D(4, 1)), 0.f);
	TestEqual(TEXT("돌려서 닿음"), Field.GetSupport(FVector2D(0, 5), UE_DOUBLE_HALF_PI, FVector2D(5, 1)), 3.f);
	Field.Reset();
	TestEqual(TEXT("초기화"), Field.GetSupport(FVector2D::ZeroVector, 0.0, FVector2D(4, 1)), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlPaceTest, "Minidelier.Pace", TestFlags)
bool FMdlPaceTest::RunTest(const FString& Parameters)
{
	FMdlPace Pace;
	Pace.Init(0.f, 10.f, 30.f, 0.05f);
	const auto Run = [&Pace](int32 Seconds, bool bActed)
	{
		for (int32 Second = 0; Second < Seconds; ++Second)
		{
			Pace.Tick(1.f, bActed);
		}
	};
	Run(100, false);
	TestEqual(TEXT("첫 조작 전에는 재지 않음"), Pace.GetActiveSeconds(), 0.f);
	Run(599, true);
	TestEqual(TEXT("평균 시간 안에서는 그대로"), Pace.GetBoost(), 1.f);
	Run(3600, false);
	TestTrue(TEXT("자리 비운 시간은 최대 30초만"), Pace.GetActiveSeconds() <= 629.f);
	Pace.Init(660.f, 10.f, 30.f, 0.05f);
	TestEqual(TEXT("1분 넘기면 5%"), Pace.GetBoost(), 1.05f);
	Pace.Init(1200.f, 10.f, 30.f, 0.05f);
	TestEqual(TEXT("10분 넘기면 50%"), Pace.GetBoost(), 1.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlStringsTest, "Minidelier.Strings", TestFlags)
bool FMdlStringsTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("한국어 문구 읽기"), FMdlStrings::Load(TEXT("ko")));
	TestNotEqual(TEXT("키가 문구로 바뀜"), FMdlStrings::Get(TEXT("hud.coins")).ToString(), FString(TEXT("hud.coins")));
	FMdlDatabase Database;
	FString Error;
	if (TestTrue(TEXT("데이터 읽기"), Database.Load(Error)))
	{
		for (const FMdlStageDef& Stage : Database.Stages)
		{
			TestTrue(TEXT("엽서 문구"), FMdlStrings::Contains(Stage.PostcardKey));
			TestTrue(TEXT("규칙 문구"), FMdlStrings::Contains(TEXT("rule.") + Stage.NewRule));
			TestTrue(TEXT("평균 시간"), Stage.AverageMinutes > 0.f);
			for (const FMdlToolDef& Tool : Database.Tools)
			{
				if (Stage.Number > 1 && Tool.UnlockStage == Stage.Number)
				{
					TestTrue(TEXT("선물 문구"), FMdlStrings::Contains(TEXT("gift.") + Tool.Id.ToString()));
				}
			}
		}
	}
	for (const TCHAR* Key : { TEXT("title.name"), TEXT("title.new"), TEXT("title.continue"), TEXT("title.settings"), TEXT("title.help"), TEXT("title.quit"), TEXT("pause.resume"), TEXT("pause.save"),
		TEXT("pause.title_screen"), TEXT("slots.new"), TEXT("slots.load"), TEXT("slots.save"), TEXT("ask.new"), TEXT("ask.save"), TEXT("ask.delete"), TEXT("save.failed"), TEXT("settings.size"), TEXT("help.about"), TEXT("hud.bonus"), TEXT("hud.flip"),
		TEXT("hint.mark_twin"), TEXT("hint.pair_full"), TEXT("title.gallery"), TEXT("gallery.open"), TEXT("gallery.title"), TEXT("gallery.name"), TEXT("gallery.locked"), TEXT("gallery.locked_note"), TEXT("gallery.note"), TEXT("gallery.guide"), TEXT("gallery.turn_on"), TEXT("gallery.turn_off"), TEXT("gallery.bare"), TEXT("gallery.bare_note") })
	{
		TestTrue(Key, FMdlStrings::Contains(Key));
	}
	TestEqual(TEXT("없는 키는 그대로"), FMdlStrings::Get(TEXT("no.such.key")).ToString(), FString(TEXT("no.such.key")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlRulesTest, "Minidelier.SortSession.Rules", TestFlags)
bool FMdlRulesTest::RunTest(const FString& Parameters)
{
	// 0과 1은 짝, 2와 3은 겉모습이 같은 표지판, 4는 보통 부품
	TArray<FMdlKindRule> Rules;
	Rules.SetNum(5);
	Rules[0].Partner = 1;
	Rules[1].Partner = 0;
	Rules[2].LookGroup = Rules[3].LookGroup = 0;
	Rules[2].bManual = Rules[3].bManual = true;
	FMdlSortSession Session;
	Session.Init({ 1, 2, 1, 1, 3 }, 4, 8, Rules);
	constexpr int32 None = INDEX_NONE;

	Session.TryPick(0);
	TestTrue(TEXT("짝이 덜 찼으면 닫히지 않음"), Session.TryDeposit(0) == EMdlDepositResult::Correct);
	TestTrue(TEXT("서랍은 가득 참"), Session.IsFull(0));
	TestFalse(TEXT("완료는 아님"), Session.IsKindComplete(0));
	TestEqual(TEXT("집으로 가지 않음"), Session.GetHouseStep(), 0);
	Session.TryPick(1);
	Session.TryPick(1);
	TestTrue(TEXT("아직 하나 남음"), Session.TryDeposit(1) == EMdlDepositResult::Correct);
	TestTrue(TEXT("둘 다 차면 함께 완료"), Session.TryDeposit(1) == EMdlDepositResult::KindCompleted);
	TestTrue(TEXT("짝도 완료"), Session.IsKindComplete(0) && Session.IsKindComplete(1));
	TestEqual(TEXT("두 종류가 함께 집으로"), Session.GetHouseStep(), 3);

	Session.TryPick(2);
	TestTrue(TEXT("겉모습이 같은 표지판을 누르면 취소하지 않음"), Session.GetClickAction(None, 3) == EMdlClickAction::Lookalike);
	TestTrue(TEXT("다른 부품은 취소"), Session.GetClickAction(None, 4) == EMdlClickAction::Cancel);
	TestTrue(TEXT("반대 표식 서랍은 오답"), Session.TryDeposit(3) == EMdlDepositResult::Wrong);

	TestFalse(TEXT("기계는 표지판을 넣지 못함"), Session.CanAutoSort(2));
	TestTrue(TEXT("기계 거절"), Session.AutoSort(2) == EMdlDepositResult::Ignored);
	const int32 Coins = Session.GetCoins();
	TestTrue(TEXT("기계가 보통 부품을 넣음"), Session.AutoSort(4) == EMdlDepositResult::Correct);
	TestEqual(TEXT("기계도 코인 1개"), Session.GetCoins(), Coins + 1);
	TestTrue(TEXT("수량 보존"), IsConserved(Session));

	// 섞어 들기
	FMdlSortSession Mixed;
	Mixed.Init({ 3, 3, 3, 1 }, 5, 8, { FMdlKindRule(), FMdlKindRule(), FMdlKindRule(), Rules[2] });
	TestTrue(TEXT("한 종류"), Mixed.TryPick(0));
	TestFalse(TEXT("트레이가 없으면 섞지 못함"), Mixed.TryPick(1));
	TestFalse(TEXT("트레이가 없으면 못 씀"), Mixed.CanUseTray());
	Mixed.SetMixLimit(2);
	TestTrue(TEXT("트레이가 있으면 섞음"), Mixed.TryPick(1) && Mixed.TryPick(1));
	TestFalse(TEXT("종류 수 제한"), Mixed.TryPick(2));
	TestFalse(TEXT("손으로 넣는 부품은 섞지 못함"), Mixed.TryPick(3));
	TestEqual(TEXT("섞이면 한 종류로 보지 않음"), Mixed.GetHeldKind(), None);
	TestTrue(TEXT("트레이 사용 가능"), Mixed.CanUseTray());
	TestTrue(TEXT("섞지 못하는 부품을 누르면 취소하지 않음"), Mixed.GetClickAction(None, 3) == EMdlClickAction::CannotMix);
	TestTrue(TEXT("종류 수를 넘으면 취소"), Mixed.GetClickAction(None, 2) == EMdlClickAction::Cancel);
	TestEqual(TEXT("맞는 것이 먼저"), Mixed.ChooseDeposit(1), 1);
	TestTrue(TEXT("맞는 것부터 넣음"), Mixed.TryDeposit(1) == EMdlDepositResult::Correct);
	TestEqual(TEXT("나머지는 손에"), Mixed.GetHeldCount(), 2);
	TestTrue(TEXT("수량 보존"), IsConserved(Mixed));
	Mixed.DropAll();
	Mixed.TryPick(3);
	TestFalse(TEXT("표지판은 트레이에 못 올림"), Mixed.CanUseTray());
	TestFalse(TEXT("표지판을 들면 다른 부품을 못 섞음"), Mixed.TryPick(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlHintsTest, "Minidelier.Hints", TestFlags)
bool FMdlHintsTest::RunTest(const FString& Parameters)
{
	FMdlDatabase Database;
	FString Error;
	if (!TestTrue(TEXT("데이터 읽기"), Database.Load(Error)) || !TestTrue(TEXT("문구 읽기"), FMdlStrings::Load(TEXT("ko"))))
	{
		return false;
	}
	const auto Part = [&Database](const TCHAR* Id) -> const FMdlPartDef& { return *Database.FindPart(Id); };
	TestEqual(TEXT("표지판 집기"), FMdlHints::ForPick(Part(TEXT("plate_anchor"))), FString(TEXT("hint.mark")));
	TestEqual(TEXT("짝 집기"), FMdlHints::ForPick(Part(TEXT("tile_f"))), FString(TEXT("hint.pair")));
	TestEqual(TEXT("유리 집기"), FMdlHints::ForPick(Part(TEXT("glass_pane"))), FString(TEXT("hint.crack")));
	TestEqual(TEXT("보통 부품 집기"), FMdlHints::ForPick(Part(TEXT("brick"))), FString());
	TestEqual(TEXT("반대 표식"), FMdlHints::ForWrong(Part(TEXT("plate_anchor")), Part(TEXT("plate_star"))), FString(TEXT("hint.mark_wrong")));
	TestEqual(TEXT("짝 서랍"), FMdlHints::ForWrong(Part(TEXT("door_l")), Part(TEXT("door_r"))), FString(TEXT("hint.pair_wrong")));
	TestEqual(TEXT("금 간 유리"), FMdlHints::ForWrong(Part(TEXT("glass_crack")), Part(TEXT("glass_pane"))), FString(TEXT("hint.crack_wrong")));
	TestEqual(TEXT("상관없는 서랍"), FMdlHints::ForWrong(Part(TEXT("plate_anchor")), Part(TEXT("glass_pane"))), FString());
	for (const FMdlPartDef& Each : Database.Parts)
	{
		const FString Tray = FMdlHints::ForTray(Each);
		TestEqual(Each.Id.ToString() + TEXT(" 트레이가 받지 않으면 이유가 있음"), !Tray.IsEmpty(), Each.bManual);
		TestTrue(Each.Id.ToString() + TEXT(" 트레이 문구"), Tray.IsEmpty() || FMdlStrings::Contains(Tray));
		for (const FMdlPartDef& Other : Database.Parts)
		{
			const FString Wrong = FMdlHints::ForWrong(Each, Other);
			TestTrue(TEXT("오답 문구"), Wrong.IsEmpty() || FMdlStrings::Contains(Wrong));
		}
		TestTrue(Each.Id.ToString() + TEXT(" 집기 문구"), FMdlHints::ForPick(Each).IsEmpty() || FMdlStrings::Contains(FMdlHints::ForPick(Each)));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlPlatesTest, "Minidelier.Plates", TestFlags)
bool FMdlPlatesTest::RunTest(const FString& Parameters)
{
	// 판 모양 부품을 기본 시점에서 눌러 집고 서랍을 눌러 넣는 길을 모두 확인
	FMdlDatabase Database;
	FString Error;
	if (!TestTrue(TEXT("데이터 읽기"), Database.Load(Error)))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	TSet<FName> Checked;
	for (const FMdlStageDef& Stage : Database.Stages)
	{
		const TArray<FMdlPartDef> Kinds = Database.GetStageParts(Stage);
		AMdlDrawerCabinet* Cabinet = World->SpawnActor<AMdlDrawerCabinet>();
		Cabinet->Build(Kinds, Stage.Counts, Stage.CabinetRows, Stage.CabinetPitch);
		FMdlSortSession Session;
		Session.Init(Stage.Counts, 1, Stage.HouseSteps, FMdlSortRules::Make(Kinds));
		const FVector Eye = FVector(Stage.ViewFocus, 0.0) - FRotator(-60.f, 0.f, 0.f).Vector() * Stage.ViewDistance;
		const auto GetDir = [&Eye](const FVector& Spot) { return (Spot - Eye).GetSafeNormal(); };
		for (int32 Kind = 0; Kind < Kinds.Num(); ++Kind)
		{
			TArray<double> Sizes = { Kinds[Kind].Size.X, Kinds[Kind].Size.Y, Kinds[Kind].Size.Z };
			Sizes.Sort();
			// 짝과 손으로만 넣는 부품은 모양과 상관없이 포함
			if (Sizes[0] > Sizes[1] * 0.51 && Kinds[Kind].Pair.IsNone() && !Kinds[Kind].bManual)
			{
				continue;
			}
			Checked.Add(Kinds[Kind].Id);
			const FString Name = Stage.Id.ToString() + TEXT(" ") + Kinds[Kind].Id.ToString();
			TArray<int32> One;
			One.Init(0, Kinds.Num());
			One[Kind] = 1;
			AMdlPartPile* Pile = World->SpawnActor<AMdlPartPile>();
			Pile->Build(Kinds, One, Stage.PileSeed, Stage.PileCenter, Stage.PileHalf);
			for (int32 Frame = 0; Frame < 900 && Pile->IsSettling(); ++Frame)
			{
				Pile->Tick(1.f / 60.f);
			}
			TestEqual(Name + TEXT(" 눌러서 집힘"), Pile->Trace(Eye, GetDir(Pile->GetItemLocation(0))), 0);
			const FVector Look = GetDir(Pile->GetItemLocation(0));
			TestTrue(Name + TEXT(" 든 부품이 더미보다 위"), Pile->GetTopAlong(Eye, Look, 4.0) > Pile->GetItemLocation(0).Z);
			TestEqual(Name + TEXT(" 더미 밖은 높이 0"), Pile->GetTopAlong(Eye, GetDir(FVector(Stage.PileCenter.X, Stage.PileCenter.Y - 200.0, 0.0)), 4.0), 0.0);
			const FVector Mouth = Cabinet->GetMouth(Kind) - FVector(0.0, 0.0, 6.0);
			TestEqual(Name + TEXT(" 서랍이 눌림"), Cabinet->Trace(Eye, GetDir(Mouth)), Kind);
			for (int32 Drawer = 0; Drawer < Kinds.Num(); ++Drawer)
			{
				if (Drawer != Kind)
				{
					Session.TryPick(Kind);
					TestTrue(Name + TEXT(" 다른 서랍은 오답"), Session.TryDeposit(Drawer) == EMdlDepositResult::Wrong);
				}
			}
			for (int32 Count = 0; Count < Stage.Counts[Kind]; ++Count)
			{
				TestTrue(Name + TEXT(" 집기"), Session.TryPick(Kind));
				const EMdlDepositResult Result = Session.TryDeposit(Kind);
				TestTrue(Name + TEXT(" 정답"), Result != EMdlDepositResult::Wrong && Result != EMdlDepositResult::Ignored);
			}
			TestTrue(Name + TEXT(" 끝까지 들어감"), Session.IsFull(Kind));
			Pile->Destroy();
		}
		Cabinet->Destroy();
	}
	for (const TCHAR* Id : { TEXT("plate_anchor"), TEXT("plate_star"), TEXT("glass_pane"), TEXT("glass_crack"), TEXT("tile_f"), TEXT("tile_m"), TEXT("door_l"), TEXT("door_r"), TEXT("window_m"), TEXT("shutter"), TEXT("paver_m"), TEXT("plaster_l") })
	{
		TestTrue(FString(Id) + TEXT(" 검사 대상에 포함"), Checked.Contains(Id));
	}
	AddInfo(FString::Printf(TEXT("판 모양 %d종: %s"), Checked.Num(), *FString::JoinBy(Checked, TEXT(", "), [](const FName& Id) { return Id.ToString(); })));
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlHouseSettleTest, "Minidelier.House.Settle", TestFlags)
bool FMdlHouseSettleTest::RunTest(const FString& Parameters)
{
	// 기둥 위의 지붕. 기둥이 없으면 지붕이 바닥까지 내려옴
	FMdlHouseDef Small;
	const FVector Post(1.0, 1.0, 5.0);
	const FVector Roof(6.0, 6.0, 1.0);
	const double Top = FMdlHouseDef::BaseTop;
	const TArray<TArray<FTransform>> Slots = {
		{ FTransform(FVector(-2.0, 0.0, Top + 2.5)), FTransform(FVector(2.0, 0.0, Top + 2.5)) },
		{ FTransform(FVector(0.0, 0.0, Top + 5.5)) } };
	FMdlHouseSettle Settle;
	Settle.Build({ Post, Roof }, Slots, Small);
	Settle.Update({ 1 });
	TestEqual(TEXT("기둥 없는 지붕"), Settle.GetDrop(1, 0), 5.0, 0.01);
	Settle.Update({ 0 });
	TestEqual(TEXT("기둥은 그대로"), Settle.GetDrop(0, 0), 0.0, 0.01);
	Settle.Update({ 0, 1 });
	TestEqual(TEXT("기둥이 오면 제자리"), Settle.GetDrop(1, 0), 0.0, 0.01);

	FMdlDatabase Database;
	FString Error;
	if (!TestTrue(TEXT("데이터 읽기"), Database.Load(Error)))
	{
		AddError(Error);
		return false;
	}
	// 손으로 정했던 우물의 값과 대조
	{
		const FMdlStageDef& Stage = Database.Stages[0];
		const FMdlHouseDef& House = Database.Houses.FindChecked(Stage.Id);
		TArray<FVector> Sizes;
		TArray<TArray<FTransform>> Places;
		for (const FName PartId : Stage.PartIds)
		{
			Sizes.Add(Database.FindPart(PartId)->Size);
			Places.Add(House.Parts.FindChecked(PartId));
		}
		const auto GetDrop = [&](const TCHAR* Part, std::initializer_list<const TCHAR*> With)
		{
			TSet<int32> Placed = { Stage.PartIds.Find(Part) };
			for (const TCHAR* Other : With)
			{
				Placed.Add(Stage.PartIds.Find(Other));
			}
			FMdlHouseSettle Well;
			Well.Build(Sizes, Places, House);
			Well.Update(Placed);
			double Lowest = 0.0;
			for (int32 Slot = 0; Slot < Places[Stage.PartIds.Find(Part)].Num(); ++Slot)
			{
				Lowest = FMath::Max(Lowest, Well.GetDrop(Stage.PartIds.Find(Part), Slot));
			}
			return Lowest;
		};
		TestEqual(TEXT("받침 없는 우물 지붕"), GetDrop(TEXT("plank"), {}), 14.8, 1.5);
		TestEqual(TEXT("돌 위의 우물 지붕"), GetDrop(TEXT("plank"), { TEXT("cube") }), 14.1, 1.5);
		TestEqual(TEXT("벽돌 위의 우물 지붕"), GetDrop(TEXT("plank"), { TEXT("brick"), TEXT("cube") }), 11.7, 1.5);
		TestEqual(TEXT("기둥 위의 우물 지붕"), GetDrop(TEXT("plank"), { TEXT("stick") }), 0.0, 0.3);
		// 구슬등은 두 단으로 쌓은 통, 통 하나, 땅에 놓임
		TestEqual(TEXT("받침 없는 구슬"), GetDrop(TEXT("ball"), {}), 6.0, 0.3);
		TestEqual(TEXT("통 없는 구슬"), GetDrop(TEXT("ball"), { TEXT("cube") }), 6.0, 0.3);
		TestEqual(TEXT("통 위의 구슬"), GetDrop(TEXT("ball"), { TEXT("barrel") }), 0.0, 0.1);
	}

	// 모든 집에서 다 놓이면 정확히 제자리이고 도중에도 땅 밑으로 가지 않음
	for (const FMdlStageDef& Stage : Database.Stages)
	{
		const FMdlHouseDef& House = Database.Houses.FindChecked(Stage.Id);
		TArray<FVector> Sizes;
		TArray<TArray<FTransform>> Places;
		TSet<int32> Placed;
		TArray<int32> Order;
		for (const FName PartId : Stage.PartIds)
		{
			Order.Add(Sizes.Add(Database.FindPart(PartId)->Size));
			Places.Add(House.Parts.FindChecked(PartId));
		}
		const double Start = FPlatformTime::Seconds();
		FMdlHouseSettle Real;
		Real.Build(Sizes, Places, House);
		const double Built = FPlatformTime::Seconds() - Start;
		FRandomStream Random(Stage.Number);
		for (int32 Index = Order.Num() - 1; Index > 0; --Index)
		{
			Order.Swap(Index, Random.RandRange(0, Index));
		}
		int32 Buried = 0;
		int32 Rising = 0;
		int32 Dropped = 0;
		double Slowest = 0.0;
		for (const int32 Kind : Order)
		{
			Placed.Add(Kind);
			const double Before = FPlatformTime::Seconds();
			Real.Update(Placed);
			Slowest = FMath::Max(Slowest, FPlatformTime::Seconds() - Before);
			for (const int32 Shown : Placed)
			{
				for (int32 Slot = 0; Slot < Places[Shown].Num(); ++Slot)
				{
					const double Drop = Real.GetDrop(Shown, Slot);
					const double Half = FBox(-Sizes[Shown] * 0.5, Sizes[Shown] * 0.5).TransformBy(FTransform(Places[Shown][Slot].GetRotation())).GetExtent().Z;
					const double Bottom = Places[Shown][Slot].GetLocation().Z - Half;
					Rising += Drop < 0.0;
					Dropped += Drop > 0.05;
					// 원래 땅에 조금 묻은 부품은 그대로 둠
					Buried += Drop > 0.05 && Bottom - Drop < FMdlHouseDef::BaseTop - 0.6;
				}
			}
		}
		int32 Off = 0;
		for (int32 Kind = 0; Kind < Places.Num(); ++Kind)
		{
			for (int32 Slot = 0; Slot < Places[Kind].Num(); ++Slot)
			{
				Off += Real.GetDrop(Kind, Slot) > 0.001;
			}
		}
		TestEqual(*(Stage.Id.ToString() + TEXT(" 완성했는데 내려앉은 부품")), Off, 0);
		TestEqual(*(Stage.Id.ToString() + TEXT(" 위로 뜬 부품")), Rising, 0);
		TestEqual(*(Stage.Id.ToString() + TEXT(" 땅에 묻힌 부품")), Buried, 0);
		AddInfo(FString::Printf(TEXT("%s: 준비 %.0fms, 계산 최대 %.1fms, 도중에 내려앉은 횟수 %d"), *Stage.Id.ToString(), Built * 1000.0, Slowest * 1000.0, Dropped));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlAssetsTest, "Minidelier.Assets", TestFlags)
bool FMdlAssetsTest::RunTest(const FString& Parameters)
{
	FMdlDatabase Database;
	FString Error;
	if (!TestTrue(TEXT("데이터 읽기"), Database.Load(Error)))
	{
		return false;
	}
	const auto IsReal = [](const UStaticMesh* Mesh) { return Mesh && !Mesh->GetPathName().StartsWith(TEXT("/Engine/")); };
	for (const FMdlPartDef& Part : Database.Parts)
	{
		const UStaticMesh* Mesh = Part.LoadMesh();
		if (!TestTrue(*(Part.Id.ToString() + TEXT(" 모델")), IsReal(Mesh)))
		{
			continue;
		}
		const FVector Off = (Mesh->GetBoundingBox().GetSize() - Part.Size).GetAbs();
		TestTrue(*(Part.Id.ToString() + TEXT(" 크기 오차 0.1cm 이하")), Off.GetMax() <= 0.1);
		TestTrue(*(Part.Id.ToString() + TEXT(" 가운데가 원점")), Mesh->GetBoundingBox().GetCenter().GetAbs().GetMax() <= 0.06);
		for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
		{
			TestTrue(*(Part.Id.ToString() + TEXT(" 재질")), Slot.MaterialInterface && Slot.MaterialInterface->GetPathName().StartsWith(TEXT("/Game/Materials/")));
		}
	}
	for (const TPair<FName, FMdlHouseDef>& House : Database.Houses)
	{
		TestTrue(*(House.Key.ToString() + TEXT(" 받침")), IsReal(MdlVisual::LoadMesh(House.Value.BasePath)));
		TestTrue(*(House.Key.ToString() + TEXT(" 물")), House.Value.WaterPath.IsEmpty() || IsReal(MdlVisual::LoadMesh(House.Value.WaterPath)));
	}
	for (const TCHAR* Name : { TEXT("table"), TEXT("tray"), TEXT("cabinet"), TEXT("bracket"), TEXT("showcase"), TEXT("tool_tray"), TEXT("tool_autosorter") })
	{
		TestTrue(Name, IsReal(MdlVisual::LoadFurniture(Name)));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMdlViewRangeTest, "Minidelier.ViewRange", TestFlags)
bool FMdlViewRangeTest::RunTest(const FString& Parameters)
{
	FMdlDatabase Database;
	FString Error;
	if (!TestTrue(TEXT("데이터 읽기"), Database.Load(Error)))
	{
		return false;
	}
	// 작업대 모델의 반폭. 바뀌면 실패하게 실제 모델에서 읽음
	const FVector2D Table(MdlVisual::LoadFurniture(TEXT("table"))->GetBoundingBox().GetExtent());
	const double HalfWide = FMath::Tan(FMath::DegreesToRadians(17.5));
	const double HalfTall = HalfWide * 9.0 / 16.0;
	for (const FMdlStageDef& Stage : Database.Stages)
	{
		const FString Name = Stage.Id.ToString();
		FMdlViewRange Range;
		Range.Setup(Stage, Database.Houses.FindChecked(Stage.Id).BaseRadius);
		TestTrue(Name + TEXT(" 기본 시점은 범위 안"), Range.Clamp(Range.Home, Range.FarDistance).Equals(Range.Home));
		double Room = UE_BIG_NUMBER;
		for (const float Distance : { FMdlViewRange::NearDistance, 200.f, 280.f, Range.FarDistance })
		{
			for (const float Yaw : { -45.f, 0.f, 45.f })
			{
				for (const FVector2D Input : { FVector2D(1, 0), FVector2D(-1, 0), FVector2D(0, 1), FVector2D(0, -1), FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1) })
				{
					FVector2D Focus = Range.Home;
					for (int32 Frame = 0; Frame < 1200; ++Frame)
					{
						Focus = Range.Clamp(Focus + FMdlViewRange::GetStep(Input, Yaw, Distance, 1.f / 60.f), Distance);
					}
					// 끝까지 간 화면의 네 귀퉁이가 작업대 위인지
					const FQuat View = FRotator(-60.f, Yaw, 0.f).Quaternion();
					const FVector Eye = FVector(Focus, 0.0) - View.GetForwardVector() * Distance;
					for (const double Aspect : { 16.0 / 10.0, 16.0 / 9.0, 21.0 / 9.0, 3440.0 / 1440.0 })
					{
						const double Wide = FMath::Tan(FMath::DegreesToRadians(FMdlViewRange::GetFieldOfView(Aspect) * 0.5));
						const double Tall = Wide / Aspect;
						for (int32 Corner = 0; Corner < 4; ++Corner)
						{
							const FVector Dir = View.RotateVector(FVector(1.0, Corner % 2 ? Wide : -Wide, Corner / 2 ? Tall : -Tall));
							const FVector Ground = Eye - Dir * (Eye.Z / Dir.Z);
							Room = FMath::Min3(Room, Table.X - FMath::Abs(Ground.X), Table.Y - FMath::Abs(Ground.Y));
						}
					}
				}
			}
		}
		TestTrue(FString::Printf(TEXT("%s 화면이 작업대 안. 남는 폭 %.0fcm"), *Name, Room), Room > 0.0);
		AddInfo(FString::Printf(TEXT("%s: 작업대 끝까지 가장 적게 %.0fcm"), *Name, Room));
		// 가까이 보면 집, 더미, 서랍장 끝까지 갈 수 있음
		for (const FVector2D& Goal : { Stage.HouseLocation, Stage.PileCenter + Stage.PileHalf, Stage.PileCenter - Stage.PileHalf })
		{
			TestTrue(Name + TEXT(" 작업 구역에 닿음"), Range.Clamp(Goal, FMdlViewRange::NearDistance).Equals(Goal, 0.01));
		}
	}
	// 뒷줄 개수 글자가 기본 시점에서 보이고, 확대 단계마다 위로 가면 화면 글자 아래까지 내려옴
	for (const FMdlStageDef& Stage : Database.Stages)
	{
		const bool bRows = Stage.CabinetRows > 1;
		const FVector Label(bRows ? 82.3 : 66.7, 0.0, bRows ? 20.1 : 12.1);
		const auto GetTop = [&Label, HalfTall](const FVector2D& Focus, double Distance)
		{
			const FQuat View = FRotator(-60.f, 0.f, 0.f).Quaternion();
			const FVector Local = View.UnrotateVector(Label - FVector(Focus, 0.0) + View.GetForwardVector() * Distance);
			return 540.0 * (1.0 - Local.Z / Local.X / HalfTall);
		};
		FMdlViewRange Range;
		Range.Setup(Stage, Database.Houses.FindChecked(Stage.Id).BaseRadius);
		TestTrue(Stage.Id.ToString() + TEXT(" 기본 시점의 뒷줄 글자"), GetTop(Range.Home, Range.FarDistance) > 20.0);
		for (float Distance = FMdlViewRange::NearDistance; Distance <= Range.FarDistance; Distance += 10.f)
		{
			TestTrue(FString::Printf(TEXT("%s 거리 %.0f의 뒷줄 글자"), *Stage.Id.ToString(), Distance), GetTop(Range.Clamp(FVector2D(1000.0, 0.0), Distance), Distance) > 150.0);
		}
	}
	// 넓은 화면은 위아래가 그대로, 좁은 화면은 좌우가 그대로
	for (const double Aspect : { 16.0 / 9.0, 21.0 / 9.0, 32.0 / 9.0 })
	{
		TestEqual(TEXT("넓은 화면의 위아래"), FMath::Tan(FMath::DegreesToRadians(FMdlViewRange::GetFieldOfView(Aspect) * 0.5)) / Aspect, HalfTall, 0.0001);
	}
	TestEqual(TEXT("좁은 화면의 좌우"), FMdlViewRange::GetFieldOfView(1.6), FMdlViewRange::BaseFieldOfView, 0.001f);
	// 화면을 돌려도 W는 화면 위쪽
	TestTrue(TEXT("회전한 이동"), FMdlViewRange::GetStep(FVector2D(1, 0), 45.f, 200.f, 0.1f).GetSafeNormal().Equals(FVector2D(1, 1).GetSafeNormal(), 0.001));
	return true;
}

#endif

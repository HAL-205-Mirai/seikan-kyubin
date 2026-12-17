#include "Misc/AutomationTest.h"

#include "Blueprint/WidgetNavigation.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Sound/SoundWave.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Components/Tests/SKKBSettingLevelRowWidgetTestDouble.h"
#include "UI/Components/Tests/SKKBSettingOptionWidgetTestDouble.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBSettingLevelRowWidgetTest
{
	USKKBSettingLevelRowWidgetTestDouble* MakeRow(int32 InMin = 0, int32 InMax = 100, int32 InStep = 10)
	{
		USKKBSettingLevelRowWidgetTestDouble* Row = NewObject<USKKBSettingLevelRowWidgetTestDouble>(GetTransientPackage());
		Row->Caption = FText::FromString(TEXT("Caption"));
		Row->MinValue = InMin;
		Row->MaxValue = InMax;
		Row->Step = InStep;
		Row->Suffix = FText::FromString(TEXT("%"));
		Row->Assemble(10);
		return Row;
	}

	UWidget* Navigate(USKKBSettingLevelRowWidgetTestDouble& Row, EUINavigation Direction)
	{
		const FWidgetNavigationData& Data = Direction == EUINavigation::Left ? Row.Hit->Navigation->Left : Row.Hit->Navigation->Right;
		return Data.CustomDelegate.Execute(Direction);
	}

	int32 CountFilled(const USKKBSettingLevelRowWidgetTestDouble& Row)
	{
		int32 Filled = 0;
		for (int32 Index = 0; Index < Row.Box_Segments->GetChildrenCount(); ++Index)
		{
			Filled += Row.GetSegment(Index)->GetState() == ESKKBUIState::Active ? 1 : 0;
		}
		return Filled;
	}

	TArray<ESKKBUISound> CaptureSoundRequests(TFunctionRef<void()> Action)
	{
		TArray<ESKKBUISound> Requested;
		const FDelegateHandle Handle = SKKBUISound::OnRequested().AddLambda([&Requested](ESKKBUISound Event)
		{
			Requested.Add(Event);
		});
		Action();
		SKKBUISound::OnRequested().Remove(Handle);
		return Requested;
	}
}

BEGIN_DEFINE_SPEC(FSKKBSettingLevelRowWidgetSpec, "SKKB.SettingLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	TUniquePtr<FSKKBMotionProfileTestGuard> MotionGuard;
END_DEFINE_SPEC(FSKKBSettingLevelRowWidgetSpec)

void FSKKBSettingLevelRowWidgetSpec::Define()
{
	using namespace SKKBSettingLevelRowWidgetTest;

	BeforeEach([this]()
	{
		ProfileGuard = MakeUnique<FSKKBStyleProfileTestGuard>(NewObject<UThemePaletteAsset>(GetTransientPackage()));
		MotionGuard = MakeUnique<FSKKBMotionProfileTestGuard>();
	});

	AfterEach([this]()
	{
		MotionGuard.Reset();
		ProfileGuard.Reset();
	});

	Describe("arithmetic", [this]()
	{
		It("fills the segments below the value", [this]()
		{
			TestTrue(TEXT("first at 10"), USKKBSettingLevelRowWidget::IsSegmentFilled(0, 10, 10));
			TestFalse(TEXT("second at 10"), USKKBSettingLevelRowWidget::IsSegmentFilled(1, 10, 10));
			TestTrue(TEXT("eighth at 80"), USKKBSettingLevelRowWidget::IsSegmentFilled(7, 80, 10));
			TestFalse(TEXT("ninth at 80"), USKKBSettingLevelRowWidget::IsSegmentFilled(8, 80, 10));
			TestFalse(TEXT("none at 0"), USKKBSettingLevelRowWidget::IsSegmentFilled(0, 0, 10));
			TestTrue(TEXT("fifth at level 5"), USKKBSettingLevelRowWidget::IsSegmentFilled(4, 5, 1));
			TestFalse(TEXT("sixth at level 5"), USKKBSettingLevelRowWidget::IsSegmentFilled(5, 5, 1));
		});

		It("matches an x to a segment, a gap to the segment before it", [this]()
		{
			TestEqual(TEXT("left edge"), USKKBSettingLevelRowWidget::SegmentIndexAt(0.f, 12.f, 4.f, 10), 0);
			TestEqual(TEXT("end of the first"), USKKBSettingLevelRowWidget::SegmentIndexAt(11.9f, 12.f, 4.f, 10), 0);
			TestEqual(TEXT("its gap"), USKKBSettingLevelRowWidget::SegmentIndexAt(14.f, 12.f, 4.f, 10), 0);
			TestEqual(TEXT("second"), USKKBSettingLevelRowWidget::SegmentIndexAt(16.f, 12.f, 4.f, 10), 1);
			TestEqual(TEXT("last"), USKKBSettingLevelRowWidget::SegmentIndexAt(9.f * 16.f + 3.f, 12.f, 4.f, 10), 9);
			TestEqual(TEXT("past the last"), USKKBSettingLevelRowWidget::SegmentIndexAt(10.f * 16.f, 12.f, 4.f, 10), -1);
			TestEqual(TEXT("left of the first"), USKKBSettingLevelRowWidget::SegmentIndexAt(-1.f, 12.f, 4.f, 10), -1);
		});

		It("sets the level of the clicked segment and clears at the first one", [this]()
		{
			TestEqual(TEXT("third"), USKKBSettingLevelRowWidget::ValueForSegmentClick(2, 80, 0, 100, 10), 30);
			TestEqual(TEXT("first from 80"), USKKBSettingLevelRowWidget::ValueForSegmentClick(0, 80, 0, 100, 10), 10);
			TestEqual(TEXT("first at one step goes to 0"), USKKBSettingLevelRowWidget::ValueForSegmentClick(0, 10, 0, 100, 10), 0);
			TestEqual(TEXT("first at one step with min 1 stays"), USKKBSettingLevelRowWidget::ValueForSegmentClick(0, 1, 1, 10, 1), 1);
			TestEqual(TEXT("level 5"), USKKBSettingLevelRowWidget::ValueForSegmentClick(4, 1, 1, 10, 1), 5);
		});
	});

	Describe("value", [this]()
	{
		It("clamps and shows a value without a broadcast", [this]()
		{
			USKKBSettingLevelRowWidgetTestDouble* Row = MakeRow();
			USKKBSettingLevelRowWidgetTestListener* Listener = NewObject<USKKBSettingLevelRowWidgetTestListener>(GetTransientPackage());
			Row->OnValueChanged.AddDynamic(Listener, &USKKBSettingLevelRowWidgetTestListener::OnValueChanged);
			Row->SetValue(80);
			TestEqual(TEXT("value"), Row->Value, 80);
			TestEqual(TEXT("eight filled"), CountFilled(*Row), 8);
			TestEqual(TEXT("plate"), Row->GetPlate()->Txt_Label->GetText().ToString(), FString(TEXT("80%")));
			Row->SetValue(500);
			TestEqual(TEXT("clamped high"), Row->Value, 100);
			Row->SetValue(-4);
			TestEqual(TEXT("clamped low"), Row->Value, 0);
			TestEqual(TEXT("none filled"), CountFilled(*Row), 0);
			TestEqual(TEXT("no broadcast"), Listener->Changes.Num(), 0);
		});

		It("fills a level of 1 to 10 one segment per level", [this]()
		{
			USKKBSettingLevelRowWidgetTestDouble* Row = MakeRow(1, 10, 1);
			Row->SetValue(5);
			TestEqual(TEXT("segments"), Row->Box_Segments->GetChildrenCount(), 10);
			TestEqual(TEXT("five filled"), CountFilled(*Row), 5);
		});

		It("shows the plate as selected and does not let it take a click", [this]()
		{
			USKKBSettingLevelRowWidgetTestDouble* Row = MakeRow();
			TestTrue(TEXT("hit-test invisible"), Row->Plate->GetVisibility() == ESlateVisibility::HitTestInvisible);
			TestTrue(TEXT("selected look"), Row->GetPlate()->Plate->GetState() == ESKKBUIState::Active);
		});
	});

	Describe("navigation", [this]()
	{
		It("steps the value with Right and Left, stays on the hit button and broadcasts once per change", [this]()
		{
			USKKBSettingLevelRowWidgetTestDouble* Row = MakeRow();
			USKKBSettingLevelRowWidgetTestListener* Listener = NewObject<USKKBSettingLevelRowWidgetTestListener>(GetTransientPackage());
			Row->OnValueChanged.AddDynamic(Listener, &USKKBSettingLevelRowWidgetTestListener::OnValueChanged);
			Row->SetValue(50);
			TestTrue(TEXT("Right stays"), Navigate(*Row, EUINavigation::Right) == Row->Hit);
			TestTrue(TEXT("Left stays"), Navigate(*Row, EUINavigation::Left) == Row->Hit);
			Navigate(*Row, EUINavigation::Left);
			TestEqual(TEXT("value"), Row->Value, 40);
			TestEqual(TEXT("changes"), Listener->Changes, TArray<int32>({ 60, 50, 40 }));
		});

		It("stops at the limits without a sound or a broadcast", [this]()
		{
			USKKBSettingLevelRowWidgetTestDouble* Row = MakeRow();
			Row->SetValue(100);
			const TArray<ESKKBUISound> Sounds = CaptureSoundRequests([&Row]()
			{
				Navigate(*Row, EUINavigation::Right);
			});
			TestEqual(TEXT("value"), Row->Value, 100);
			TestEqual(TEXT("no sound"), Sounds.Num(), 0);
			Row->SetValue(0);
			Navigate(*Row, EUINavigation::Left);
			TestEqual(TEXT("low limit"), Row->Value, 0);
		});

		It("uses an assigned step cue and falls back for an empty or looping cue", [this]()
		{
			USKKBSettingLevelRowWidgetTestDouble* Row = MakeRow();
			auto* Profile = NewObject<USKKBUISoundProfile>();
			TGuardValue<TSoftObjectPtr<USKKBUISoundProfile>> Guard(GetMutableDefault<UThemePaletteSettings>()->UISoundProfile,
				TSoftObjectPtr<USKKBUISoundProfile>(Profile));
			const TArray<ESKKBUISound> Sounds = CaptureSoundRequests([&]()
			{
				Navigate(*Row, EUINavigation::Right);
				USoundWave* Wave = NewObject<USoundWave>();
				Profile->Sounds.ValueStep = Wave;
				Wave->bLooping = true;
				Navigate(*Row, EUINavigation::Right);
				Wave->bLooping = false;
				Navigate(*Row, EUINavigation::Right);
			});
			TestEqual(TEXT("sounds"), Sounds, TArray<ESKKBUISound>({ ESKKBUISound::FocusMove, ESKKBUISound::FocusMove, ESKKBUISound::ValueStep }));
		});

		It("shows the ring on the plate while the row has the focus", [this]()
		{
			USKKBSettingLevelRowWidgetTestDouble* Row = MakeRow();
			TestTrue(TEXT("hidden at first"), Row->GetPlate()->Outline->GetVisibility() == ESlateVisibility::Hidden);
			Row->EnterFocusPath();
			TestTrue(TEXT("shown"), Row->GetPlate()->Outline->GetVisibility() == ESlateVisibility::HitTestInvisible);
			Row->LeaveFocusPath();
			TestTrue(TEXT("hidden again"), Row->GetPlate()->Outline->GetVisibility() == ESlateVisibility::Hidden);
		});
	});
}

#endif

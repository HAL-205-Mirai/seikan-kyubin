#include "Misc/AutomationTest.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Flow/Tests/SKKBOnlineBadgeWidgetTestDouble.h"
#include "Misc/StringOutputDevice.h"
#include "Record/SKKBRecordSubsystem.h"
#include "Record/Tests/SKKBRecordFakeTransport.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBOnlineBadgeTest
{
	/** The offline token (ink) and the online token (pop) of the test double get these two colours. */
	const FLinearColor BadgeInkColor(1.f, 0.1f, 0.5f, 1.f);
	const FLinearColor BadgePopColor(0.1f, 1.f, 0.2f, 1.f);

	/** What the widget blueprint sets: the badge is not clickable. */
	constexpr ESlateVisibility BadgeDesignerVisibility = ESlateVisibility::HitTestInvisible;

	struct FSKKBOnlineBadgeRow
	{
		const TCHAR* Name;
		ESKKBOnlineState State;
		bool bOnlineLook;
		const TCHAR* Text;
	};

	/** Every state as a game build shows it. Disabled in the editor collapses the badge instead. */
	const FSKKBOnlineBadgeRow BadgeRows[] = {
		{ TEXT("Online"), ESKKBOnlineState::Online, true, TEXT("ONLINE") },
		{ TEXT("Offline"), ESKKBOnlineState::Offline, false, TEXT("OFFLINE") },
		{ TEXT("Misconfigured"), ESKKBOnlineState::Misconfigured, false, TEXT("OFFLINE") },
		{ TEXT("Unknown"), ESKKBOnlineState::Unknown, false, TEXT("CHECKING\u2026") },
		{ TEXT("Disabled"), ESKKBOnlineState::Disabled, false, TEXT("NO RECORD") },
	};

	USKKBOnlineBadgeWidgetTestDouble* MakeBadge(UObject* Outer = nullptr)
	{
		USKKBOnlineBadgeWidgetTestDouble* Badge = NewObject<USKKBOnlineBadgeWidgetTestDouble>(Outer ? Outer : GetTransientPackage());
		Badge->Assemble();
		Badge->SetVisibility(BadgeDesignerVisibility);
		return Badge;
	}

	UWorld* MakeBadgeWorld()
	{
		UWorld* BadgeWorld = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, nullptr, true);
		BadgeWorld->InitWorld();
		return BadgeWorld;
	}
}

BEGIN_DEFINE_SPEC(FSKKBOnlineBadgeWidgetSpec, "SKKB.OnlineBadge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	TSharedPtr<FSKKBRecordFakeTransport> BadgeHttp;
	TArray<TWeakObjectPtr<USKKBRecordSubsystem>> BadgeSubsystems;

	/** A record subsystem the test owns: a fake transport, probes off, an empty queue root (no disk), a dummy card template. */
	USKKBRecordSubsystem* StartBadgeSubsystem(bool bEnabled)
	{
		UGameInstance* BadgeGameInstance = NewObject<UGameInstance>();
		USKKBRecordSubsystem* BadgeSubsystem = NewObject<USKKBRecordSubsystem>(BadgeGameInstance);
		FSKKBRecordStartup BadgeStartup;
		BadgeStartup.bEnabled = bEnabled;
		if (bEnabled)
		{
			BadgeStartup.Config.Secrets.ClientId = TEXT("dummy-id");
			BadgeStartup.Config.Secrets.ClientSecret = TEXT("dummy-secret");
			BadgeStartup.Config.Endpoint.BaseUrl = TEXT("https://record.invalid");
			BadgeStartup.Config.Endpoint.CardUrlTemplate = TEXT("https://record.invalid/card/{PLAY_CODE}");
			BadgeStartup.Config.ProbeIntervalS = 0.f;
			BadgeStartup.Config.QueueRoot.Reset();
		}
		else
		{
			BadgeStartup.DisabledReason = TEXT("disabled for the badge test");
		}
		BadgeHttp = MakeShared<FSKKBRecordFakeTransport>();
		BadgeSubsystem->StartForTest(BadgeStartup, [BadgeTransport = BadgeHttp]() -> TSharedRef<ISKKBRecordTransport>
		{
			return BadgeTransport.ToSharedRef();
		});
		BadgeSubsystems.Add(BadgeSubsystem);
		return BadgeSubsystem;
	}

	/** A confirmed play: the client turns Online and says so. */
	void DriveBadgeOnline(USKKBRecordSubsystem& BadgeSubsystem)
	{
		BadgeSubsystem.SubmitScore(5, 2);
		if (TestEqual(TEXT("one request"), BadgeHttp->Requests.Num(), 1))
		{
			BadgeHttp->Complete(0, FSKKBRecordFakeTransport::Json(201, TEXT(R"({"player_id":"X2A3B4","rank":2,"total":3})")));
		}
	}

	void TestBadgeColor(const TCHAR* What, const FLinearColor& Actual, const FLinearColor& Expected)
	{
		TestTrue(What, Actual.Equals(Expected, 1e-4f));
	}

	void TestBadgeVisibility(const TCHAR* What, const USKKBOnlineBadgeWidgetTestDouble& Badge, ESlateVisibility Expected)
	{
		TestTrue(What, Badge.GetVisibility() == Expected);
	}

	/** The icon, text and colour of one shown state; the text colour and the icon colour must agree. */
	void TestBadgeShows(const USKKBOnlineBadgeWidgetTestDouble& Badge, bool bOnlineLook, const TCHAR* ExpectedText)
	{
		TestTrue(TEXT("icon"), Badge.Img_Status->GetBrush().GetResourceObject() == (bOnlineLook ? Badge.OnlineIcon : Badge.OfflineIcon));
		TestEqualSensitive(TEXT("text"), Badge.Txt_Status->GetText().ToString(), ExpectedText);
		const FLinearColor& ExpectedColor = bOnlineLook ? SKKBOnlineBadgeTest::BadgePopColor : SKKBOnlineBadgeTest::BadgeInkColor;
		TestBadgeColor(TEXT("icon colour"), Badge.Img_Status->GetColorAndOpacity(), ExpectedColor);
		TestBadgeColor(TEXT("text colour"), Badge.Txt_Status->GetColorAndOpacity().GetSpecifiedColor(), ExpectedColor);
		TestBadgeVisibility(TEXT("visible as the designer set it"), Badge, SKKBOnlineBadgeTest::BadgeDesignerVisibility);
	}
END_DEFINE_SPEC(FSKKBOnlineBadgeWidgetSpec)

void FSKKBOnlineBadgeWidgetSpec::Define()
{
	using namespace SKKBOnlineBadgeTest;

	BeforeEach([this]()
	{
		UThemePaletteAsset* BadgePalette = NewObject<UThemePaletteAsset>(GetTransientPackage());
		BadgePalette->Swatches.Ink = BadgeInkColor;
		BadgePalette->Swatches.Pop = BadgePopColor;
		ProfileGuard = MakeUnique<FSKKBStyleProfileTestGuard>(BadgePalette);
	});

	AfterEach([this]()
	{
		for (const TWeakObjectPtr<USKKBRecordSubsystem>& BadgeSubsystem : BadgeSubsystems)
		{
			if (BadgeSubsystem.IsValid())
			{
				BadgeSubsystem->Deinitialize();
			}
		}
		BadgeSubsystems.Reset();
		BadgeHttp.Reset();
		ProfileGuard.Reset();
	});

	Describe("without a record subsystem", [this]()
	{
		It("collapses the whole badge in the editor", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->bEditorSession = true;
			Badge->RunConstruct();
			TestBadgeVisibility(TEXT("collapsed"), *Badge, ESlateVisibility::Collapsed);
		});

		It("shows NO RECORD with the offline icon in a game build", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->bEditorSession = false;
			Badge->RunConstruct();
			TestBadgeShows(*Badge, false, TEXT("NO RECORD"));
		});
	});

	Describe("with a disabled record subsystem", [this]()
	{
		It("collapses in the editor, binds nothing and ignores a broadcast", [this]()
		{
			USKKBRecordSubsystem* BadgeSubsystem = StartBadgeSubsystem(false);
			TestFalse(TEXT("the subsystem is disabled"), BadgeSubsystem->IsEnabled());
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->bEditorSession = true;
			Badge->RecordSubsystem = BadgeSubsystem;
			Badge->RunConstruct();
			TestBadgeVisibility(TEXT("collapsed"), *Badge, ESlateVisibility::Collapsed);
			TestFalse(TEXT("no listener bound"), BadgeSubsystem->OnOnlineStateChanged.IsBound());
			BadgeSubsystem->OnOnlineStateChanged.Broadcast(ESKKBOnlineState::Online);
			TestBadgeVisibility(TEXT("still collapsed"), *Badge, ESlateVisibility::Collapsed);
		});

		It("shows NO RECORD in a game build, binds nothing and ignores a broadcast", [this]()
		{
			USKKBRecordSubsystem* BadgeSubsystem = StartBadgeSubsystem(false);
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->bEditorSession = false;
			Badge->RecordSubsystem = BadgeSubsystem;
			Badge->RunConstruct();
			TestBadgeShows(*Badge, false, TEXT("NO RECORD"));
			TestFalse(TEXT("no listener bound"), BadgeSubsystem->OnOnlineStateChanged.IsBound());
			BadgeSubsystem->OnOnlineStateChanged.Broadcast(ESKKBOnlineState::Online);
			TestBadgeShows(*Badge, false, TEXT("NO RECORD"));
		});
	});

	Describe("with an enabled record subsystem", [this]()
	{
		It("shows the current state before any event", [this]()
		{
			USKKBRecordSubsystem* BadgeSubsystem = StartBadgeSubsystem(true);
			BadgeSubsystem->SetForceOffline(true);
			TestTrue(TEXT("the client is offline"), BadgeSubsystem->GetOnlineState() == ESKKBOnlineState::Offline);
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->RecordSubsystem = BadgeSubsystem;
			Badge->RunConstruct();
			TestBadgeShows(*Badge, false, TEXT("OFFLINE"));
			TestTrue(TEXT("listening"), BadgeSubsystem->OnOnlineStateChanged.IsBound());
		});

		It("follows the state changes the client broadcasts", [this]()
		{
			USKKBRecordSubsystem* BadgeSubsystem = StartBadgeSubsystem(true);
			BadgeSubsystem->SetForceOffline(true);
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->RecordSubsystem = BadgeSubsystem;
			Badge->RunConstruct();
			TestBadgeShows(*Badge, false, TEXT("OFFLINE"));
			BadgeSubsystem->SetForceOffline(false);
			TestTrue(TEXT("the client is checking"), BadgeSubsystem->GetOnlineState() == ESKKBOnlineState::Unknown);
			TestBadgeShows(*Badge, false, TEXT("CHECKING\u2026"));
			DriveBadgeOnline(*BadgeSubsystem);
			TestTrue(TEXT("the client is online"), BadgeSubsystem->GetOnlineState() == ESKKBOnlineState::Online);
			TestBadgeShows(*Badge, true, TEXT("ONLINE"));
		});

		It("keeps one binding across a destruct and a reconstruct", [this]()
		{
			USKKBRecordSubsystem* BadgeSubsystem = StartBadgeSubsystem(true);
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->RecordSubsystem = BadgeSubsystem;
			Badge->RunConstruct();
			TestEqual(TEXT("bound once"), BadgeSubsystem->OnOnlineStateChanged.GetAllObjects().Num(), 1);
			Badge->RunDestruct();
			TestFalse(TEXT("unbound after destruct"), BadgeSubsystem->OnOnlineStateChanged.IsBound());
			Badge->RunConstruct();
			TestEqual(TEXT("bound once again"), BadgeSubsystem->OnOnlineStateChanged.GetAllObjects().Num(), 1);
			DriveBadgeOnline(*BadgeSubsystem);
			TestBadgeShows(*Badge, true, TEXT("ONLINE"));
		});

		It("does not change after the destruct", [this]()
		{
			USKKBRecordSubsystem* BadgeSubsystem = StartBadgeSubsystem(true);
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->RecordSubsystem = BadgeSubsystem;
			Badge->RunConstruct();
			TestBadgeShows(*Badge, false, TEXT("CHECKING\u2026"));
			Badge->RunDestruct();
			DriveBadgeOnline(*BadgeSubsystem);
			TestTrue(TEXT("the client is online"), BadgeSubsystem->GetOnlineState() == ESKKBOnlineState::Online);
			TestBadgeShows(*Badge, false, TEXT("CHECKING\u2026"));
		});

		It("drops the binding on a subsystem it no longer finds", [this]()
		{
			USKKBRecordSubsystem* BadgeSubsystem = StartBadgeSubsystem(true);
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->RecordSubsystem = BadgeSubsystem;
			Badge->RunConstruct();
			TestTrue(TEXT("bound"), BadgeSubsystem->OnOnlineStateChanged.IsBound());
			Badge->RecordSubsystem = nullptr;
			Badge->RunDestruct();
			TestFalse(TEXT("unbound from the subsystem it bound to"), BadgeSubsystem->OnOnlineStateChanged.IsBound());
		});
	});

	Describe("states", [this]()
	{
		for (const FSKKBOnlineBadgeRow& BadgeRow : BadgeRows)
		{
			It(*FString::Printf(TEXT("shows %s as the designer set the badge"), BadgeRow.Name), [this, BadgeRow]()
			{
				USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
				Badge->bEditorSession = false;
				Badge->ApplyState(BadgeRow.State);
				TestBadgeShows(*Badge, BadgeRow.bOnlineLook, BadgeRow.Text);
			});
		}

		It("collapses Disabled in the editor", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->bEditorSession = true;
			Badge->ApplyState(ESKKBOnlineState::Disabled);
			TestBadgeVisibility(TEXT("collapsed"), *Badge, ESlateVisibility::Collapsed);
		});

		It("restores the designer visibility when a shown state follows Disabled in the editor", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->bEditorSession = true;
			Badge->ApplyState(ESKKBOnlineState::Disabled);
			Badge->ApplyState(ESKKBOnlineState::Disabled);
			TestBadgeVisibility(TEXT("collapsed"), *Badge, ESlateVisibility::Collapsed);
			Badge->ApplyState(ESKKBOnlineState::Online);
			TestBadgeShows(*Badge, true, TEXT("ONLINE"));
		});

		It("restores the designer visibility after a reconstruct that began collapsed", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->bEditorSession = true;
			Badge->RunConstruct();
			TestBadgeVisibility(TEXT("collapsed"), *Badge, ESlateVisibility::Collapsed);
			Badge->RunDestruct();
			Badge->RunConstruct();
			TestBadgeVisibility(TEXT("still collapsed"), *Badge, ESlateVisibility::Collapsed);
			Badge->ApplyState(ESKKBOnlineState::Offline);
			TestBadgeShows(*Badge, false, TEXT("OFFLINE"));
		});

		It("keeps the designer's icon when the state's icon is not set", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			UTexture2D* DesignerIcon = Badge->OfflineIcon;
			Badge->OnlineIcon = nullptr;
			Badge->Img_Status->SetBrushFromTexture(DesignerIcon);
			Badge->ApplyState(ESKKBOnlineState::Online);
			TestTrue(TEXT("brush kept"), Badge->Img_Status->GetBrush().GetResourceObject() == DesignerIcon);
			TestEqualSensitive(TEXT("text"), Badge->Txt_Status->GetText().ToString(), TEXT("ONLINE"));
		});

		It("gives the designer's icon back when a later state has no icon, and the state's own icon after that", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->bEditorSession = false;
			UTexture2D* DesignerIcon = NewObject<UTexture2D>(Badge, TEXT("TestDesignerIcon"));
			UTexture2D* OnlineIcon = Badge->OnlineIcon;
			TestTrue(TEXT("three distinct icons"), DesignerIcon != OnlineIcon && DesignerIcon != Badge->OfflineIcon && OnlineIcon != Badge->OfflineIcon);
			FSlateBrush DesignerBrush;
			DesignerBrush.SetResourceObject(DesignerIcon);
			DesignerBrush.SetImageSize(FVector2D(31.0, 17.0));
			Badge->Img_Status->SetBrush(DesignerBrush);
			Badge->OfflineIcon = nullptr;

			Badge->ApplyState(ESKKBOnlineState::Online);
			TestTrue(TEXT("online icon"), Badge->Img_Status->GetBrush().GetResourceObject() == OnlineIcon);
			TestEqualSensitive(TEXT("online text"), Badge->Txt_Status->GetText().ToString(), TEXT("ONLINE"));

			Badge->ApplyState(ESKKBOnlineState::Offline);
			TestTrue(TEXT("designer icon back, not the online glyph"), Badge->Img_Status->GetBrush().GetResourceObject() == DesignerIcon);
			TestTrue(TEXT("designer image size back"), FVector2D(Badge->Img_Status->GetBrush().GetImageSize()).Equals(FVector2D(31.0, 17.0)));
			TestEqualSensitive(TEXT("offline text"), Badge->Txt_Status->GetText().ToString(), TEXT("OFFLINE"));

			Badge->ApplyState(ESKKBOnlineState::Online);
			TestTrue(TEXT("online icon again"), Badge->Img_Status->GetBrush().GetResourceObject() == OnlineIcon);
			TestEqualSensitive(TEXT("online text again"), Badge->Txt_Status->GetText().ToString(), TEXT("ONLINE"));
		});

		It("shows no glyph for a missing icon when the designer left the brush empty", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->bEditorSession = false;
			Badge->OfflineIcon = nullptr;
			TestNull(TEXT("the designer's brush is empty"), Badge->Img_Status->GetBrush().GetResourceObject());

			Badge->ApplyState(ESKKBOnlineState::Online);
			TestTrue(TEXT("online icon"), Badge->Img_Status->GetBrush().GetResourceObject() == Badge->OnlineIcon);
			Badge->ApplyState(ESKKBOnlineState::Unknown);
			TestNull(TEXT("no glyph left from the online state"), Badge->Img_Status->GetBrush().GetResourceObject());
			TestEqualSensitive(TEXT("checking text"), Badge->Txt_Status->GetText().ToString(), TEXT("CHECKING\u2026"));
		});
	});

	Describe("theme", [this]()
	{
		It("keeps the defaults ink for both tokens and the texts the plan names", [this]()
		{
			const USKKBOnlineBadgeWidget* BadgeDefaults = GetDefault<USKKBOnlineBadgeWidget>();
			TestEqual(TEXT("online token"), BadgeDefaults->OnlineColorToken, FName(TEXT("ink")));
			TestEqual(TEXT("offline token"), BadgeDefaults->OfflineColorToken, FName(TEXT("ink")));
			TestEqualSensitive(TEXT("online"), BadgeDefaults->OnlineText.ToString(), TEXT("ONLINE"));
			TestEqualSensitive(TEXT("offline"), BadgeDefaults->OfflineText.ToString(), TEXT("OFFLINE"));
			TestEqualSensitive(TEXT("checking"), BadgeDefaults->CheckingText.ToString(), TEXT("CHECKING\u2026"));
			TestEqualSensitive(TEXT("no record"), BadgeDefaults->NoRecordText.ToString(), TEXT("NO RECORD"));
		});

#if WITH_METADATA
		It("offers the palette names for both tokens", [this]()
		{
			const UClass* BadgeClass = USKKBOnlineBadgeWidget::StaticClass();
			for (const FName TokenProperty : { GET_MEMBER_NAME_CHECKED(USKKBOnlineBadgeWidget, OnlineColorToken), GET_MEMBER_NAME_CHECKED(USKKBOnlineBadgeWidget, OfflineColorToken) })
			{
				const FString Options = BadgeClass->FindPropertyByName(TokenProperty)->GetMetaData(TEXT("GetOptions"));
				TestNotNull(*FString::Printf(TEXT("options function of %s"), *TokenProperty.ToString()), Options.IsEmpty() ? nullptr : BadgeClass->FindFunctionByName(*Options));
			}
		});
#endif

		It("re-applies the colour on a palette change and keeps the text", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->ApplyState(ESKKBOnlineState::Online);
			const FLinearColor BadgeBlue(0.2f, 0.3f, 1.f, 1.f);
			ProfileGuard->Profile->DefaultPalette->Swatches.Pop = BadgeBlue;
			Badge->RunPaletteChanged();
			TestBadgeColor(TEXT("icon colour"), Badge->Img_Status->GetColorAndOpacity(), BadgeBlue);
			TestBadgeColor(TEXT("text colour"), Badge->Txt_Status->GetColorAndOpacity().GetSpecifiedColor(), BadgeBlue);
			TestEqualSensitive(TEXT("text kept"), Badge->Txt_Status->GetText().ToString(), TEXT("ONLINE"));
			TestTrue(TEXT("icon kept"), Badge->Img_Status->GetBrush().GetResourceObject() == Badge->OnlineIcon);

			Badge->ApplyState(ESKKBOnlineState::Unknown);
			const FLinearColor BadgeYellow(1.f, 0.9f, 0.1f, 1.f);
			ProfileGuard->Profile->DefaultPalette->Swatches.Ink = BadgeYellow;
			Badge->RunPaletteChanged();
			TestBadgeColor(TEXT("offline colour"), Badge->Img_Status->GetColorAndOpacity(), BadgeYellow);
			TestEqualSensitive(TEXT("checking text kept"), Badge->Txt_Status->GetText().ToString(), TEXT("CHECKING\u2026"));
		});

		It("keeps a collapsed badge collapsed on a palette change", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->bEditorSession = true;
			Badge->ApplyState(ESKKBOnlineState::Disabled);
			Badge->RunPaletteChanged();
			TestBadgeVisibility(TEXT("collapsed"), *Badge, ESlateVisibility::Collapsed);
		});

		It("leaves the texts alone on a palette change before any state is shown", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->RunPaletteChanged();
			TestTrue(TEXT("no text written"), Badge->Txt_Status->GetText().IsEmpty());
		});
	});

	Describe("optional parts", [this]()
	{
		It("updates the text and colour without the icon image", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->Img_Status = nullptr;
			Badge->ApplyState(ESKKBOnlineState::Online);
			TestEqualSensitive(TEXT("text"), Badge->Txt_Status->GetText().ToString(), TEXT("ONLINE"));
			TestBadgeColor(TEXT("text colour"), Badge->Txt_Status->GetColorAndOpacity().GetSpecifiedColor(), BadgePopColor);
			Badge->RunPaletteChanged();
		});

		It("updates the icon and colour without the text", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->Txt_Status = nullptr;
			Badge->ApplyState(ESKKBOnlineState::Offline);
			TestTrue(TEXT("icon"), Badge->Img_Status->GetBrush().GetResourceObject() == Badge->OfflineIcon);
			TestBadgeColor(TEXT("icon colour"), Badge->Img_Status->GetColorAndOpacity(), BadgeInkColor);
			Badge->RunPaletteChanged();
		});

		It("still collapses and restores without either part", [this]()
		{
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge();
			Badge->Img_Status = nullptr;
			Badge->Txt_Status = nullptr;
			Badge->bEditorSession = true;
			Badge->RunConstruct();
			TestBadgeVisibility(TEXT("collapsed"), *Badge, ESlateVisibility::Collapsed);
			Badge->ApplyState(ESKKBOnlineState::Online);
			TestBadgeVisibility(TEXT("restored"), *Badge, BadgeDesignerVisibility);
			Badge->RunDestruct();
		});
	});

#if !UE_BUILD_SHIPPING
	Describe("preview command", [this]()
	{
		It("shows the named state on every badge of the world and on no other", [this]()
		{
			UWorld* BadgeWorld = MakeBadgeWorld();
			ON_SCOPE_EXIT { BadgeWorld->DestroyWorld(false); };
			USKKBOnlineBadgeWidgetTestDouble* FirstBadge = MakeBadge(BadgeWorld);
			USKKBOnlineBadgeWidgetTestDouble* SecondBadge = MakeBadge(BadgeWorld);
			USKKBOnlineBadgeWidgetTestDouble* OtherWorldBadge = MakeBadge();
			for (USKKBOnlineBadgeWidgetTestDouble* Badge : { FirstBadge, SecondBadge, OtherWorldBadge })
			{
				Badge->bEditorSession = false;
			}
			FStringOutputDevice BadgeOut;
			SKKBOnlineBadgePreview::PreviewBadge({ TEXT("offline") }, BadgeWorld, BadgeOut);
			TestBadgeShows(*FirstBadge, false, TEXT("OFFLINE"));
			TestBadgeShows(*SecondBadge, false, TEXT("OFFLINE"));
			TestTrue(TEXT("the badge of another world is untouched"), OtherWorldBadge->Txt_Status->GetText().IsEmpty());
			TestTrue(TEXT("reports the count"), BadgeOut.Contains(TEXT("2")));
		});

		It("accepts every state name in any case, each time from a state that looks different", [this]()
		{
			UWorld* BadgeWorld = MakeBadgeWorld();
			ON_SCOPE_EXIT { BadgeWorld->DestroyWorld(false); };
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge(BadgeWorld);
			Badge->bEditorSession = false;
			for (const FSKKBOnlineBadgeRow& BadgeRow : BadgeRows)
			{
				// Online and every other state differ in icon, text and colour, so a call that does nothing cannot pass.
				const FSKKBOnlineBadgeRow& StartRow = BadgeRow.bOnlineLook ? BadgeRows[1] : BadgeRows[0];
				for (const FString& Spelling : { FString(BadgeRow.Name), FString(BadgeRow.Name).ToUpper(), FString(BadgeRow.Name).ToLower() })
				{
					Badge->ApplyState(StartRow.State);
					TestBadgeShows(*Badge, StartRow.bOnlineLook, StartRow.Text);

					FStringOutputDevice BadgeOut;
					SKKBOnlineBadgePreview::PreviewBadge({ Spelling }, BadgeWorld, BadgeOut);
					TestBadgeShows(*Badge, BadgeRow.bOnlineLook, BadgeRow.Text);
					TestTrue(*FString::Printf(TEXT("reports one badge for '%s'"), *Spelling), BadgeOut.Contains(TEXT("on 1 badge(s)")));
					TestFalse(*FString::Printf(TEXT("no usage for '%s'"), *Spelling), BadgeOut.Contains(TEXT("Usage")));
				}
			}
		});

		It("collapses on Disabled in the editor", [this]()
		{
			UWorld* BadgeWorld = MakeBadgeWorld();
			ON_SCOPE_EXIT { BadgeWorld->DestroyWorld(false); };
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge(BadgeWorld);
			Badge->bEditorSession = true;
			FStringOutputDevice BadgeOut;
			SKKBOnlineBadgePreview::PreviewBadge({ TEXT("Disabled") }, BadgeWorld, BadgeOut);
			TestBadgeVisibility(TEXT("collapsed"), *Badge, ESlateVisibility::Collapsed);
		});

		It("prints the usage for a missing or unknown name and changes nothing", [this]()
		{
			UWorld* BadgeWorld = MakeBadgeWorld();
			ON_SCOPE_EXIT { BadgeWorld->DestroyWorld(false); };
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge(BadgeWorld);
			for (const TArray<FString>& BadgeArgs : { TArray<FString>{}, TArray<FString>{ TEXT("Sleeping") }, TArray<FString>{ TEXT("Online"), TEXT("Offline") } })
			{
				FStringOutputDevice BadgeOut;
				SKKBOnlineBadgePreview::PreviewBadge(BadgeArgs, BadgeWorld, BadgeOut);
				TestTrue(TEXT("usage"), BadgeOut.Contains(TEXT("Usage: skkb.RecordUi.PreviewBadge <Online|Offline|Unknown|Misconfigured|Disabled>")));
				TestTrue(TEXT("nothing written"), Badge->Txt_Status->GetText().IsEmpty());
			}
		});

		It("rejects the enum's synthetic _MAX state, with the usage and no change", [this]()
		{
			UWorld* BadgeWorld = MakeBadgeWorld();
			ON_SCOPE_EXIT { BadgeWorld->DestroyWorld(false); };
			USKKBOnlineBadgeWidgetTestDouble* Badge = MakeBadge(BadgeWorld);
			Badge->bEditorSession = false;
			Badge->Txt_Status->SetText(FText::FromString(TEXT("sentinel")));
			const UEnum* BadgeStates = StaticEnum<ESKKBOnlineState>();
			const FString MaxName = BadgeStates->GetNameStringByIndex(BadgeStates->NumEnums() - 1);
			TestTrue(TEXT("the reflected enum ends with a _MAX entry"), MaxName.EndsWith(TEXT("_MAX")));

			for (const FString& BadgeName : { MaxName, MaxName.ToLower(), FString(TEXT("ESKKBOnlineState_MAX")) })
			{
				FStringOutputDevice BadgeOut;
				SKKBOnlineBadgePreview::PreviewBadge({ BadgeName }, BadgeWorld, BadgeOut);
				TestTrue(*FString::Printf(TEXT("usage for '%s'"), *BadgeName), BadgeOut.Contains(TEXT("Usage: skkb.RecordUi.PreviewBadge <Online|Offline|Unknown|Misconfigured|Disabled>")));
				TestEqualSensitive(TEXT("text untouched"), Badge->Txt_Status->GetText().ToString(), TEXT("sentinel"));
				TestNull(TEXT("icon untouched"), Badge->Img_Status->GetBrush().GetResourceObject());
				TestBadgeVisibility(TEXT("visibility untouched"), *Badge, BadgeDesignerVisibility);
			}
		});

		It("says so and touches no badge without a world", [this]()
		{
			// A badge outside any world has a null world too; it must not count as "in" a null world.
			USKKBOnlineBadgeWidgetTestDouble* DetachedBadge = MakeBadge();
			DetachedBadge->bEditorSession = false;
			DetachedBadge->Txt_Status->SetText(FText::FromString(TEXT("sentinel")));
			TestNull(TEXT("the detached badge has no world"), DetachedBadge->GetWorld());

			FStringOutputDevice BadgeOut;
			SKKBOnlineBadgePreview::PreviewBadge({ TEXT("Online") }, nullptr, BadgeOut);
			TestTrue(TEXT("says there is no world"), BadgeOut.Contains(TEXT("no world")));
			TestEqualSensitive(TEXT("text untouched"), DetachedBadge->Txt_Status->GetText().ToString(), TEXT("sentinel"));
			TestNull(TEXT("icon untouched"), DetachedBadge->Img_Status->GetBrush().GetResourceObject());
		});

		It("skips an archetype badge of the world", [this]()
		{
			UWorld* BadgeWorld = MakeBadgeWorld();
			ON_SCOPE_EXIT { BadgeWorld->DestroyWorld(false); };
			USKKBOnlineBadgeWidgetTestDouble* ArchetypeBadge = MakeBadge(BadgeWorld);
			ArchetypeBadge->SetFlags(RF_ArchetypeObject);
			ArchetypeBadge->bEditorSession = false;
			ArchetypeBadge->Txt_Status->SetText(FText::FromString(TEXT("sentinel")));
			TestTrue(TEXT("the archetype badge is in the world"), ArchetypeBadge->GetWorld() == BadgeWorld);

			FStringOutputDevice AloneOut;
			SKKBOnlineBadgePreview::PreviewBadge({ TEXT("Online") }, BadgeWorld, AloneOut);
			TestTrue(TEXT("no badge is left to show"), AloneOut.Contains(TEXT("no online badge")));
			TestEqualSensitive(TEXT("text untouched"), ArchetypeBadge->Txt_Status->GetText().ToString(), TEXT("sentinel"));

			USKKBOnlineBadgeWidgetTestDouble* LiveBadge = MakeBadge(BadgeWorld);
			LiveBadge->bEditorSession = false;
			FStringOutputDevice LiveOut;
			SKKBOnlineBadgePreview::PreviewBadge({ TEXT("Online") }, BadgeWorld, LiveOut);
			TestBadgeShows(*LiveBadge, true, TEXT("ONLINE"));
			TestTrue(TEXT("counts the live badge only"), LiveOut.Contains(TEXT("on 1 badge(s)")));
			TestEqualSensitive(TEXT("archetype text untouched"), ArchetypeBadge->Txt_Status->GetText().ToString(), TEXT("sentinel"));
		});

		It("says so when the world has no badge", [this]()
		{
			UWorld* BadgeWorld = MakeBadgeWorld();
			ON_SCOPE_EXIT { BadgeWorld->DestroyWorld(false); };
			FStringOutputDevice BadgeOut;
			SKKBOnlineBadgePreview::PreviewBadge({ TEXT("Online") }, BadgeWorld, BadgeOut);
			TestTrue(TEXT("no badge"), BadgeOut.Contains(TEXT("no online badge")));
		});
	});
#endif
}

#endif

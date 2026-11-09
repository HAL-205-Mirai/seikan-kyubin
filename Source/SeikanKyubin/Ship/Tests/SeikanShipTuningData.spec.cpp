#include "Misc/AutomationTest.h"

#include "FlightBodyParams.h"
#include "Misc/Guid.h"
#include "Ship/SeikanShipTuning.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanShipTuningDataSpec, "SeikanKyubin.Ship.TuningData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** A USeikanShipTuning in /Temp, so a test never writes the designers' asset. */
	USeikanShipTuning* Tuning = nullptr;
	UPackage* Package = nullptr;

#if WITH_EDITOR
	/** Watches OnObjectPropertyChanged for one tuning: how many notifications fired, and the state each saw. */
	struct FSeikanShipNotificationProbe
	{
		int32 Count = 0;
		float Clearance = -1.f;
		uint32 Version = 0;

		explicit FSeikanShipNotificationProbe(USeikanShipTuning* InTuning)
		{
			Handle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddLambda(
				[this, InTuning](UObject* ChangedObject, FPropertyChangedEvent&)
				{
					if (ChangedObject != InTuning)
					{
						return;
					}
					++Count;
					Clearance = InTuning->Body.GroundClearance;
					Version = InTuning->GetEditVersion();
				});
		}

		~FSeikanShipNotificationProbe()
		{
			FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(Handle);
		}

	private:
		FDelegateHandle Handle;
	};
#endif

END_DEFINE_SPEC(FSeikanShipTuningDataSpec)

void FSeikanShipTuningDataSpec::Define()
{
	BeforeEach([this]()
	{
		Package = CreatePackage(*FString::Printf(TEXT("/Temp/SeikanShipTuningData/%s"),
			*FGuid::NewGuid().ToString(EGuidFormats::Digits)));
		Tuning = NewObject<USeikanShipTuning>(Package, TEXT("Tuning"), RF_Public | RF_Standalone);
		TestNotNull(TEXT("the tuning"), Tuning);
	});

	AfterEach([this]()
	{
		if (Tuning)
		{
			Tuning->MarkAsGarbage();
			Tuning = nullptr;
		}
		if (Package)
		{
			Package->MarkAsGarbage();
			Package = nullptr;
		}
	});

	It("derives the class defaults' ground clearance from the collision radius", [this]()
	{
		const USeikanShipTuning* ClassDefaults = GetDefault<USeikanShipTuning>();
		if (!TestNotNull(TEXT("USeikanShipTuning defaults"), ClassDefaults))
		{
			return;
		}
		// The value itself belongs to SeikanShipTuningDefaults.spec.cpp; this test only checks the relation.
		TestEqual(TEXT("Body.GroundClearance is the collision radius"), ClassDefaults->Body.GroundClearance,
			ClassDefaults->CollisionRadiusM, 1e-6f);
	});

	It("normalizes and counts one edit in NotifyEdited", [this]()
	{
		if (!TestNotNull(TEXT("the tuning"), Tuning))
		{
			return;
		}
		const uint32 Version = Tuning->GetEditVersion();
		TestEqual(TEXT("a new tuning starts at version 0"), static_cast<int64>(Version), static_cast<int64>(0));

		Tuning->CollisionRadiusM = 2.f;
		Tuning->Body.GroundClearance = 5.f;
		Tuning->NotifyEdited();

		TestEqual(TEXT("Body.GroundClearance follows CollisionRadiusM"), Tuning->Body.GroundClearance, 2.f, 1e-6f);
		TestEqual(TEXT("one edit bumps the version once"), static_cast<int64>(Tuning->GetEditVersion()),
			static_cast<int64>(Version + 1));
	});

#if WITH_EDITOR
	It("normalizes and counts one edit for a details-panel edit of a nested field", [this]()
	{
		if (!TestNotNull(TEXT("the tuning"), Tuning))
		{
			return;
		}
		FProperty* BodyProperty = FindFProperty<FProperty>(USeikanShipTuning::StaticClass(),
			GET_MEMBER_NAME_CHECKED(USeikanShipTuning, Body));
		FProperty* FrictionProperty = FindFProperty<FProperty>(FFlightBodyParams::StaticStruct(),
			GET_MEMBER_NAME_CHECKED(FFlightBodyParams, Friction));
		if (!TestNotNull(TEXT("the Body property"), BodyProperty)
			|| !TestNotNull(TEXT("the Friction property"), FrictionProperty))
		{
			return;
		}

		// A details-panel edit of Body.Friction arrives as an edit chain: Body is the member, Friction the active leaf.
		FEditPropertyChain Chain;
		Chain.AddHead(BodyProperty);
		Chain.AddTail(FrictionProperty);
		TestTrue(TEXT("Body is the member node"), Chain.SetActiveMemberPropertyNode(BodyProperty));
		TestTrue(TEXT("Friction is the active node"), Chain.SetActivePropertyNode(FrictionProperty));
		FPropertyChangedEvent ChangeEvent(FrictionProperty, EPropertyChangeType::ValueSet);
		FPropertyChangedChainEvent ChainEvent(Chain, ChangeEvent);

		Tuning->CollisionRadiusM = 2.f;
		Tuning->Body.GroundClearance = 5.f;
		const uint32 Version = Tuning->GetEditVersion();
		Tuning->Body.Friction = 0.4f;
		FSeikanShipNotificationProbe Probe(Tuning);
		Tuning->PostEditChangeChainProperty(ChainEvent);

		TestEqual(TEXT("the edit lands"), Tuning->Body.Friction, 0.4f, 1e-6f);
		TestEqual(TEXT("Body.GroundClearance follows CollisionRadiusM"), Tuning->Body.GroundClearance, 2.f, 1e-6f);
		TestEqual(TEXT("one edit bumps the version once"), static_cast<int64>(Tuning->GetEditVersion()),
			static_cast<int64>(Version + 1));
		TestEqual(TEXT("one edit broadcasts one property change"), Probe.Count, 1);
		TestEqual(TEXT("the broadcast sees the normalized clearance"), Probe.Clearance, 2.f, 1e-6f);
		TestEqual(TEXT("the broadcast sees the new version"), static_cast<int64>(Probe.Version),
			static_cast<int64>(Version + 1));
	});

	It("normalizes and counts one edit on undo", [this]()
	{
		if (!TestNotNull(TEXT("the tuning"), Tuning))
		{
			return;
		}
		Tuning->CollisionRadiusM = 2.f;
		Tuning->Body.GroundClearance = 5.f;
		const uint32 Version = Tuning->GetEditVersion();
		FSeikanShipNotificationProbe Probe(Tuning);
		Tuning->PostEditUndo();

		TestEqual(TEXT("Body.GroundClearance follows CollisionRadiusM"), Tuning->Body.GroundClearance, 2.f, 1e-6f);
		TestEqual(TEXT("one undo bumps the version once"), static_cast<int64>(Tuning->GetEditVersion()),
			static_cast<int64>(Version + 1));
		TestEqual(TEXT("one undo broadcasts one property change"), Probe.Count, 1);
		TestEqual(TEXT("the broadcast sees the normalized clearance"), Probe.Clearance, 2.f, 1e-6f);
		TestEqual(TEXT("the broadcast sees the new version"), static_cast<int64>(Probe.Version),
			static_cast<int64>(Version + 1));
	});
#endif

	It("normalizes on load without counting an edit", [this]()
	{
		if (!TestNotNull(TEXT("the tuning"), Tuning))
		{
			return;
		}
		Tuning->CollisionRadiusM = 2.f;
		Tuning->Body.GroundClearance = 5.f;
		const uint32 Version = Tuning->GetEditVersion();
		Tuning->PostLoad();

		TestEqual(TEXT("Body.GroundClearance follows CollisionRadiusM"), Tuning->Body.GroundClearance, 2.f, 1e-6f);
		TestEqual(TEXT("loading does not bump the version"), static_cast<int64>(Tuning->GetEditVersion()),
			static_cast<int64>(Version));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

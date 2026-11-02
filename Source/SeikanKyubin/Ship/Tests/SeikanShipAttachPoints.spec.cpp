#include "Misc/AutomationTest.h"

#include "Ship/SeikanShipAttachPoints.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanShipAttachPointsSpec, "SeikanKyubin.Ship.AttachPoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSeikanShipAttachPointsSpec)

void FSeikanShipAttachPointsSpec::Define()
{
	It("makes every attach point exactly once, as a row or as a row's mirror", [this]()
	{
		const TConstArrayView<FSeikanAttachPointSpec> Table = SeikanAttachPoints::GetTable();
		const int32 Count = static_cast<int32>(ESeikanAttachPoint::Count);
		TArray<int32> Made;
		Made.SetNumZeroed(Count);
		for (const FSeikanAttachPointSpec& Row : Table)
		{
			const int32 Point = static_cast<int32>(Row.Point);
			if (TestTrue(TEXT("a row names a real point"), Point < Count))
			{
				++Made[Point];
			}
			if (Row.Mirror != ESeikanAttachPoint::Count)
			{
				TestNotEqual(TEXT("a row does not mirror itself"), Row.Mirror, Row.Point);
				++Made[static_cast<int32>(Row.Mirror)];
			}
		}
		for (int32 Point = 0; Point < Count; ++Point)
		{
			const FName Name = SeikanAttachPoints::GetPointName(static_cast<ESeikanAttachPoint>(Point));
			TestEqual(*FString::Printf(TEXT("rows that make %s"), *Name.ToString()), Made[Point], 1);
		}
	});

	It("finds each row by its point and by its mirror", [this]()
	{
		bool bMirrored = true;
		const FSeikanAttachPointSpec* Muzzle = SeikanAttachPoints::FindSpec(ESeikanAttachPoint::CargoMuzzle, &bMirrored);
		if (TestNotNull(TEXT("the cargo muzzle's row"), Muzzle))
		{
			TestEqual(TEXT("its own row"), Muzzle->Point, ESeikanAttachPoint::CargoMuzzle);
			TestFalse(TEXT("not a mirror"), bMirrored);
		}

		const FSeikanAttachPointSpec* Left = SeikanAttachPoints::FindSpec(ESeikanAttachPoint::WingTipLeft, &bMirrored);
		if (TestNotNull(TEXT("the left wing tip's row"), Left))
		{
			TestEqual(TEXT("the right wing tip's row"), Left->Point, ESeikanAttachPoint::WingTipRight);
			TestTrue(TEXT("made as its mirror"), bMirrored);
		}

		TestNull(TEXT("no row for Count"), SeikanAttachPoints::FindSpec(ESeikanAttachPoint::Count));
	});

	It("names each point after its enum value and finds it by name, ignoring case", [this]()
	{
		TestEqualSensitive(TEXT("the cargo muzzle's name"),
			SeikanAttachPoints::GetPointName(ESeikanAttachPoint::CargoMuzzle).ToString(), FString(TEXT("CargoMuzzle")));
		TestEqualSensitive(TEXT("the left wing tip's name"),
			SeikanAttachPoints::GetPointName(ESeikanAttachPoint::WingTipLeft).ToString(), FString(TEXT("WingTipLeft")));

		ESeikanAttachPoint Point = ESeikanAttachPoint::Count;
		TestTrue(TEXT("finds cargomuzzle"), SeikanAttachPoints::FindPointByName(TEXT("cargomuzzle"), Point));
		TestEqual(TEXT("the cargo muzzle"), Point, ESeikanAttachPoint::CargoMuzzle);
		TestFalse(TEXT("no point named Nope"), SeikanAttachPoints::FindPointByName(TEXT("Nope"), Point));
		TestFalse(TEXT("Count is not a point"), SeikanAttachPoints::FindPointByName(TEXT("Count"), Point));
	});

	It("puts each anchor on the ship's axes at the model box's faces", [this]()
	{
		const FBox Box(FVector(-10.0, -20.0, -30.0), FVector(40.0, 50.0, 60.0));
		TestEqual(TEXT("origin"), SeikanAttachPoints::GetAnchorLocation(ESeikanAttachAnchor::Origin, Box), FVector::ZeroVector);
		TestEqual(TEXT("nose"), SeikanAttachPoints::GetAnchorLocation(ESeikanAttachAnchor::Nose, Box), FVector(40.0, 0.0, 0.0));
		TestEqual(TEXT("tail"), SeikanAttachPoints::GetAnchorLocation(ESeikanAttachAnchor::Tail, Box), FVector(-10.0, 0.0, 0.0));
		TestEqual(TEXT("right"), SeikanAttachPoints::GetAnchorLocation(ESeikanAttachAnchor::Right, Box), FVector(0.0, 50.0, 0.0));
		TestEqual(TEXT("left"), SeikanAttachPoints::GetAnchorLocation(ESeikanAttachAnchor::Left, Box), FVector(0.0, -20.0, 0.0));
		TestEqual(TEXT("top"), SeikanAttachPoints::GetAnchorLocation(ESeikanAttachAnchor::Top, Box), FVector(0.0, 0.0, 60.0));
		TestEqual(TEXT("bottom"), SeikanAttachPoints::GetAnchorLocation(ESeikanAttachAnchor::Bottom, Box), FVector(0.0, 0.0, -30.0));
	});

	It("puts every anchor at the origin without a model", [this]()
	{
		const FBox NoModel(ForceInit);
		for (const ESeikanAttachAnchor Anchor : { ESeikanAttachAnchor::Origin, ESeikanAttachAnchor::Nose,
			ESeikanAttachAnchor::Tail, ESeikanAttachAnchor::Right, ESeikanAttachAnchor::Left, ESeikanAttachAnchor::Top,
			ESeikanAttachAnchor::Bottom })
		{
			TestEqual(TEXT("anchor without a model"), SeikanAttachPoints::GetAnchorLocation(Anchor, NoModel), FVector::ZeroVector);
		}
	});

	It("writes a row the way the table spells it", [this]()
	{
		FSeikanAttachPointSpec Muzzle;
		Muzzle.Point = ESeikanAttachPoint::CargoMuzzle;
		Muzzle.Parent = ESeikanAttachParent::Body;
		Muzzle.Anchor = ESeikanAttachAnchor::Nose;
		TestEqualSensitive(TEXT("a row without a mirror"),
			SeikanAttachPoints::FormatRow(Muzzle, FVector(0.5, 0.0, -0.125)),
			FString(TEXT("{ ESeikanAttachPoint::CargoMuzzle, ESeikanAttachParent::Body, ESeikanAttachAnchor::Nose, FVector(0.5, 0.0, -0.125) },")));

		FSeikanAttachPointSpec Tip;
		Tip.Point = ESeikanAttachPoint::WingTipRight;
		Tip.Parent = ESeikanAttachParent::Visual;
		Tip.Anchor = ESeikanAttachAnchor::Right;
		Tip.Mirror = ESeikanAttachPoint::WingTipLeft;
		TestEqualSensitive(TEXT("a mirrored row, with a negative zero, a long fraction and float noise"),
			SeikanAttachPoints::FormatRow(Tip, FVector(-0.0, 0.1 + 0.2, 0.4125)),
			FString(TEXT("{ ESeikanAttachPoint::WingTipRight, ESeikanAttachParent::Visual, ESeikanAttachAnchor::Right, FVector(0.0, 0.3, 0.4125), ESeikanAttachPoint::WingTipLeft },")));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

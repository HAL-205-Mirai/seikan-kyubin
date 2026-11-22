#include "Misc/AutomationTest.h"

#include "Ship/SKKBShipAttachPoints.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBShipAttachPointsSpec, "SKKB.Ship.AttachPoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBShipAttachPointsSpec)

void FSKKBShipAttachPointsSpec::Define()
{
	It("makes every attach point exactly once, as a row or as a row's mirror", [this]()
	{
		const TConstArrayView<FSKKBAttachPointSpec> Table = SKKBAttachPoints::GetTable();
		const int32 Count = static_cast<int32>(ESKKBAttachPoint::Count);
		// GetPointName and the guards below take their bound from Count, so an enumerator added past Count would get
		// the NAME_None GetPointName returns and stay out of every check here. The enum's registration appends a
		// synthetic _MAX sentinel (UEnum::SetEnums), so the registered list is Count + 2 long exactly while Count is
		// the last real enumerator.
		TestEqual(TEXT("Count is the last enumerator"), StaticEnum<ESKKBAttachPoint>()->NumEnums() - 2, Count);
		TArray<int32> Made;
		Made.SetNumZeroed(Count);
		for (const FSKKBAttachPointSpec& Row : Table)
		{
			const int32 Point = static_cast<int32>(Row.Point);
			if (TestTrue(TEXT("a row names a real point"), Point < Count))
			{
				++Made[Point];
			}
			if (Row.Mirror != ESKKBAttachPoint::Count)
			{
				TestNotEqual(TEXT("a row does not mirror itself"), Row.Mirror, Row.Point);
				if (TestTrue(TEXT("a row mirrors a real point"), static_cast<int32>(Row.Mirror) < Count))
				{
					++Made[static_cast<int32>(Row.Mirror)];
				}
			}
		}
		for (int32 Point = 0; Point < Count; ++Point)
		{
			const FName Name = SKKBAttachPoints::GetPointName(static_cast<ESKKBAttachPoint>(Point));
			TestEqual(*FString::Printf(TEXT("rows that make %s"), *Name.ToString()), Made[Point], 1);
		}
	});

	It("finds each row by its point and by its mirror", [this]()
	{
		bool bMirrored = true;
		const FSKKBAttachPointSpec* Muzzle = SKKBAttachPoints::FindSpec(ESKKBAttachPoint::CargoMuzzle, &bMirrored);
		if (TestNotNull(TEXT("the cargo muzzle's row"), Muzzle))
		{
			TestEqual(TEXT("its own row"), Muzzle->Point, ESKKBAttachPoint::CargoMuzzle);
			TestFalse(TEXT("not a mirror"), bMirrored);
		}

		const FSKKBAttachPointSpec* Left = SKKBAttachPoints::FindSpec(ESKKBAttachPoint::WingTipLeft, &bMirrored);
		if (TestNotNull(TEXT("the left wing tip's row"), Left))
		{
			TestEqual(TEXT("the right wing tip's row"), Left->Point, ESKKBAttachPoint::WingTipRight);
			TestTrue(TEXT("made as its mirror"), bMirrored);
		}

		bool bMissMirrored = true;
		TestNull(TEXT("no row for Count"), SKKBAttachPoints::FindSpec(ESKKBAttachPoint::Count, &bMissMirrored));
		TestFalse(TEXT("the out flag is false on a miss"), bMissMirrored);
	});

	It("pins the game's attach point rows", [this]()
	{
		// The one place the table's own values are pinned: a deliberate table change updates this test with it.
		const FSKKBAttachPointSpec* Muzzle = SKKBAttachPoints::FindSpec(ESKKBAttachPoint::CargoMuzzle);
		if (TestNotNull(TEXT("the cargo muzzle's row"), Muzzle))
		{
			TestEqual(TEXT("muzzle point"), Muzzle->Point, ESKKBAttachPoint::CargoMuzzle);
			TestEqual(TEXT("muzzle parent"), Muzzle->Parent, ESKKBAttachParent::Body);
			TestEqual(TEXT("muzzle anchor"), Muzzle->Anchor, ESKKBAttachAnchor::Nose);
			TestTrue(*FString::Printf(TEXT("muzzle offset: %s"), *Muzzle->OffsetM.ToString()),
				Muzzle->OffsetM.Equals(FVector(0.4, 0.0, 0.0), 1e-6));
			TestEqual(TEXT("muzzle is its own row"), Muzzle->Mirror, ESKKBAttachPoint::Count);
		}

		const FSKKBAttachPointSpec* WingTips = SKKBAttachPoints::FindSpec(ESKKBAttachPoint::WingTipRight);
		if (TestNotNull(TEXT("the wing tips' row"), WingTips))
		{
			TestEqual(TEXT("wing tip point"), WingTips->Point, ESKKBAttachPoint::WingTipRight);
			TestEqual(TEXT("wing tip parent"), WingTips->Parent, ESKKBAttachParent::WingRight);
			TestEqual(TEXT("wing tip anchor"), WingTips->Anchor, ESKKBAttachAnchor::Right);
			TestTrue(*FString::Printf(TEXT("wing tip offset: %s"), *WingTips->OffsetM.ToString()),
				WingTips->OffsetM.Equals(FVector(-0.4714, 0.0, -0.2977), 1e-6));
			TestEqual(TEXT("wing tip mirror"), WingTips->Mirror, ESKKBAttachPoint::WingTipLeft);
		}

		const FSKKBAttachPointSpec* Nozzle = SKKBAttachPoints::FindSpec(ESKKBAttachPoint::ExhaustNozzle);
		if (TestNotNull(TEXT("the exhaust nozzle's row"), Nozzle))
		{
			TestEqual(TEXT("nozzle point"), Nozzle->Point, ESKKBAttachPoint::ExhaustNozzle);
			TestEqual(TEXT("nozzle parent"), Nozzle->Parent, ESKKBAttachParent::Visual);
			TestEqual(TEXT("nozzle anchor"), Nozzle->Anchor, ESKKBAttachAnchor::Tail);
			TestTrue(*FString::Printf(TEXT("nozzle offset: %s"), *Nozzle->OffsetM.ToString()),
				Nozzle->OffsetM.Equals(FVector(0.071468, 0.0, -0.241803), 1e-6));
			TestEqual(TEXT("nozzle is its own row"), Nozzle->Mirror, ESKKBAttachPoint::Count);
		}
	});

	It("gives each point its row's parent, the mirror's wing on the other side", [this]()
	{
		TestEqual(TEXT("the cargo muzzle hangs on the body"),
			SKKBAttachPoints::GetParent(ESKKBAttachPoint::CargoMuzzle), ESKKBAttachParent::Body);
		TestEqual(TEXT("the right wing tip hangs on the right wing"),
			SKKBAttachPoints::GetParent(ESKKBAttachPoint::WingTipRight), ESKKBAttachParent::WingRight);
		TestEqual(TEXT("the left wing tip, the row's mirror, hangs on the left wing"),
			SKKBAttachPoints::GetParent(ESKKBAttachPoint::WingTipLeft), ESKKBAttachParent::WingLeft);
		TestEqual(TEXT("the cargo ring hangs on the visual root"),
			SKKBAttachPoints::GetParent(ESKKBAttachPoint::CargoRing), ESKKBAttachParent::Visual);
	});

	It("names each point after its enum value and finds it by name, ignoring case", [this]()
	{
		TestEqualSensitive(TEXT("the cargo muzzle's name"),
			SKKBAttachPoints::GetPointName(ESKKBAttachPoint::CargoMuzzle).ToString(), FString(TEXT("CargoMuzzle")));
		TestEqualSensitive(TEXT("the left wing tip's name"),
			SKKBAttachPoints::GetPointName(ESKKBAttachPoint::WingTipLeft).ToString(), FString(TEXT("WingTipLeft")));

		ESKKBAttachPoint Point = ESKKBAttachPoint::Count;
		TestTrue(TEXT("finds cargomuzzle"), SKKBAttachPoints::FindPointByName(TEXT("cargomuzzle"), Point));
		TestEqual(TEXT("the cargo muzzle"), Point, ESKKBAttachPoint::CargoMuzzle);
		TestFalse(TEXT("no point named Nope"), SKKBAttachPoints::FindPointByName(TEXT("Nope"), Point));
		TestFalse(TEXT("Count is not a point"), SKKBAttachPoints::FindPointByName(TEXT("Count"), Point));
		TestTrue(TEXT("Count has no name"), SKKBAttachPoints::GetPointName(ESKKBAttachPoint::Count).IsNone());
	});

	It("puts each anchor on the ship's axes at the model box's faces", [this]()
	{
		const FBox Box(FVector(-10.0, -20.0, -30.0), FVector(40.0, 50.0, 60.0));
		TestEqual(TEXT("origin"), SKKBAttachPoints::GetAnchorLocation(ESKKBAttachAnchor::Origin, Box), FVector::ZeroVector);
		TestEqual(TEXT("nose"), SKKBAttachPoints::GetAnchorLocation(ESKKBAttachAnchor::Nose, Box), FVector(40.0, 0.0, 0.0));
		TestEqual(TEXT("tail"), SKKBAttachPoints::GetAnchorLocation(ESKKBAttachAnchor::Tail, Box), FVector(-10.0, 0.0, 0.0));
		TestEqual(TEXT("right"), SKKBAttachPoints::GetAnchorLocation(ESKKBAttachAnchor::Right, Box), FVector(0.0, 50.0, 0.0));
		TestEqual(TEXT("left"), SKKBAttachPoints::GetAnchorLocation(ESKKBAttachAnchor::Left, Box), FVector(0.0, -20.0, 0.0));
		TestEqual(TEXT("top"), SKKBAttachPoints::GetAnchorLocation(ESKKBAttachAnchor::Top, Box), FVector(0.0, 0.0, 60.0));
		TestEqual(TEXT("bottom"), SKKBAttachPoints::GetAnchorLocation(ESKKBAttachAnchor::Bottom, Box), FVector(0.0, 0.0, -30.0));
	});

	It("puts every anchor at the origin without a model", [this]()
	{
		const FBox NoModel(ForceInit);
		for (const ESKKBAttachAnchor Anchor : { ESKKBAttachAnchor::Origin, ESKKBAttachAnchor::Nose,
			ESKKBAttachAnchor::Tail, ESKKBAttachAnchor::Right, ESKKBAttachAnchor::Left, ESKKBAttachAnchor::Top,
			ESKKBAttachAnchor::Bottom })
		{
			TestEqual(TEXT("anchor without a model"), SKKBAttachPoints::GetAnchorLocation(Anchor, NoModel), FVector::ZeroVector);
		}
	});

	It("writes a row the way the table spells it", [this]()
	{
		FSKKBAttachPointSpec Muzzle;
		Muzzle.Point = ESKKBAttachPoint::CargoMuzzle;
		Muzzle.Parent = ESKKBAttachParent::Body;
		Muzzle.Anchor = ESKKBAttachAnchor::Nose;
		TestEqualSensitive(TEXT("a row without a mirror"),
			SKKBAttachPoints::FormatRow(Muzzle, FVector(0.5, 0.0, -0.125)),
			FString(TEXT("{ ESKKBAttachPoint::CargoMuzzle, ESKKBAttachParent::Body, ESKKBAttachAnchor::Nose, FVector(0.5, 0.0, -0.125) },")));

		FSKKBAttachPointSpec Tip;
		Tip.Point = ESKKBAttachPoint::WingTipRight;
		Tip.Parent = ESKKBAttachParent::Visual;
		Tip.Anchor = ESKKBAttachAnchor::Right;
		Tip.Mirror = ESKKBAttachPoint::WingTipLeft;
		TestEqualSensitive(TEXT("a mirrored row, with a negative zero, a long fraction and float noise"),
			SKKBAttachPoints::FormatRow(Tip, FVector(-0.0, 0.1 + 0.2, 0.4125)),
			FString(TEXT("{ ESKKBAttachPoint::WingTipRight, ESKKBAttachParent::Visual, ESKKBAttachAnchor::Right, FVector(0.0, 0.3, 0.4125), ESKKBAttachPoint::WingTipLeft },")));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

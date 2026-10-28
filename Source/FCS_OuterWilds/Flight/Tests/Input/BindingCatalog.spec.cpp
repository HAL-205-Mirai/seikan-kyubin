#include "Misc/AutomationTest.h"
#include "Flight/Input/BindingCatalog.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BindingCatalogSpec
{
	int32 Count(EShipControlMode Mode, EBindingDevice Device)
	{
		int32 Found = 0;
		for (const FBindingEntry& Entry : BindingCatalog::Entries())
		{
			Found += Entry.Mode == Mode && Entry.Device == Device ? 1 : 0;
		}
		return Found;
	}
}

BEGIN_DEFINE_SPEC(FBindingCatalogSpec, "FCS.Flight.Input.BindingCatalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	void ExpectKey(const TCHAR* What, const FKey& Actual, const FKey& Expected)
	{
		TestEqual(What, Actual.ToString(), Expected.ToString());
	}

	/** Mappings must hold every catalog entry of Mode and Device exactly once, and nothing else. */
	void ExpectCoversOnce(const FString& What, EShipControlMode Mode, EBindingDevice Device, const TArray<FName>& Mappings)
	{
		TMap<FName, int32> Seen;
		for (const FName& Name : Mappings)
		{
			++Seen.FindOrAdd(Name);
		}
		for (const FBindingEntry& Entry : BindingCatalog::Entries())
		{
			const int32 Expected = Entry.Mode == Mode && Entry.Device == Device ? 1 : 0;
			TestEqual(*FString::Printf(TEXT("%s shows %s"), *What, *Entry.Name.ToString()), Seen.FindRef(Entry.Name), Expected);
		}
		TestEqual(*FString::Printf(TEXT("%s shows only catalog mappings"), *What), Mappings.Num(), BindingCatalogSpec::Count(Mode, Device));
	}

END_DEFINE_SPEC(FBindingCatalogSpec)

void FBindingCatalogSpec::Define()
{
	It("lists 51 rebindable mappings with unique names", [this]()
	{
		TestEqual(TEXT("total"), BindingCatalog::Entries().Num(), 51);
		TestEqual(TEXT("Outer Wilds keyboard/mouse"), BindingCatalogSpec::Count(EShipControlMode::OuterWilds, EBindingDevice::KeyboardMouse), 10);
		TestEqual(TEXT("Outer Wilds gamepad"), BindingCatalogSpec::Count(EShipControlMode::OuterWilds, EBindingDevice::Gamepad), 6);
		TestEqual(TEXT("Jet keyboard/mouse"), BindingCatalogSpec::Count(EShipControlMode::Jet, EBindingDevice::KeyboardMouse), 13);
		TestEqual(TEXT("Jet gamepad"), BindingCatalogSpec::Count(EShipControlMode::Jet, EBindingDevice::Gamepad), 8);
		TestEqual(TEXT("Drive keyboard/mouse"), BindingCatalogSpec::Count(EShipControlMode::Drive, EBindingDevice::KeyboardMouse), 9);
		TestEqual(TEXT("Drive gamepad"), BindingCatalogSpec::Count(EShipControlMode::Drive, EBindingDevice::Gamepad), 5);
		TSet<FName> Names;
		for (const FBindingEntry& Entry : BindingCatalog::Entries())
		{
			TestFalse(*FString::Printf(TEXT("%s is unique"), *Entry.Name.ToString()), Names.Contains(Entry.Name));
			Names.Add(Entry.Name);
			TestTrue(*FString::Printf(TEXT("Find(%s)"), *Entry.Name.ToString()), BindingCatalog::Find(Entry.Name) == &Entry);
		}
		TestNull(TEXT("unknown name"), BindingCatalog::Find(TEXT("Nope")));
		TestNull(TEXT("no name"), BindingCatalog::Find(NAME_None));
		TestEqual(TEXT("default keys"), BindingCatalog::DefaultKeys().Num(), 51);
	});

	It("holds the Outer Wilds brake on F and gamepad X", [this]()
	{
		const FBindingEntry* Kbm = BindingCatalog::Find(TEXT("OW_Brake_KBM"));
		const FBindingEntry* Pad = BindingCatalog::Find(TEXT("OW_Brake_Pad"));
		if (TestNotNull(TEXT("keyboard/mouse"), Kbm) && TestNotNull(TEXT("gamepad"), Pad))
		{
			TestTrue(TEXT("F"), Kbm->DefaultKey == EKeys::F && Kbm->Mode == EShipControlMode::OuterWilds && Kbm->Label == EFlightText::BrakeHold);
			TestTrue(TEXT("X"), Pad->DefaultKey == EKeys::Gamepad_FaceButton_Left && Pad->Mode == EShipControlMode::OuterWilds && Pad->Label == EFlightText::BrakeHold);
		}
	});

	It("names each mapping after its mode and device and gives it a button of that device", [this]()
	{
		for (const FBindingEntry& Entry : BindingCatalog::Entries())
		{
			const FString Name = Entry.Name.ToString();
			const TCHAR* Prefix = Entry.Mode == EShipControlMode::Jet ? TEXT("Jet_") : Entry.Mode == EShipControlMode::Drive ? TEXT("Drive_") : TEXT("OW_");
			TestTrue(*FString::Printf(TEXT("%s mode prefix"), *Name), Name.StartsWith(Prefix));
			TestTrue(*FString::Printf(TEXT("%s device suffix"), *Name), Name.EndsWith(Entry.Device == EBindingDevice::Gamepad ? TEXT("_Pad") : TEXT("_KBM")));
			TestTrue(*FString::Printf(TEXT("%s default is valid"), *Name), Entry.DefaultKey.IsValid());
			TestTrue(*FString::Printf(TEXT("%s default is on its device"), *Name), Entry.DefaultKey.IsGamepadKey() == (Entry.Device == EBindingDevice::Gamepad));
			TestFalse(*FString::Printf(TEXT("%s default is not a stick"), *Name), Entry.DefaultKey.IsAxis2D());
		}
	});

	It("keeps the designed default keys", [this]()
	{
		const TMap<FName, FKey> Keys = BindingCatalog::DefaultKeys();
		ExpectKey(TEXT("Jet afterburner keyboard"), Keys.FindRef(TEXT("Jet_Afterburner_KBM")), EKeys::LeftAlt);
		ExpectKey(TEXT("Jet nose down keyboard"), Keys.FindRef(TEXT("Jet_PitchDown_KBM")), EKeys::W);
		ExpectKey(TEXT("Jet free look"), Keys.FindRef(TEXT("Jet_FreeLook_KBM")), EKeys::RightMouseButton);
		ExpectKey(TEXT("Jet afterburner gamepad"), Keys.FindRef(TEXT("Jet_Afterburner_Pad")), EKeys::Gamepad_FaceButton_Bottom);
		ExpectKey(TEXT("Jet throttle up gamepad"), Keys.FindRef(TEXT("Jet_ThrottleUp_Pad")), EKeys::Gamepad_RightTriggerAxis);
		ExpectKey(TEXT("Outer Wilds up keyboard"), Keys.FindRef(TEXT("OW_Up_KBM")), EKeys::LeftAlt);
		ExpectKey(TEXT("Outer Wilds gravity gamepad"), Keys.FindRef(TEXT("OW_Gravity_Pad")), EKeys::Gamepad_Special_Left);
		ExpectKey(TEXT("Jet respawn keyboard"), Keys.FindRef(TEXT("Jet_Respawn_KBM")), EKeys::BackSpace);
		ExpectKey(TEXT("Outer Wilds respawn gamepad"), Keys.FindRef(TEXT("OW_Respawn_Pad")), EKeys::Gamepad_DPad_Down);
	});

	It("gives Drive the Outer Wilds movement keys and the Jet throttle keys", [this]()
	{
		const TMap<FName, FKey> Keys = BindingCatalog::DefaultKeys();
		ExpectKey(TEXT("forward"), Keys.FindRef(TEXT("Drive_Forward_KBM")), EKeys::W);
		ExpectKey(TEXT("back"), Keys.FindRef(TEXT("Drive_Back_KBM")), EKeys::S);
		ExpectKey(TEXT("turn left"), Keys.FindRef(TEXT("Drive_TurnLeft_KBM")), EKeys::A);
		ExpectKey(TEXT("turn right"), Keys.FindRef(TEXT("Drive_TurnRight_KBM")), EKeys::D);
		ExpectKey(TEXT("throttle up"), Keys.FindRef(TEXT("Drive_ThrottleUp_KBM")), EKeys::LeftShift);
		ExpectKey(TEXT("throttle down"), Keys.FindRef(TEXT("Drive_ThrottleDown_KBM")), EKeys::LeftControl);
		ExpectKey(TEXT("afterburner"), Keys.FindRef(TEXT("Drive_Afterburner_KBM")), EKeys::LeftAlt);
		ExpectKey(TEXT("gravity"), Keys.FindRef(TEXT("Drive_Gravity_KBM")), EKeys::G);
		ExpectKey(TEXT("respawn"), Keys.FindRef(TEXT("Drive_Respawn_KBM")), EKeys::BackSpace);
		ExpectKey(TEXT("throttle up pad"), Keys.FindRef(TEXT("Drive_ThrottleUp_Pad")), EKeys::Gamepad_RightTriggerAxis);
		ExpectKey(TEXT("throttle down pad"), Keys.FindRef(TEXT("Drive_ThrottleDown_Pad")), EKeys::Gamepad_LeftTriggerAxis);
		ExpectKey(TEXT("afterburner pad"), Keys.FindRef(TEXT("Drive_Afterburner_Pad")), EKeys::Gamepad_FaceButton_Bottom);
		ExpectKey(TEXT("gravity pad"), Keys.FindRef(TEXT("Drive_Gravity_Pad")), EKeys::Gamepad_Special_Left);
		ExpectKey(TEXT("respawn pad"), Keys.FindRef(TEXT("Drive_Respawn_Pad")), EKeys::Gamepad_DPad_Down);
	});

	It("puts every mapping in exactly one menu row, in its device's column", [this]()
	{
		for (const EShipControlMode Mode : { EShipControlMode::OuterWilds, EShipControlMode::Jet, EShipControlMode::Drive })
		{
			TArray<FName> KeyboardMouse;
			TArray<FName> Gamepad;
			for (const FBindingMenuRow& Row : BindingCatalog::MenuRows(Mode))
			{
				if (Row.KeyboardMouse.IsRebindable())
				{
					KeyboardMouse.Add(Row.KeyboardMouse.Mapping);
				}
				if (Row.Gamepad.IsRebindable())
				{
					Gamepad.Add(Row.Gamepad.Mapping);
				}
			}
			const FString ModeName = UEnum::GetValueAsString(Mode);
			ExpectCoversOnce(ModeName + TEXT(" menu keyboard/mouse"), Mode, EBindingDevice::KeyboardMouse, KeyboardMouse);
			ExpectCoversOnce(ModeName + TEXT(" menu gamepad"), Mode, EBindingDevice::Gamepad, Gamepad);
		}
		TestEqual(TEXT("Jet rows"), BindingCatalog::MenuRows(EShipControlMode::Jet).Num(), 14);
		TestEqual(TEXT("Outer Wilds rows"), BindingCatalog::MenuRows(EShipControlMode::OuterWilds).Num(), 11);
		TestEqual(TEXT("Drive rows"), BindingCatalog::MenuRows(EShipControlMode::Drive).Num(), 10);
	});

	It("shows every mapping of the mode and device on the overlay, ending with the pause keys", [this]()
	{
		for (const EShipControlMode Mode : { EShipControlMode::OuterWilds, EShipControlMode::Jet, EShipControlMode::Drive })
		{
			for (const EBindingDevice Device : { EBindingDevice::KeyboardMouse, EBindingDevice::Gamepad })
			{
				const TArray<FBindingOverlayLine> Lines = BindingCatalog::OverlayLines(Mode, Device);
				TArray<FName> Mappings;
				for (const FBindingOverlayLine& Line : Lines)
				{
					for (const FBindingCell& Cell : Line.Cells)
					{
						if (Cell.IsRebindable())
						{
							Mappings.Add(Cell.Mapping);
						}
					}
				}
				const FString What = FString::Printf(TEXT("%s %s overlay"), *UEnum::GetValueAsString(Mode),
					Device == EBindingDevice::Gamepad ? TEXT("gamepad") : TEXT("keyboard/mouse"));
				ExpectCoversOnce(What, Mode, Device, Mappings);
				if (!TestTrue(*(What + TEXT(" has lines")), Lines.Num() > 0))
				{
					continue;
				}
				const FBindingOverlayLine& Last = Lines.Last();
				TestTrue(*(What + TEXT(" ends with the pause line")), Last.Label == EFlightText::Pause);
				if (Device == EBindingDevice::Gamepad && TestEqual(*(What + TEXT(" pause keys")), Last.Cells.Num(), 1))
				{
					ExpectKey(TEXT("Menu"), Last.Cells[0].Fixed, EKeys::Gamepad_Special_Right);
				}
				if (Device == EBindingDevice::KeyboardMouse && TestEqual(*(What + TEXT(" pause keys")), Last.Cells.Num(), 2))
				{
					ExpectKey(TEXT("Esc"), Last.Cells[0].Fixed, EKeys::Escape);
					ExpectKey(TEXT("P"), Last.Cells[1].Fixed, EKeys::P);
				}
			}
		}
	});
}

#endif

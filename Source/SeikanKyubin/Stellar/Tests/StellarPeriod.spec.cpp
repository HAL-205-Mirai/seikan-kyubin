#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

BEGIN_DEFINE_SPEC(FStellarPeriodSpec, "SeikanKyubin.Stellar.Period",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	TStrongObjectPtr<UStellarSystemDefinition> Definition;
#if WITH_EDITOR
	void SendPlanetsEdit(EPropertyChangeType::Type ChangeType);
#endif
END_DEFINE_SPEC(FStellarPeriodSpec)

#if WITH_EDITOR
void FStellarPeriodSpec::SendPlanetsEdit(EPropertyChangeType::Type ChangeType)
{
	FProperty* PlanetsProperty = FindFieldChecked<FProperty>(UStellarSystemDefinition::StaticClass(), GET_MEMBER_NAME_CHECKED(UStellarSystemDefinition, Planets));
	FEditPropertyChain Chain;
	Chain.AddHead(PlanetsProperty);
	FPropertyChangedEvent PropertyEvent(PlanetsProperty, ChangeType);
	FPropertyChangedChainEvent Event(Chain, PropertyEvent);
	Definition->PostEditChangeChainProperty(Event);
}
#endif

void FStellarPeriodSpec::Define()
{
	BeforeEach([this]()
	{
		Definition.Reset(NewObject<UStellarSystemDefinition>());
		Definition->Planets.AddDefaulted();
	});

	AfterEach([this]()
	{
		Definition.Reset();
	});

	It("divides a full turn by the effective speed, ignoring direction", [this]()
	{
		TestEqual(TEXT("30 deg/s at 1x"), StellarOrbitMath::PeriodSeconds(30, 1).Get(0.0), 12.0);
		TestEqual(TEXT("30 deg/s at 2x"), StellarOrbitMath::PeriodSeconds(30, 2).Get(0.0), 6.0);
		TestEqual(TEXT("-30 deg/s at 1x"), StellarOrbitMath::PeriodSeconds(-30, 1).Get(0.0), 12.0);
		TestEqual(TEXT("formatted"), StellarOrbitMath::FormatPeriod(12.0), FString(TEXT("12.0 s")));
	});

	It("reports Stopped when the effective speed is zero", [this]()
	{
		TestFalse(TEXT("zero speed"), StellarOrbitMath::PeriodSeconds(0, 1).IsSet());
		TestFalse(TEXT("zero time scale"), StellarOrbitMath::PeriodSeconds(30, 0).IsSet());
		TestEqual(TEXT("formatted"), StellarOrbitMath::FormatPeriod(StellarOrbitMath::PeriodSeconds(0, 1)), FString(TEXT("Stopped")));
	});

	It("shows Stopped for a negative TimeScale, matching the runtime clamp", [this]()
	{
		Definition->TimeScale = -1.f;
		Definition->RefreshDerivedPeriods();
		TestEqual(TEXT("orbit"), Definition->Planets[0].OrbitPeriod, FString(TEXT("Stopped")));
		TestEqual(TEXT("spin"), Definition->Planets[0].SpinPeriod, FString(TEXT("Stopped")));
	});

#if WITH_EDITOR
	It("refreshes both periods on every edit, including interactive drags", [this]()
	{
		Definition->Planets[0].OrbitalSpeedDegS = 30.f;
		Definition->Planets[0].SpinSpeedDegS = 90.f;
		SendPlanetsEdit(EPropertyChangeType::ValueSet);
		TestEqual(TEXT("orbit"), Definition->Planets[0].OrbitPeriod, FString(TEXT("12.0 s")));
		TestEqual(TEXT("spin"), Definition->Planets[0].SpinPeriod, FString(TEXT("4.0 s")));

		Definition->Planets[0].OrbitalSpeedDegS = 60.f;
		SendPlanetsEdit(EPropertyChangeType::Interactive);
		TestEqual(TEXT("orbit after drag"), Definition->Planets[0].OrbitPeriod, FString(TEXT("6.0 s")));

		Definition->TimeScale = 2.f;
		SendPlanetsEdit(EPropertyChangeType::ValueSet);
		TestEqual(TEXT("orbit after TimeScale"), Definition->Planets[0].OrbitPeriod, FString(TEXT("3.0 s")));
		TestEqual(TEXT("spin after TimeScale"), Definition->Planets[0].SpinPeriod, FString(TEXT("2.0 s")));
	});
#endif
}

#endif

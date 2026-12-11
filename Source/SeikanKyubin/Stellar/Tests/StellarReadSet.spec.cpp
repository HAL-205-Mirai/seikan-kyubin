#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarReadSet.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/StrongObjectPtr.h"

BEGIN_DEFINE_SPEC(FStellarReadSetSpec, "SKKB.Stellar.ReadSet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
END_DEFINE_SPEC(FStellarReadSetSpec)

void FStellarReadSetSpec::Define()
{
	It("matches a recorded class to its class defaults and to a subobject of them", [this]()
	{
		const UClass* Recorded = APlanet::StaticClass();
		const APlanet* Defaults = GetDefault<APlanet>();
		TestTrue(TEXT("the class defaults"), StellarReadSet::IsAffectedBy(Defaults, Recorded));
		const USceneComponent* Root = Defaults->GetRootComponent();
		if (!TestNotNull(TEXT("a component of the defaults"), Root)) return;
		TestTrue(TEXT("a subobject of the class defaults"), StellarReadSet::IsAffectedBy(Root, Recorded));
		TestFalse(TEXT("the defaults of another class"), StellarReadSet::IsAffectedBy(GetDefault<AStar>(), Recorded));
		TestFalse(TEXT("a subobject of another class's defaults"), StellarReadSet::IsAffectedBy(GetDefault<AStar>()->GetRootComponent(), Recorded));
	});

	It("matches a recorded object to itself and to what lies inside it, and nothing else", [this]()
	{
		const TStrongObjectPtr<UStellarSystemDefinition> Read(NewObject<UStellarSystemDefinition>());
		const TStrongObjectPtr<UStellarSystemDefinition> Other(NewObject<UStellarSystemDefinition>());
		const TStrongObjectPtr<UObject> Inside(NewObject<UStellarSystemDefinition>(Read.Get()));
		TestTrue(TEXT("itself"), StellarReadSet::IsAffectedBy(Read.Get(), Read.Get()));
		TestTrue(TEXT("an object inside it"), StellarReadSet::IsAffectedBy(Inside.Get(), Read.Get()));
		TestFalse(TEXT("an unrelated object"), StellarReadSet::IsAffectedBy(Other.Get(), Read.Get()));
		TestFalse(TEXT("an unrelated object against a class"), StellarReadSet::IsAffectedBy(Other.Get(), APlanet::StaticClass()));
		TestFalse(TEXT("null"), StellarReadSet::IsAffectedBy(nullptr, Read.Get()));
	});

	It("adds only non-null objects, once", [this]()
	{
		StellarReadSet::FReadObjects ReadObjects;
		StellarReadSet::AddIfValid(ReadObjects, nullptr);
		StellarReadSet::AddIfValid(ReadObjects, APlanet::StaticClass());
		StellarReadSet::AddIfValid(ReadObjects, APlanet::StaticClass());
		TestEqual(TEXT("count"), ReadObjects.Num(), 1);
		TestTrue(TEXT("matches by class"), StellarReadSet::IsAffectedByAny(GetDefault<APlanet>(), ReadObjects));
	});
}

#endif

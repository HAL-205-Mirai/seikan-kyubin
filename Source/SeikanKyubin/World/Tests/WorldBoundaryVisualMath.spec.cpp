#include "Misc/AutomationTest.h"
#include "World/WorldBoundaryVisualMath.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldBoundaryVisualMathTest, "SeikanKyubin.World.WorldBoundaryVisualMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FWorldBoundaryVisualMathTest::RunTest(const FString& Parameters)
{
	using namespace WorldBoundaryVisualMath;
	TestEqual(TEXT("ring is absent before contact"), RippleAge(-1.0, 10.0), -1.0f);
	TestEqual(TEXT("ring starts at zero"), RippleAge(10.0, 10.0), 0.0f);
	TestEqual(TEXT("ring age continues beyond the former duration"), RippleAge(10.0, 12.0), 2.0f);
	TestEqual(TEXT("ring age stays finite"), RippleAge(0.0, TNumericLimits<double>::Max()), TNumericLimits<float>::Max());
	return true;
}

#endif

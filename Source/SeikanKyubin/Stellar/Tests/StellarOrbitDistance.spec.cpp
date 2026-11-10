#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Stellar/StellarOrbitDistance.h"

namespace StellarOrbitDistanceTest
{
	const FRotator XZPlane(0, 0, 90);

	FOrbitCurve Curve(double SemiMajorAxis, double SemiMinorAxis, const FVector& Center = FVector::ZeroVector,
		const FRotator& Plane = FRotator::ZeroRotator)
	{
		return {FTransform(Plane, Center), SemiMajorAxis, SemiMinorAxis};
	}
}

BEGIN_DEFINE_SPEC(FStellarOrbitDistanceSpec, "SeikanKyubin.Stellar.OrbitDistance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

	void ExpectDistance(const TCHAR* What, const FOrbitCurve& A, const FOrbitCurve& B, double Expected)
	{
		TestEqual(What, StellarOrbitDistance::MinimumDistance(A, B).MinDistanceCm, Expected, 0.5);
	}
END_DEFINE_SPEC(FStellarOrbitDistanceSpec)

void FStellarOrbitDistanceSpec::Define()
{
	using namespace StellarOrbitDistanceTest;

	It("measures coplanar circles", [this]()
	{
		ExpectDistance(TEXT("concentric"), Curve(1000, 1000), Curve(1500, 1500), 500);
		ExpectDistance(TEXT("offset centers"), Curve(1000, 1000), Curve(1000, 1000, FVector(3000, 0, 0)), 1000);
	});

	It("measures perpendicular circles that cross and that do not", [this]()
	{
		ExpectDistance(TEXT("crossing"), Curve(1000, 1000), Curve(1000, 1000, FVector::ZeroVector, XZPlane), 0);
		ExpectDistance(TEXT("apart"), Curve(1000, 1000), Curve(500, 500, FVector(2000, 0, 0), XZPlane), 500);
	});

	It("measures an ellipse against a concentric coplanar circle", [this]()
	{
		ExpectDistance(TEXT("crossing"), Curve(2000, 1000), Curve(1500, 1500), 0);
		ExpectDistance(TEXT("inside"), Curve(2000, 1800), Curve(1000, 1000), 800);
	});

	It("measures concentric circles on parallel planes", [this]()
	{
		ExpectDistance(TEXT("parallel planes"), Curve(1000, 1000), Curve(1000, 1000, FVector(0, 0, 300)), 300);
	});

	It("does not miss the minimum of a very flat ellipse", [this]()
	{
		ExpectDistance(TEXT("flat ellipse"), Curve(2000, 200), Curve(100, 100, FVector(0, 0, 500)), FMath::Sqrt(100.0 * 100.0 + 500.0 * 500.0));
	});

	It("is symmetric in its two orbits", [this]()
	{
		const FOrbitCurve A = Curve(2000, 1000, FVector(100, -200, 50), FRotator(10, 20, 30));
		const FOrbitCurve B = Curve(1500, 1500, FVector(-300, 400, 0), XZPlane);
		TestEqual(TEXT("swapped"), StellarOrbitDistance::MinimumDistance(A, B).MinDistanceCm,
			StellarOrbitDistance::MinimumDistance(B, A).MinDistanceCm, 0.5);
	});
}

#endif

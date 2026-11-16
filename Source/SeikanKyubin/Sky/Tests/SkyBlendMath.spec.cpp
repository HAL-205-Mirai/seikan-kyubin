#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Sky/SkyBlendMath.h"

BEGIN_DEFINE_SPEC(FSkyBlendMathSpec, "SKKB.Sky.BlendMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
END_DEFINE_SPEC(FSkyBlendMathSpec)

void FSkyBlendMathSpec::Define()
{
	It("shares the weight equally between equal distances", [this]()
	{
		const TArray<float> W = SkyBlendMath::Weights({ 5000.0, 5000.0, 5000.0 }, 15000.0);
		TestEqual(TEXT("count"), W.Num(), 3);
		for (int32 Index = 0; Index < W.Num(); ++Index)
		{
			TestEqual(*FString::Printf(TEXT("slot %d"), Index), W[Index], 1.f / 3.f, 1e-5f);
		}
	});

	It("splits half and half at the midpoint of two systems", [this]()
	{
		const TArray<float> W = SkyBlendMath::Weights({ 83200.0, 83200.0, 200000.0 }, 15000.0);
		TestEqual(TEXT("first"), W[0], 0.5f, 1e-3f);
		TestEqual(TEXT("second"), W[1], 0.5f, 1e-3f);
		TestTrue(TEXT("far system is negligible"), W[2] < 1e-3f);
	});

	It("gives almost all the weight to the system the camera is in", [this]()
	{
		const TArray<float> W = SkyBlendMath::Weights({ 0.0, 166400.0, 239000.0 }, 15000.0);
		TestTrue(TEXT("home"), W[0] > 0.9999f);
		TestTrue(TEXT("dense"), W[1] < 1e-4f);
		TestTrue(TEXT("sparse"), W[2] < 1e-4f);
	});

	It("follows exp(-(d - nearest) / L) between two systems", [this]()
	{
		const TArray<float> W = SkyBlendMath::Weights({ 10000.0, 25000.0 }, 15000.0);
		const float Far = FMath::Exp(-1.f);
		TestEqual(TEXT("near"), W[0], 1.f / (1.f + Far), 1e-5f);
		TestEqual(TEXT("far"), W[1], Far / (1.f + Far), 1e-5f);
	});

	It("always sums to one", [this]()
	{
		const TArray<float> W = SkyBlendMath::Weights({ 12345.0, 67890.0, 30000.0 }, 50000.0);
		TestEqual(TEXT("sum"), W[0] + W[1] + W[2], 1.f, 1e-5f);
	});

	It("switches to the nearest system when the transition length is zero or less", [this]()
	{
		for (const double Length : { 0.0, -100.0 })
		{
			const TArray<float> W = SkyBlendMath::Weights({ 20000.0, 10000.0, 30000.0 }, Length);
			TestEqual(*FString::Printf(TEXT("L=%g nearest"), Length), W[1], 1.f);
			TestEqual(*FString::Printf(TEXT("L=%g others"), Length), W[0] + W[2], 0.f);
		}
	});

	It("returns no weights for no distances", [this]()
	{
		TestEqual(TEXT("count"), SkyBlendMath::Weights({}, 15000.0).Num(), 0);
	});
}

#endif

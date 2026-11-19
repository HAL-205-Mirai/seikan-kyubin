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

	Describe("SmoothWeights", [this]()
	{
		It("snaps to the targets when the blend time is zero or less", [this]()
		{
			for (const double BlendTimeS : { 0.0, -1.0 })
			{
				const TArray<float> W = SkyBlendMath::SmoothWeights({ 1.f, 0.f, 0.f }, { 0.f, 0.25f, 0.75f }, BlendTimeS, 0.016);
				TestEqual(*FString::Printf(TEXT("T=%g slot 1"), BlendTimeS), W[1], 0.25f);
				TestEqual(*FString::Printf(TEXT("T=%g slot 2"), BlendTimeS), W[2], 0.75f);
			}
		});

		It("closes 1 - 1/e of the gap after one blend time", [this]()
		{
			const TArray<float> W = SkyBlendMath::SmoothWeights({ 1.f, 0.f }, { 0.f, 1.f }, 2.0, 2.0);
			TestEqual(TEXT("leaving"), W[0], FMath::Exp(-1.f), 1e-5f);
			TestEqual(TEXT("arriving"), W[1], 1.f - FMath::Exp(-1.f), 1e-5f);
		});

		It("keeps the weights summing to one", [this]()
		{
			const TArray<float> W = SkyBlendMath::SmoothWeights({ 0.7f, 0.2f, 0.1f }, { 0.1f, 0.3f, 0.6f }, 1.5, 0.4);
			TestEqual(TEXT("sum"), W[0] + W[1] + W[2], 1.f, 1e-5f);
		});
	});

	Describe("OffsetFromMidpointCm", [this]()
	{
		It("puts the even split at the midpoint", [this]()
		{
			TestEqual(TEXT("offset"), SkyBlendMath::OffsetFromMidpointCm(0.5, 15000.0), 0.0, 1e-6);
		});

		It("puts the 5% point ln(19) * L / 2 from the midpoint", [this]()
		{
			TestEqual(TEXT("offset"), SkyBlendMath::OffsetFromMidpointCm(0.05, 15000.0), FMath::Loge(19.0) * 7500.0, 1e-3);
		});

		It("agrees with Weights at that point", [this]()
		{
			constexpr double HalfSpanCm = 83200.0;
			const double OffsetCm = SkyBlendMath::OffsetFromMidpointCm(0.05, 15000.0);
			const TArray<float> W = SkyBlendMath::Weights({ HalfSpanCm - OffsetCm, HalfSpanCm + OffsetCm }, 15000.0);
			TestEqual(TEXT("far weight"), W[1], 0.05f, 1e-5f);
		});
	});

	Describe("BlendHues", [this]()
	{
		const auto Hue = [](const FLinearColor& Colour) { return SkyBlendMath::AtLuminance(Colour, 1.f); };

		It("mixes the hues by their weights", [this, Hue]()
		{
			const FLinearColor Mixed = SkyBlendMath::BlendHues({ 0.25f, 0.75f, 0.f }, { FLinearColor::Red, FLinearColor::Blue, FLinearColor::Green });
			TestTrue(TEXT("mixed"), Mixed.Equals(Hue(FLinearColor::Red) * 0.25f + Hue(FLinearColor::Blue) * 0.75f, 1e-4f));
		});

		It("does not let a brighter colour outweigh a dimmer one", [this, Hue]()
		{
			const FLinearColor Dim(0.2f, 0.3f, 0.6f);
			const FLinearColor Bright = FLinearColor(0.6f, 0.4f, 0.2f) * 3.f;
			const FLinearColor Mixed = SkyBlendMath::BlendHues({ 0.5f, 0.5f }, { Dim, Bright });
			TestTrue(TEXT("halfway between the hues"), Mixed.Equals(Hue(Dim) * 0.5f + Hue(Bright) * 0.5f, 1e-4f));
			TestEqual(TEXT("luminance 1"), Mixed.GetLuminance(), 1.f, 1e-4f);
		});

		It("ignores a colour that has no weight", [this, Hue]()
		{
			const FLinearColor Mixed = SkyBlendMath::BlendHues({ 1.f }, { FLinearColor::Red, FLinearColor::Blue, FLinearColor::Green });
			TestTrue(TEXT("first only"), Mixed.Equals(Hue(FLinearColor::Red), 1e-4f));
		});

		It("gives white without weights", [this]()
		{
			TestTrue(TEXT("white"), SkyBlendMath::BlendHues({}, { FLinearColor::Red }).Equals(FLinearColor::White, 1e-5f));
		});
	});

	Describe("AtLuminance", [this]()
	{
		It("keeps the hue and takes the luminance", [this]()
		{
			const FLinearColor Blue(0.2f, 0.4f, 0.8f);
			const FLinearColor Dim = SkyBlendMath::AtLuminance(Blue, 0.01f);
			TestEqual(TEXT("luminance"), Dim.GetLuminance(), 0.01f, 1e-5f);
			TestEqual(TEXT("hue kept"), Dim.B / Dim.R, Blue.B / Blue.R, 1e-3f);
		});

		It("gives grey for black", [this]()
		{
			TestTrue(TEXT("grey"), SkyBlendMath::AtLuminance(FLinearColor::Black, 0.25f).Equals(FLinearColor(0.25f, 0.25f, 0.25f), 1e-5f));
		});
	});
}

#endif

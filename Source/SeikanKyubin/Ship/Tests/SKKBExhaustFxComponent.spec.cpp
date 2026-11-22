#include "Misc/AutomationTest.h"

#include "Components/MaterialBillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Ship/SKKBExhaustFxComponent.h"
#include "Ship/SKKBExhaustFxParams.h"
#include "Ship/SKKBShipGlowComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBExhaustTestLogCapture.h"
#include "Ship/Tests/SKKBShipTestTuning.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBExhaustComponentSpec
{
	/** The glow slot the exhaust lights: the hull's engine nozzle (#51). */
	const FName ThrusterSlot(TEXT("M_Thruster"));

	/** The real scout materials the fixture hangs on that slot. */
	const TCHAR* const ThrusterMaterialPath = TEXT("/Game/Ship/Scout/MI_SKKBScoutThruster.MI_SKKBScoutThruster");
	const TCHAR* const FeedBallMaterialPath = TEXT("/Game/Ship/Scout/MI_SKKBScoutFeedBall.MI_SKKBScoutFeedBall");

	/** The log category the exhaust's one missing-part warning goes to. */
	const TCHAR* const LogCategoryName = TEXT("LogSKKBShip");

	/** The transient tuning's numbers: every asserted value differs from the class defaults. */
	constexpr float RiseS = 0.1f;
	constexpr float FallS = 0.2f;
	constexpr float PlumeFallS = 0.4f;
	constexpr float NozzleIdleIntensity = 0.6f;
	constexpr float NozzleRiseS = 0.15f;
	constexpr float NozzleFallS = 0.5f;
	constexpr float ThrustIntensity = 3.f;
	constexpr float BurnerIntensity = 7.f;
	constexpr float HaloShare = 0.25f;
	constexpr float HaloSizeM = 0.9f;
	constexpr float HazeStrength = 0.2f;
	constexpr float HazeBurnerStrength = 0.5f;
	constexpr float HazeLengthM = 2.0f;
	constexpr float HazeBurnerLengthM = 4.0f;
	constexpr float HazeWidthM = 0.9f;
	constexpr float HazeBurnerWidthM = 1.2f;
	constexpr float MotesPerSecond = 100.f;
	constexpr float MotesBurnerPerSecond = 300.f;
	constexpr float MoteLifetimeS = 0.5f;
	constexpr float MoteEjectSpeedMs = 5.f;
	constexpr float MoteSpreadMs = 2.f;
	constexpr float MoteSizeM = 0.05f;
	constexpr float MoteInheritShare = 0.8f;
	constexpr float PlumeLengthM = 2.5f;
	constexpr float PlumeBurnerLengthM = 5.5f;
	constexpr float PlumeIntensity = 1.2f;
	constexpr float PlumeBurnerIntensity = 3.5f;
	constexpr float PlumeWidthM = 0.5f;
	constexpr float PlumeGlowShare = 0.4f;
	constexpr float PlumeGlowWidthScale = 2.f;
	constexpr float PlumeGlowLengthScale = 0.8f;

	/** The brief's haze constants: sprites a second while the haze bends anything, and a sprite's life. */
	constexpr float HazeSpritesPerSecond = 40.f;
	constexpr float HazeLifetimeS = 0.5f;

	/** The halo sits this far behind the nozzle point, out along the exhaust, cm. */
	constexpr float HaloBackOffsetCm = 10.f;

	/** The halo material: its Color has a preview default and it has no BurnerColor. */
	const TCHAR* const HaloMaterialPath = TEXT("/Game/FX/Exhaust/M_SKKBExhaustNozzleHalo.M_SKKBExhaustNozzleHalo");
}

BEGIN_DEFINE_SPEC(FSKKBExhaustFxComponentSpec, "SKKB.Ship.ExhaustFxComponent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** A bare game world, like the glow spec's: no game mode and no player controller. */
	UWorld* World = nullptr;

	/** The temp tuning this test made; AfterEach discards it. */
	FSKKBShipTempTunings TempTunings;
	USKKBShipTuning* Numbers = nullptr;

	/** The engine cube, 100 cm across and centred on its origin; every fixture mesh is a copy of it. */
	UStaticMesh* Cube = nullptr;

	/** The copies this test made: the transient package owns them and the ship's properties keep them alive. */
	TArray<UStaticMesh*> Copies;

	/** The material on slot 0 of the fixture meshes. */
	UMaterialInterface* BaseMaterial = nullptr;

	/** The real scout thruster material: its Color is the nozzle's cruise colour, its BurnerColor the full burner's. */
	UMaterialInterface* ThrusterSource = nullptr;

	/**
	 * ThrusterSource's Color and BurnerColor, read from the instance: this spec tests how the exhaust mixes them, so
	 * the palette itself is pinned only by the asset specs (SKKBScoutAssets.spec.cpp for these two).
	 */
	FLinearColor ThrusterColour = FLinearColor::Black;
	FLinearColor ThrusterBurnerColour = FLinearColor::Black;

	/** The real scout feed ball material, whose Color is #ff4d4d = (1, 0.0742, 0.0742). */
	UMaterialInterface* FeedBallSource = nullptr;

	/** An engine-default-material instance: it exposes no Color, so only Intensity reaches the nozzle. */
	UMaterialInterface* NoColourSource = nullptr;

	/** M_SKKBExhaustNozzleHalo: the halo's own material, and a parent with a Color but no BurnerColor. */
	UMaterialInterface* HaloSource = nullptr;

	/** SM_SKKBExhaustPlume and the beam's and the outer glow's instances, which the exhaust loads itself. */
	UStaticMesh* PlumeMesh = nullptr;
	UMaterialInterface* PlumeSource = nullptr;
	UMaterialInterface* PlumeGlowSource = nullptr;

	/** Makes every copy's and material's name unique in this process. */
	int32 UniqueCount = 0;

	ASKKBShipPawn* Ship = nullptr;
	USKKBExhaustFxComponent* Exhaust = nullptr;

	FName MakeUniqueName(const TCHAR* Tag)
	{
		return FName(*FString::Printf(TEXT("ExhaustFxSpec%d_%s"), ++UniqueCount, Tag));
	}

	/** A copy of the engine cube in the transient package; the engine asset itself never gets a slot. */
	UStaticMesh* CopyCube(const TCHAR* Tag)
	{
		UStaticMesh* Copy = Cube ? DuplicateObject<UStaticMesh>(Cube, GetTransientPackage(), MakeUniqueName(Tag)) : nullptr;
		if (Copy)
		{
			Copies.Add(Copy);
		}
		return Copy;
	}

	/** A cube copy with slot 0 and, when set, the M_Thruster slot carrying Material. */
	UStaticMesh* MakeHull(const TCHAR* Tag, UMaterialInterface* Material)
	{
		UStaticMesh* Hull = CopyCube(Tag);
		if (!Hull)
		{
			return nullptr;
		}
		Hull->GetStaticMaterials().Reset();
		Hull->GetStaticMaterials().Add(FStaticMaterial(BaseMaterial, NAME_None));
		if (Material)
		{
			Hull->GetStaticMaterials().Add(FStaticMaterial(Material, SKKBExhaustComponentSpec::ThrusterSlot));
		}
		return Hull;
	}

	/** The value a user parameter of Type has been given; Fallback when it has none. */
	template <typename T>
	static T Param(const UNiagaraComponent* Component, const FNiagaraTypeDefinition& Type, const FName Name, const T& Fallback)
	{
		const uint8* Data = Component ? Component->GetOverrideParameters().GetParameterData(FNiagaraVariable(Type, Name)) : nullptr;
		return Data ? *reinterpret_cast<const T*>(Data) : Fallback;
	}

	static float FloatParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<float>(Component, FNiagaraTypeDefinition::GetFloatDef(), Name, -1.f);
	}

	static FVector3f VectorParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<FVector3f>(Component, FNiagaraTypeDefinition::GetVec3Def(), Name, FVector3f(-1.f));
	}

	/** The nozzle MID the glow component keeps; looked up every time, since the exhaust never caches it. */
	UMaterialInstanceDynamic* Nozzle() const
	{
		return Ship && Ship->Glow ? Ship->Glow->GetGlowMaterial(SKKBExhaustComponentSpec::ThrusterSlot) : nullptr;
	}

	/** A scalar parameter of Mid, or -1 when there is no MID. */
	static float ScalarOf(UMaterialInstanceDynamic* Mid, const FName Name)
	{
		return Mid ? Mid->K2_GetScalarParameterValue(Name) : -1.f;
	}

	/** A vector parameter of Mid; false when the MID or the parameter is missing. */
	static bool ColourOf(UMaterialInstanceDynamic* Mid, const FName Name, FLinearColor& OutColour)
	{
		return Mid && Mid->GetVectorParameterValue(FHashedMaterialParameterInfo(Name), OutColour);
	}

	/** The halo's dynamic instance: its sprite element's material; null without the halo. */
	UMaterialInstanceDynamic* HaloMid() const
	{
		const UMaterialBillboardComponent* Halo = Exhaust ? Exhaust->GetHalo() : nullptr;
		return Halo && Halo->Elements.Num() > 0 ? Cast<UMaterialInstanceDynamic>(Halo->Elements[0].Material) : nullptr;
	}

	/** Asserts the nozzle MID's and the halo's Color are Expected's red, green and blue within 0.001. */
	void CheckColour(const TCHAR* Where, UMaterialInstanceDynamic* Mid, const FLinearColor& Expected)
	{
		FLinearColor Colour(ForceInit);
		if (TestTrue(*FString::Printf(TEXT("%s: there is a colour"), Where),
			ColourOf(Mid, SKKBExhaustFxParams::Material::Color, Colour)))
		{
			TestTrue(*FString::Printf(TEXT("%s: the colour is %s: %s"), Where, *Expected.ToString(), *Colour.ToString()),
				FMath::IsNearlyEqual(Colour.R, Expected.R, 0.001f) && FMath::IsNearlyEqual(Colour.G, Expected.G, 0.001f)
				&& FMath::IsNearlyEqual(Colour.B, Expected.B, 0.001f));
		}
	}

	/** Asserts the halo is visible with Intensity and the nozzle MID's colour; Where names the case. */
	void CheckHalo(const TCHAR* Where, const float Intensity)
	{
		const UMaterialBillboardComponent* Halo = Exhaust ? Exhaust->GetHalo() : nullptr;
		UMaterialInstanceDynamic* Mid = HaloMid();
		if (!TestNotNull(*FString::Printf(TEXT("%s: the halo"), Where), Halo)
			|| !TestNotNull(*FString::Printf(TEXT("%s: the halo's MID"), Where), Mid))
		{
			return;
		}
		TestTrue(*FString::Printf(TEXT("%s: the halo is visible"), Where), Halo->IsVisible());
		TestEqual(*FString::Printf(TEXT("%s: the halo's intensity"), Where),
			ScalarOf(Mid, SKKBExhaustFxParams::Material::Intensity), Intensity, 1e-4f);
		FLinearColor NozzleColour(ForceInit);
		if (ColourOf(Nozzle(), SKKBExhaustFxParams::Material::Color, NozzleColour))
		{
			CheckColour(*FString::Printf(TEXT("%s: the halo takes the nozzle's colour"), Where), Mid, NozzleColour);
		}
	}

	/** A plume part's dynamic instance: its slot 0's material; null without the part. */
	static UMaterialInstanceDynamic* PartMid(const UStaticMeshComponent* Part)
	{
		return Part ? Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)) : nullptr;
	}

	/** Asserts one plume part is visible with Scale and its MID's Intensity and Burner. */
	void CheckPlumePart(const TCHAR* Where, const UStaticMeshComponent* Part, const FVector& Scale, const float Intensity,
		const float Burner)
	{
		if (!TestNotNull(*FString::Printf(TEXT("%s: the part"), Where), Part))
		{
			return;
		}
		TestTrue(*FString::Printf(TEXT("%s: visible"), Where), Part->IsVisible());
		TestTrue(*FString::Printf(TEXT("%s: the scale is %s: %s"), Where, *Scale.ToString(),
			*Part->GetRelativeScale3D().ToString()), Part->GetRelativeScale3D().Equals(Scale, 1e-4));
		UMaterialInstanceDynamic* Mid = PartMid(Part);
		if (TestNotNull(*FString::Printf(TEXT("%s: the MID"), Where), Mid))
		{
			TestEqual(*FString::Printf(TEXT("%s: Intensity"), Where), ScalarOf(Mid, SKKBExhaustFxParams::Plume::Intensity),
				Intensity, 1e-4f);
			TestEqual(*FString::Printf(TEXT("%s: Burner"), Where), ScalarOf(Mid, SKKBExhaustFxParams::Plume::Burner),
				Burner, 1e-4f);
		}
	}

	/**
	 * Asserts Component's beam and outer glow at one frame's LengthM and Intensity with Burner, at the fixture's width
	 * and glow multiples: the beam is (length, width, width), the glow (length x 0.8, width x 2, same) at x 0.4.
	 */
	void CheckPlume(const TCHAR* Where, const USKKBExhaustFxComponent* Component, const float LengthM,
		const float Intensity, const float Burner)
	{
		if (!Component)
		{
			return;
		}
		constexpr float Width = SKKBExhaustComponentSpec::PlumeWidthM;
		CheckPlumePart(*FString::Printf(TEXT("%s: the beam"), Where), Component->GetPlume(),
			FVector(LengthM, Width, Width), Intensity, Burner);
		const float GlowWidth = Width * SKKBExhaustComponentSpec::PlumeGlowWidthScale;
		CheckPlumePart(*FString::Printf(TEXT("%s: the outer glow"), Where), Component->GetPlumeGlow(),
			FVector(LengthM * SKKBExhaustComponentSpec::PlumeGlowLengthScale, GlowWidth, GlowWidth),
			Intensity * SKKBExhaustComponentSpec::PlumeGlowShare, Burner);
	}

	/** Asserts the beam and the outer glow are built and hidden. */
	void CheckPlumeHidden(const TCHAR* Where)
	{
		const UStaticMeshComponent* Beam = Exhaust ? Exhaust->GetPlume() : nullptr;
		const UStaticMeshComponent* Glow = Exhaust ? Exhaust->GetPlumeGlow() : nullptr;
		if (TestNotNull(*FString::Printf(TEXT("%s: the beam"), Where), Beam))
		{
			TestFalse(*FString::Printf(TEXT("%s: the beam is hidden"), Where), Beam->IsVisible());
		}
		if (TestNotNull(*FString::Printf(TEXT("%s: the outer glow"), Where), Glow))
		{
			TestFalse(*FString::Printf(TEXT("%s: the outer glow is hidden"), Where), Glow->IsVisible());
		}
	}

	/** Exhaust->StepExhaust with one throttle, afterburner and ship velocity, Steps times at FrameS each. */
	void StepExhaust(const int32 Steps, const float Throttle, const bool bAfterburner,
		const FVector& ShipVelocityCmS = FVector::ZeroVector, const float FrameS = 1.f / 60.f)
	{
		if (!Exhaust)
		{
			return;
		}
		FSKKBExhaustInput In;
		In.Throttle = Throttle;
		In.bAfterburner = bAfterburner;
		In.Dt = FrameS;
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			Exhaust->StepExhaust(In, ShipVelocityCmS);
		}
	}

	/**
	 * Asserts the haze's spawn rate, lifetime, travel, sprite size and strength for one frame's StrengthValue, LengthM
	 * and WidthM, with the ship at rest: the base velocity is then only the travel out of the nozzle.
	 */
	void CheckHaze(const TCHAR* Where, const UNiagaraComponent* Haze, const float StrengthValue, const float LengthM,
		const float WidthM)
	{
		if (!Haze)
		{
			return;
		}
		// The haze spawns only while it bends anything; its sprites always live the same time.
		TestEqual(*FString::Printf(TEXT("%s: the haze's spawn rate"), Where),
			FloatParam(Haze, SKKBExhaustFxParams::Haze::SpawnRate),
			StrengthValue > 0.f ? SKKBExhaustComponentSpec::HazeSpritesPerSecond : 0.f);
		TestEqual(*FString::Printf(TEXT("%s: a haze sprite's lifetime"), Where),
			FloatParam(Haze, SKKBExhaustFxParams::Haze::Lifetime), SKKBExhaustComponentSpec::HazeLifetimeS);
		// At rest a sprite travels the haze's length out of the nozzle (the haze's world +X) in its 0.5 s life.
		const FVector3f Travel = FVector3f(Haze->GetForwardVector())
			* (LengthM * 100.f / SKKBExhaustComponentSpec::HazeLifetimeS);
		const FVector3f BaseVelocity = VectorParam(Haze, SKKBExhaustFxParams::Haze::BaseVelocity);
		TestTrue(*FString::Printf(TEXT("%s: the haze's base velocity is %s: %s"), Where, *Travel.ToString(),
			*BaseVelocity.ToString()), BaseVelocity.Equals(Travel, 1e-2f));
		TestEqual(*FString::Printf(TEXT("%s: a haze sprite's size in cm"), Where),
			FloatParam(Haze, SKKBExhaustFxParams::Haze::SpriteSize), WidthM * 100.f, 1e-3f);
		TestEqual(*FString::Printf(TEXT("%s: the haze's strength"), Where),
			FloatParam(Haze, SKKBExhaustFxParams::Haze::Strength), StrengthValue);
	}

	/** Creates a second, unstarted exhaust component with the given systems, halo material and plume assets. */
	USKKBExhaustFxComponent* MakeComponent(UNiagaraSystem* UseHaze, UNiagaraSystem* UseMotes, UMaterialInterface* UseHalo,
		UStaticMesh* UsePlumeMesh, UMaterialInterface* UsePlume, UMaterialInterface* UsePlumeGlow)
	{
		// Named, and distinct from the ship's own ExhaustFx: each missing-asset case carries its own partial asset set,
		// and a component registered on a ship that has begun play is begun at registration.
		USKKBExhaustFxComponent* Component = Ship
			? NewObject<USKKBExhaustFxComponent>(Ship, MakeUniqueName(TEXT("PartialExhaust")))
			: nullptr;
		if (Component)
		{
			Component->SetAssetsForTest(UseHaze, UseMotes, UseHalo, UsePlumeMesh, UsePlume, UsePlumeGlow);
			Component->RegisterComponent();
		}
		return Component;
	}

END_DEFINE_SPEC(FSKKBExhaustFxComponentSpec)

void FSKKBExhaustFxComponentSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		// A delegate-dispatched UFUNCTION is silently dropped without it; the ship dispatches its BeginPlay below.
		if (World)
		{
			World->InitializeActorsForPlay(FURL());
		}
		Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		BaseMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
		ThrusterSource = LoadObject<UMaterialInterface>(nullptr, SKKBExhaustComponentSpec::ThrusterMaterialPath);
		FeedBallSource = LoadObject<UMaterialInterface>(nullptr, SKKBExhaustComponentSpec::FeedBallMaterialPath);
		HaloSource = LoadObject<UMaterialInterface>(nullptr, SKKBExhaustComponentSpec::HaloMaterialPath);
		PlumeMesh = LoadObject<UStaticMesh>(nullptr, SKKBExhaustFxParams::Paths::PlumeMesh);
		PlumeSource = LoadObject<UMaterialInterface>(nullptr, SKKBExhaustFxParams::Paths::PlumeMaterial);
		PlumeGlowSource = LoadObject<UMaterialInterface>(nullptr, SKKBExhaustFxParams::Paths::PlumeGlowMaterial);
		if (!TestNotNull(TEXT("test world"), World) || !TestNotNull(TEXT("the engine cube"), Cube)
			|| !TestNotNull(TEXT("the engine's default material"), BaseMaterial)
			|| !TestNotNull(TEXT("MI_SKKBScoutThruster"), ThrusterSource)
			|| !TestNotNull(TEXT("MI_SKKBScoutFeedBall"), FeedBallSource)
			|| !TestNotNull(TEXT("M_SKKBExhaustNozzleHalo"), HaloSource)
			|| !TestNotNull(TEXT("SM_SKKBExhaustPlume"), PlumeMesh)
			|| !TestNotNull(TEXT("MI_SKKBExhaustPlume"), PlumeSource)
			|| !TestNotNull(TEXT("MI_SKKBExhaustPlumeGlow"), PlumeGlowSource))
		{
			return;
		}
		if (!TestTrue(TEXT("MI_SKKBScoutThruster has a Color"), ThrusterSource->GetVectorParameterValue(
				FHashedMaterialParameterInfo(SKKBExhaustFxParams::Material::Color), ThrusterColour))
			|| !TestTrue(TEXT("MI_SKKBScoutThruster has a BurnerColor"), ThrusterSource->GetVectorParameterValue(
				FHashedMaterialParameterInfo(SKKBExhaustFxParams::Material::BurnerColor), ThrusterBurnerColour)))
		{
			return;
		}
		// The mixing cases below mean something only while the two colours differ.
		TestFalse(TEXT("the thruster's Color and BurnerColor differ"),
			ThrusterColour.Equals(ThrusterBurnerColour, 0.01f));

		UMaterialInstanceConstant* NoColour = NewObject<UMaterialInstanceConstant>(GetTransientPackage(),
			MakeUniqueName(TEXT("NoColourSource")));
		if (TestNotNull(TEXT("a material without Color"), NoColour))
		{
			NoColour->Parent = BaseMaterial;
		}
		NoColourSource = NoColour;

		Numbers = TempTunings.Make(TEXT("ExhaustFxComponent"));
		if (!TestNotNull(TEXT("the temp tuning"), Numbers))
		{
			return;
		}
		Numbers->ExhaustRiseS = SKKBExhaustComponentSpec::RiseS;
		Numbers->ExhaustFallS = SKKBExhaustComponentSpec::FallS;
		Numbers->ExhaustPlumeFallS = SKKBExhaustComponentSpec::PlumeFallS;
		Numbers->ExhaustNozzleIdleIntensity = SKKBExhaustComponentSpec::NozzleIdleIntensity;
		Numbers->ExhaustNozzleRiseS = SKKBExhaustComponentSpec::NozzleRiseS;
		Numbers->ExhaustNozzleFallS = SKKBExhaustComponentSpec::NozzleFallS;
		Numbers->GlowThrusterIntensity = SKKBExhaustComponentSpec::ThrustIntensity;
		Numbers->ExhaustNozzleBurnerIntensity = SKKBExhaustComponentSpec::BurnerIntensity;
		Numbers->ExhaustHaloShare = SKKBExhaustComponentSpec::HaloShare;
		Numbers->ExhaustHaloSizeM = SKKBExhaustComponentSpec::HaloSizeM;
		Numbers->ExhaustHazeStrength = SKKBExhaustComponentSpec::HazeStrength;
		Numbers->ExhaustHazeBurnerStrength = SKKBExhaustComponentSpec::HazeBurnerStrength;
		Numbers->ExhaustHazeLengthM = SKKBExhaustComponentSpec::HazeLengthM;
		Numbers->ExhaustHazeBurnerLengthM = SKKBExhaustComponentSpec::HazeBurnerLengthM;
		Numbers->ExhaustHazeWidthM = SKKBExhaustComponentSpec::HazeWidthM;
		Numbers->ExhaustHazeBurnerWidthM = SKKBExhaustComponentSpec::HazeBurnerWidthM;
		Numbers->ExhaustMotesPerSecond = SKKBExhaustComponentSpec::MotesPerSecond;
		Numbers->ExhaustMotesBurnerPerSecond = SKKBExhaustComponentSpec::MotesBurnerPerSecond;
		Numbers->ExhaustMoteLifetimeS = SKKBExhaustComponentSpec::MoteLifetimeS;
		Numbers->ExhaustMoteEjectSpeedMs = SKKBExhaustComponentSpec::MoteEjectSpeedMs;
		Numbers->ExhaustMoteSpreadMs = SKKBExhaustComponentSpec::MoteSpreadMs;
		Numbers->ExhaustMoteSizeM = SKKBExhaustComponentSpec::MoteSizeM;
		Numbers->ExhaustMoteInheritShare = SKKBExhaustComponentSpec::MoteInheritShare;
		Numbers->ExhaustPlumeLengthM = SKKBExhaustComponentSpec::PlumeLengthM;
		Numbers->ExhaustPlumeBurnerLengthM = SKKBExhaustComponentSpec::PlumeBurnerLengthM;
		Numbers->ExhaustPlumeIntensity = SKKBExhaustComponentSpec::PlumeIntensity;
		Numbers->ExhaustPlumeBurnerIntensity = SKKBExhaustComponentSpec::PlumeBurnerIntensity;
		Numbers->ExhaustPlumeWidthM = SKKBExhaustComponentSpec::PlumeWidthM;
		Numbers->ExhaustPlumeGlowShare = SKKBExhaustComponentSpec::PlumeGlowShare;
		Numbers->ExhaustPlumeGlowWidthScale = SKKBExhaustComponentSpec::PlumeGlowWidthScale;
		Numbers->ExhaustPlumeGlowLengthScale = SKKBExhaustComponentSpec::PlumeGlowLengthScale;

		Ship = World->SpawnActor<ASKKBShipPawn>();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		SetShipTuning(Ship, Numbers);
		Ship->ShipModelMesh = MakeHull(TEXT("Hull"), ThrusterSource);
		// ApplyShipTuning writes the glow's dynamic instances from the mesh slots; the exhaust then sets the nozzle.
		Ship->ApplyShipTuning();
		// The ship's own exhaust is the component under test, not a second one: starting the ship starts it and adds the
		// tick prerequisites. (A component created on a ship that has begun play would be begun at registration.)
		Exhaust = Ship->GetExhaustFx();
		if (!TestNotNull(TEXT("the ship's exhaust component"), Exhaust))
		{
			return;
		}
		// BeginPlay applies the tuning's glow and then the exhaust's rest frame, so the thruster instance is at the idle
		// glow: that is the state these cases start from.
		Ship->DispatchBeginPlay();
		if (!TestNotNull(TEXT("the thruster's MID"), Nozzle()))
		{
			return;
		}
	});

	AfterEach([this]()
	{
		TempTunings.DiscardAll();
		Copies.Reset();
		Numbers = nullptr;
		Ship = nullptr;
		Exhaust = nullptr;
		BaseMaterial = nullptr;
		ThrusterSource = nullptr;
		FeedBallSource = nullptr;
		NoColourSource = nullptr;
		HaloSource = nullptr;
		PlumeMesh = nullptr;
		PlumeSource = nullptr;
		PlumeGlowSource = nullptr;
		Cube = nullptr;
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("builds the parts on the nozzle, pointing out of it", [this]()
	{
		if (!Ship || !Exhaust)
		{
			return;
		}
		USceneComponent* NozzlePoint = Ship->GetAttachPoint(ESKKBAttachPoint::ExhaustNozzle);
		UNiagaraComponent* Haze = Exhaust->GetHaze();
		UNiagaraComponent* Motes = Exhaust->GetMotes();
		if (!TestNotNull(TEXT("the ExhaustNozzle point"), NozzlePoint) || !TestNotNull(TEXT("haze"), Haze)
			|| !TestNotNull(TEXT("motes"), Motes))
		{
			return;
		}
		TestTrue(TEXT("the haze hangs on the nozzle"), Haze->GetAttachParent() == NozzlePoint);
		TestTrue(TEXT("the motes hang on the nozzle"), Motes->GetAttachParent() == NozzlePoint);

		// The halo hangs on the nozzle too, a little behind its face: out along the exhaust, the ship's -X.
		UMaterialBillboardComponent* Halo = Exhaust->GetHalo();
		if (TestNotNull(TEXT("halo"), Halo))
		{
			TestTrue(TEXT("the halo hangs on the nozzle"), Halo->GetAttachParent() == NozzlePoint);
			const FVector Expected = NozzlePoint->GetComponentLocation()
				- Ship->GetActorForwardVector() * SKKBExhaustComponentSpec::HaloBackOffsetCm;
			TestTrue(*FString::Printf(TEXT("the halo is 10 cm behind the nozzle: %s vs %s"),
				*Halo->GetComponentLocation().ToString(), *Expected.ToString()),
				Halo->GetComponentLocation().Equals(Expected, 1e-3));
		}

		// The attach point faces forward like every point; the exhaust parts turn 180 degrees, so their +X is the
		// ship's -X: out of the nozzle.
		const FVector Back = -Ship->GetActorForwardVector();
		TestTrue(*FString::Printf(TEXT("the haze's +X is the ship's -X: %s vs %s"), *Haze->GetForwardVector().ToString(),
			*Back.ToString()), Haze->GetForwardVector().Equals(Back, 1e-4));
		TestTrue(*FString::Printf(TEXT("the motes' +X is the ship's -X: %s vs %s"), *Motes->GetForwardVector().ToString(),
			*Back.ToString()), Motes->GetForwardVector().Equals(Back, 1e-4));

		// The plume's beam and outer glow start at the nozzle point, turned 180 degrees: the mesh's +X, its length,
		// runs out of the nozzle.
		const TPair<const TCHAR*, UStaticMeshComponent*> PlumeParts[] = {
			{ TEXT("the beam"), Exhaust->GetPlume() }, { TEXT("the outer glow"), Exhaust->GetPlumeGlow() } };
		for (const TPair<const TCHAR*, UStaticMeshComponent*>& Part : PlumeParts)
		{
			if (!TestNotNull(Part.Key, Part.Value))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("%s hangs on the nozzle"), Part.Key), Part.Value->GetAttachParent() == NozzlePoint);
			TestTrue(*FString::Printf(TEXT("%s's relative yaw is 180: %s"), Part.Key,
				*Part.Value->GetRelativeRotation().ToString()),
				Part.Value->GetRelativeRotation().Equals(FRotator(0.0, 180.0, 0.0), 1e-3));
			TestTrue(*FString::Printf(TEXT("%s starts at the nozzle point"), Part.Key),
				Part.Value->GetComponentLocation().Equals(NozzlePoint->GetComponentLocation(), 1e-3));
			TestTrue(*FString::Printf(TEXT("%s's +X is the ship's -X: %s"), Part.Key,
				*Part.Value->GetForwardVector().ToString()), Part.Value->GetForwardVector().Equals(Back, 1e-4));
		}
	});

	It("builds visual-only parts with the component's names", [this]()
	{
		if (!Exhaust)
		{
			return;
		}
		UNiagaraComponent* Haze = Exhaust->GetHaze();
		UNiagaraComponent* Motes = Exhaust->GetMotes();
		if (!Ship || !TestNotNull(TEXT("haze"), Haze) || !TestNotNull(TEXT("motes"), Motes))
		{
			return;
		}

		// The parts are named after the component that made them, so two exhaust components on one ship never collide.
		const FString Prefix = Exhaust->GetName();
		TestEqualSensitive(TEXT("the haze's name"), Haze->GetName(), Prefix + TEXT("Haze"));
		TestEqualSensitive(TEXT("the motes' name"), Motes->GetName(), Prefix + TEXT("Motes"));
		UMaterialBillboardComponent* Halo = Exhaust->GetHalo();
		if (TestNotNull(TEXT("halo"), Halo))
		{
			TestEqualSensitive(TEXT("the halo's name"), Halo->GetName(), Prefix + TEXT("Halo"));
		}

		// Five layers: the nozzle's glow lives on the hull, so the component builds the halo, the haze, the motes and
		// the plume's two meshes, its beam and its outer glow.
		TArray<FString> PartNames;
		TInlineComponentArray<UActorComponent*> OwnerComponents(Ship);
		for (const UActorComponent* Component : OwnerComponents)
		{
			if (Component && Component != Exhaust && Component->GetName().StartsWith(Prefix, ESearchCase::CaseSensitive))
			{
				PartNames.Add(Component->GetName());
			}
		}
		PartNames.Sort();
		TestEqualSensitive(TEXT("the exhaust's parts"), FString::Join(PartNames, TEXT(", ")),
			Prefix + TEXT("Halo, ") + Prefix + TEXT("Haze, ") + Prefix + TEXT("Motes, ") + Prefix + TEXT("Plume, ")
			+ Prefix + TEXT("PlumeGlow"));

		// The plume's two meshes are primitives too, and visual only: no collision, no overlaps, no shadow, no decals
		// and no navigation. Each draws SM_SKKBExhaustPlume with a dynamic instance of its own material instance.
		struct FPlumePartCase
		{
			const TCHAR* Label;
			UStaticMeshComponent* Part;
			const TCHAR* Suffix;
			UMaterialInterface* Source;
		};
		const FPlumePartCase PlumeParts[] = {
			{ TEXT("the beam"), Exhaust->GetPlume(), TEXT("Plume"), PlumeSource },
			{ TEXT("the outer glow"), Exhaust->GetPlumeGlow(), TEXT("PlumeGlow"), PlumeGlowSource } };
		for (const FPlumePartCase& Entry : PlumeParts)
		{
			if (!TestNotNull(Entry.Label, Entry.Part))
			{
				continue;
			}
			TestEqualSensitive(*FString::Printf(TEXT("%s's name"), Entry.Label), Entry.Part->GetName(), Prefix + Entry.Suffix);
			TestTrue(*FString::Printf(TEXT("%s has no collision"), Entry.Label),
				Entry.Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			TestFalse(*FString::Printf(TEXT("%s makes no overlap events"), Entry.Label), Entry.Part->GetGenerateOverlapEvents());
			TestFalse(*FString::Printf(TEXT("%s casts no shadow"), Entry.Label), Entry.Part->CastShadow);
			TestFalse(*FString::Printf(TEXT("%s takes no decals"), Entry.Label), Entry.Part->bReceivesDecals);
			TestFalse(*FString::Printf(TEXT("%s affects no navigation"), Entry.Label), Entry.Part->CanEverAffectNavigation());
			TestTrue(*FString::Printf(TEXT("%s draws SM_SKKBExhaustPlume"), Entry.Label),
				Entry.Part->GetStaticMesh() == PlumeMesh);
			UMaterialInstanceDynamic* Mid = PartMid(Entry.Part);
			if (TestNotNull(*FString::Printf(TEXT("%s's material is a dynamic instance"), Entry.Label), Mid))
			{
				TestTrue(*FString::Printf(TEXT("%s's MID is of its own instance"), Entry.Label), Mid->Parent == Entry.Source);
			}
		}

		// Both parts are Niagara systems: visual only by nature. Niagara schedules from the attach parent, before the
		// exhaust's post-physics write, so each runs last to read this frame's numbers.
		TestTrue(TEXT("the haze ticks after its parent, last"), Haze->GetTickBehavior() == ENiagaraTickBehavior::ForceTickLast);
		TestTrue(TEXT("the motes tick after their parent, last"), Motes->GetTickBehavior() == ENiagaraTickBehavior::ForceTickLast);

		// The halo is a primitive, so visual only is set on it: no collision, no overlaps, no shadow, no decals and no
		// navigation. It is one world-size sprite, ExhaustHaloSizeM across (the element's sizes are half sizes), drawn
		// with a dynamic instance of the halo material.
		if (!Halo)
		{
			return;
		}
		TestTrue(TEXT("the halo has no collision"), Halo->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		TestFalse(TEXT("the halo makes no overlap events"), Halo->GetGenerateOverlapEvents());
		TestFalse(TEXT("the halo casts no shadow"), Halo->CastShadow);
		TestFalse(TEXT("the halo takes no decals"), Halo->bReceivesDecals);
		TestFalse(TEXT("the halo affects no navigation"), Halo->CanEverAffectNavigation());
		if (TestEqual(TEXT("the halo has one sprite"), Halo->Elements.Num(), 1))
		{
			const FMaterialSpriteElement& Element = Halo->Elements[0];
			TestFalse(TEXT("its size is a world size"), static_cast<bool>(Element.bSizeIsInScreenSpace));
			TestEqual(TEXT("its half width is 0.9 m / 2"), Element.BaseSizeX, 45.f, 1e-4f);
			TestEqual(TEXT("its half height is 0.9 m / 2"), Element.BaseSizeY, 45.f, 1e-4f);
			UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Element.Material);
			if (TestNotNull(TEXT("its material is a dynamic instance"), Mid))
			{
				TestTrue(TEXT("of M_SKKBExhaustNozzleHalo"), Mid->Parent == HaloSource);
			}
		}
	});

	It("resizes the halo on a live edit", [this]()
	{
		if (!Exhaust || !Numbers)
		{
			return;
		}
		Numbers->ExhaustHaloSizeM = 1.5f;
		StepExhaust(1, 0.f, false);
		const UMaterialBillboardComponent* Halo = Exhaust->GetHalo();
		if (TestNotNull(TEXT("halo"), Halo) && TestEqual(TEXT("one sprite"), Halo->Elements.Num(), 1))
		{
			TestEqual(TEXT("the half width is 1.5 m / 2"), Halo->Elements[0].BaseSizeX, 75.f, 1e-4f);
			TestEqual(TEXT("the half height is 1.5 m / 2"), Halo->Elements[0].BaseSizeY, 75.f, 1e-4f);
		}
	});

	It("starts at idle", [this]()
	{
		if (!Exhaust)
		{
			return;
		}
		UNiagaraComponent* Haze = Exhaust->GetHaze();
		UNiagaraComponent* Motes = Exhaust->GetMotes();
		if (!TestNotNull(TEXT("haze"), Haze) || !TestNotNull(TEXT("motes"), Motes))
		{
			return;
		}
		CheckHaze(TEXT("at rest"), Haze, 0.f, 0.f, 0.f);
		TestEqual(TEXT("no motes spawn"), FloatParam(Motes, SKKBExhaustFxParams::Motes::SpawnRate), 0.f);
		UMaterialInstanceDynamic* NozzleMid = Nozzle();
		if (TestNotNull(TEXT("the thruster's MID"), NozzleMid))
		{
			TestEqual(TEXT("the nozzle glows at idle"), ScalarOf(NozzleMid, SKKBExhaustFxParams::Material::Intensity),
				SKKBExhaustComponentSpec::NozzleIdleIntensity);
			CheckColour(TEXT("the nozzle at rest"), NozzleMid, ThrusterColour);
		}
		// The halo shines at rest too: idle x share, in the parent's Color.
		CheckHalo(TEXT("at rest"), SKKBExhaustComponentSpec::NozzleIdleIntensity * SKKBExhaustComponentSpec::HaloShare);
		CheckColour(TEXT("the halo at rest"), HaloMid(), ThrusterColour);
		// The plume follows the fast levels: at rest it is 0 and hidden, unlike the nozzle's idle glow.
		CheckPlumeHidden(TEXT("at rest"));
	});

	It("applies full thrust", [this]()
	{
		if (!Exhaust)
		{
			return;
		}
		StepExhaust(60, 1.f, false);

		UNiagaraComponent* Haze = Exhaust->GetHaze();
		UNiagaraComponent* Motes = Exhaust->GetMotes();
		if (!TestNotNull(TEXT("haze"), Haze) || !TestNotNull(TEXT("motes"), Motes))
		{
			return;
		}
		CheckHaze(TEXT("full thrust"), Haze, SKKBExhaustComponentSpec::HazeStrength, SKKBExhaustComponentSpec::HazeLengthM,
			SKKBExhaustComponentSpec::HazeWidthM);
		TestEqual(TEXT("the motes' spawn rate"), FloatParam(Motes, SKKBExhaustFxParams::Motes::SpawnRate),
			SKKBExhaustComponentSpec::MotesPerSecond);
		TestEqual(TEXT("a mote's lifetime"), FloatParam(Motes, SKKBExhaustFxParams::Motes::Lifetime),
			SKKBExhaustComponentSpec::MoteLifetimeS);
		TestEqual(TEXT("the motes' spread in cm"), FloatParam(Motes, SKKBExhaustFxParams::Motes::Spread),
			SKKBExhaustComponentSpec::MoteSpreadMs * 100.f);
		TestEqual(TEXT("a sprite's size in cm"), FloatParam(Motes, SKKBExhaustFxParams::Motes::SpriteSize),
			SKKBExhaustComponentSpec::MoteSizeM * 100.f);

		UMaterialInstanceDynamic* NozzleMid = Nozzle();
		if (!TestNotNull(TEXT("the thruster's MID"), NozzleMid))
		{
			return;
		}
		TestEqual(TEXT("the nozzle's intensity"), ScalarOf(NozzleMid, SKKBExhaustFxParams::Material::Intensity),
			SKKBExhaustComponentSpec::ThrustIntensity, 1e-4f);
		// No burner: the parent's Color.
		CheckColour(TEXT("full thrust"), NozzleMid, ThrusterColour);
		CheckHalo(TEXT("full thrust"), SKKBExhaustComponentSpec::ThrustIntensity * SKKBExhaustComponentSpec::HaloShare);
		// The beam is 2.5 m long and 0.5 m across at 1.2; the glow 2 m long and 1 m across at 1.2 x 0.4; no burner.
		CheckPlume(TEXT("full thrust"), Exhaust, SKKBExhaustComponentSpec::PlumeLengthM,
			SKKBExhaustComponentSpec::PlumeIntensity, 0.f);
	});

	It("applies the burner", [this]()
	{
		if (!Exhaust)
		{
			return;
		}
		StepExhaust(60, 1.f, true);

		UNiagaraComponent* Haze = Exhaust->GetHaze();
		UNiagaraComponent* Motes = Exhaust->GetMotes();
		if (!TestNotNull(TEXT("haze"), Haze) || !TestNotNull(TEXT("motes"), Motes))
		{
			return;
		}
		CheckHaze(TEXT("full burner"), Haze, SKKBExhaustComponentSpec::HazeBurnerStrength,
			SKKBExhaustComponentSpec::HazeBurnerLengthM, SKKBExhaustComponentSpec::HazeBurnerWidthM);
		TestEqual(TEXT("the motes' spawn rate"), FloatParam(Motes, SKKBExhaustFxParams::Motes::SpawnRate),
			SKKBExhaustComponentSpec::MotesBurnerPerSecond);

		UMaterialInstanceDynamic* NozzleMid = Nozzle();
		if (!TestNotNull(TEXT("the thruster's MID"), NozzleMid))
		{
			return;
		}
		TestEqual(TEXT("the nozzle's intensity"), ScalarOf(NozzleMid, SKKBExhaustFxParams::Material::Intensity),
			SKKBExhaustComponentSpec::BurnerIntensity, 1e-4f);
		// Full burner: the parent's BurnerColor; the halo takes it with burner x share = 7 x 0.25.
		CheckColour(TEXT("full burner"), NozzleMid, ThrusterBurnerColour);
		CheckHalo(TEXT("full burner"), SKKBExhaustComponentSpec::BurnerIntensity * SKKBExhaustComponentSpec::HaloShare);
		CheckColour(TEXT("the halo at full burner"), HaloMid(), ThrusterBurnerColour);
		// The beam is 5.5 m long at 3.5; the glow 4.4 m long at 1.4; both with Burner 1.
		CheckPlume(TEXT("full burner"), Exhaust, SKKBExhaustComponentSpec::PlumeBurnerLengthM,
			SKKBExhaustComponentSpec::PlumeBurnerIntensity, 1.f);
	});

	It("sizes the plume's outer glow by its multiples", [this]()
	{
		if (!Exhaust || !Numbers)
		{
			return;
		}
		// A live edit of the glow's three numbers; the beam keeps its own.
		Numbers->ExhaustPlumeGlowLengthScale = 0.5f;
		Numbers->ExhaustPlumeGlowWidthScale = 3.f;
		Numbers->ExhaustPlumeGlowShare = 0.25f;
		StepExhaust(60, 1.f, false);
		CheckPlumePart(TEXT("the beam"), Exhaust->GetPlume(), FVector(2.5, 0.5, 0.5),
			SKKBExhaustComponentSpec::PlumeIntensity, 0.f);
		// 2.5 m x 0.5 long, 0.5 m x 3 across, at 1.2 x 0.25.
		CheckPlumePart(TEXT("the outer glow"), Exhaust->GetPlumeGlow(), FVector(1.25, 1.5, 1.5), 0.3f, 0.f);
	});

	It("shifts the colour with the nozzle's burner level", [this]()
	{
		if (!Exhaust)
		{
			return;
		}
		// 6 frames of the nozzle's 0.15 s rise: its burner level is 0.6667, the motes' already 1.
		StepExhaust(6, 1.f, true);
		TestEqual(TEXT("the motes' burner is full"), Exhaust->GetBurnerLevel(), 1.f);
		const FLinearColor Expected = FMath::Lerp(ThrusterColour, ThrusterBurnerColour, 0.6666667f);
		CheckColour(TEXT("two thirds of the way to the burner colour"), Nozzle(), Expected);
		CheckHalo(TEXT("mid-rise"), 5.4f * SKKBExhaustComponentSpec::HaloShare);
	});

	It("keeps the nozzle colour from drifting", [this]()
	{
		if (!Exhaust)
		{
			return;
		}
		StepExhaust(60, 1.f, true);
		UMaterialInstanceDynamic* NozzleMid = Nozzle();
		if (!TestNotNull(TEXT("the thruster's MID"), NozzleMid))
		{
			return;
		}
		CheckColour(TEXT("full burner"), NozzleMid, ThrusterBurnerColour);

		// The same burner frame again reads the parent's colours, never the MID's own: the colour cannot creep.
		StepExhaust(3, 1.f, true);
		CheckColour(TEXT("three more burner frames"), NozzleMid, ThrusterBurnerColour);
		Exhaust->ReapplyFrame();
		CheckColour(TEXT("the frame re-applied"), NozzleMid, ThrusterBurnerColour);

		// 12 frames: the motes' burner is out after its 0.2 s, the nozzle's is at 1 - 0.2 / 0.5 = 0.6.
		StepExhaust(12, 1.f, false);
		TestEqual(TEXT("the motes' burner is out"), Exhaust->GetBurnerLevel(), 0.f);
		CheckColour(TEXT("the nozzle cooling"), NozzleMid, FMath::Lerp(ThrusterColour, ThrusterBurnerColour, 0.6f));

		// 18 more frames are the nozzle's whole 0.5 s fall: its burner level is 0 and the colour is the parent's Color.
		StepExhaust(18, 1.f, false);
		CheckColour(TEXT("the parent's Color again"), NozzleMid, ThrusterColour);
	});

	It("keeps the Color of a parent without BurnerColor", [this]()
	{
		if (!Ship || !Exhaust || !HaloSource)
		{
			return;
		}
		// The halo material has a Color (its cyan preview default) and no BurnerColor: a stand-in for any nozzle
		// material that sets no burner colour.
		FLinearColor ParentColour(ForceInit);
		FLinearColor Unused(ForceInit);
		if (!TestTrue(TEXT("the parent has a Color"), HaloSource->GetVectorParameterValue(
				FHashedMaterialParameterInfo(SKKBExhaustFxParams::Material::Color), ParentColour))
			|| !TestFalse(TEXT("the parent has no BurnerColor"), HaloSource->GetVectorParameterValue(
				FHashedMaterialParameterInfo(SKKBExhaustFxParams::Material::BurnerColor), Unused)))
		{
			return;
		}
		Ship->ShipModelMesh = MakeHull(TEXT("NoBurnerColourHull"), HaloSource);
		Ship->ApplyShipTuning();
		StepExhaust(60, 1.f, true);
		CheckColour(TEXT("full burner"), Nozzle(), ParentColour);
	});

	It("writes intensity only when the parent has no Color", [this]()
	{
		if (!Ship || !Exhaust || !NoColourSource)
		{
			return;
		}
		Ship->ShipModelMesh = MakeHull(TEXT("NoColourHull"), NoColourSource);
		Ship->ApplyShipTuning();
		UMaterialInstanceDynamic* NozzleMid = Nozzle();
		if (!TestNotNull(TEXT("the rebuilt MID"), NozzleMid))
		{
			return;
		}
		const UMaterialInterface* Parent = NozzleMid->Parent.Get();
		if (TestNotNull(TEXT("the MID's parent"), Parent))
		{
			FLinearColor ParentColour(ForceInit);
			TestFalse(TEXT("the parent has no Color"), Parent->GetVectorParameterValue(
				FHashedMaterialParameterInfo(SKKBExhaustFxParams::Material::Color), ParentColour));
		}
		StepExhaust(60, 1.f, true);
		TestEqual(TEXT("the intensity is written"), ScalarOf(NozzleMid, SKKBExhaustFxParams::Material::Intensity),
			SKKBExhaustComponentSpec::BurnerIntensity, 1e-4f);
		// The halo still follows the nozzle's brightness.
		CheckHalo(TEXT("a parent without Color"),
			SKKBExhaustComponentSpec::BurnerIntensity * SKKBExhaustComponentSpec::HaloShare);
		// A MID stores a vector override even when its parent has no such parameter, so an unconditional write would
		// hide here; the MID must have no Color of its own.
		FLinearColor Colour(ForceInit);
		TestFalse(TEXT("the MID got no Color override"),
			ColourOf(NozzleMid, SKKBExhaustFxParams::Material::Color, Colour));
	});

	It("stops the motes and the haze after the fall, fades the plume after them, then cools the nozzle", [this]()
	{
		if (!Exhaust)
		{
			return;
		}
		StepExhaust(60, 1.f, false);
		UNiagaraComponent* Haze = Exhaust->GetHaze();
		UNiagaraComponent* Motes = Exhaust->GetMotes();
		if (!TestNotNull(TEXT("haze"), Haze) || !TestNotNull(TEXT("motes"), Motes))
		{
			return;
		}
		TestEqual(TEXT("haze sprites spawn with thrust"), FloatParam(Haze, SKKBExhaustFxParams::Haze::SpawnRate),
			SKKBExhaustComponentSpec::HazeSpritesPerSecond);

		// 12 frames at 1/60 s are the whole 0.2 s fall: the fast levels land on exactly 0 and the layers stop spawning.
		StepExhaust(12, 0.f, false);
		CheckHaze(TEXT("after the fall"), Haze, 0.f, 0.f, 0.f);
		TestEqual(TEXT("no motes spawn"), FloatParam(Motes, SKKBExhaustFxParams::Motes::SpawnRate), 0.f);
		// The plume fades on its own 0.4 s: half way down it is 2.5 x 0.5 m long at 1.2 x 0.5, with no burner.
		TestEqual(TEXT("the plume's thrust level is half way down"), Exhaust->GetPlumeThrustLevel(), 0.5f, 1e-4f);
		CheckPlume(TEXT("half way through the plume's fall"), Exhaust, 0.5f * SKKBExhaustComponentSpec::PlumeLengthM,
			0.5f * SKKBExhaustComponentSpec::PlumeIntensity, 0.f);
		// The nozzle cools on its own 0.5 s: its level is 0.6, so 0.6 + 0.6 x (3 - 0.6).
		TestEqual(TEXT("the nozzle still glows above idle"), ScalarOf(Nozzle(), SKKBExhaustFxParams::Material::Intensity),
			2.04f, 1e-3f);

		// 24 frames are the plume's 0.4 s: the 23rd still shows it, the 24th hides it.
		StepExhaust(11, 0.f, false);
		TestTrue(*FString::Printf(TEXT("23 frames: the plume still fades: %.6f"), Exhaust->GetPlumeThrustLevel()),
			Exhaust->GetPlumeThrustLevel() > 0.f);
		if (const UStaticMeshComponent* Beam = Exhaust->GetPlume())
		{
			TestTrue(TEXT("23 frames: the beam is shown"), Beam->IsVisible());
		}
		StepExhaust(1, 0.f, false);
		TestEqual(TEXT("24 frames: the plume's thrust level is 0"), Exhaust->GetPlumeThrustLevel(), 0.f);
		CheckPlumeHidden(TEXT("after the plume's fall"));

		// 6 more frames end the nozzle's 0.5 s fall: it is back at idle, and so is the halo.
		StepExhaust(6, 0.f, false);
		TestEqual(TEXT("the nozzle is at idle"), ScalarOf(Nozzle(), SKKBExhaustFxParams::Material::Intensity),
			SKKBExhaustComponentSpec::NozzleIdleIntensity);
		CheckHalo(TEXT("at idle"), SKKBExhaustComponentSpec::NozzleIdleIntensity * SKKBExhaustComponentSpec::HaloShare);
	});

	It("fades the plume's Burner with its own burner level", [this]()
	{
		if (!Exhaust)
		{
			return;
		}
		StepExhaust(60, 1.f, true);
		TestEqual(TEXT("the plume's burner level is lit"), Exhaust->GetPlumeBurnerLevel(), 1.f);

		// The afterburner goes out at full throttle. 12 frames are the 0.2 s fall: the motes' burner level is out,
		// the plume's is 1 - 0.2 / 0.4, so the beam is Lerp(2.5, 5.5, 0.5) m long at Lerp(1.2, 3.5, 0.5) with Burner
		// 0.5, not the motes' 0.
		StepExhaust(12, 1.f, false);
		TestEqual(TEXT("the motes' burner level is 0"), Exhaust->GetBurnerLevel(), 0.f);
		TestEqual(TEXT("the plume keeps full thrust"), Exhaust->GetPlumeThrustLevel(), 1.f);
		TestEqual(TEXT("the plume's burner level is half way down"), Exhaust->GetPlumeBurnerLevel(), 0.5f, 1e-4f);
		CheckPlume(TEXT("half way through the plume's burner fall"), Exhaust, 4.f, 2.35f, 0.5f);

		// 12 more frames end the plume's 0.4 s: it is at full thrust, Burner 0.
		StepExhaust(12, 1.f, false);
		TestEqual(TEXT("the plume's burner level is 0"), Exhaust->GetPlumeBurnerLevel(), 0.f);
		CheckPlume(TEXT("after the plume's burner fall"), Exhaust, SKKBExhaustComponentSpec::PlumeLengthM,
			SKKBExhaustComponentSpec::PlumeIntensity, 0.f);
	});

	It("ResetExhaust in mid-fade hides the plume at once", [this]()
	{
		if (!Exhaust)
		{
			return;
		}
		StepExhaust(60, 1.f, true);
		// 12 frames after the release: the motes and the haze are out, the plume is half way through its fall.
		StepExhaust(12, 0.f, false);
		TestEqual(TEXT("mid-fade: the motes' thrust level is 0"), Exhaust->GetThrustLevel(), 0.f);
		TestTrue(TEXT("mid-fade: the plume's thrust level is above 0"), Exhaust->GetPlumeThrustLevel() > 0.f);
		TestTrue(TEXT("mid-fade: the plume's burner level is above 0"), Exhaust->GetPlumeBurnerLevel() > 0.f);
		if (const UStaticMeshComponent* Beam = Exhaust->GetPlume())
		{
			TestTrue(TEXT("mid-fade: the beam is shown"), Beam->IsVisible());
		}

		Exhaust->ResetExhaust();
		CheckPlumeHidden(TEXT("after the reset"));
		TestEqual(TEXT("after the reset: the plume's thrust level"), Exhaust->GetPlumeThrustLevel(), 0.f);
		TestEqual(TEXT("after the reset: the plume's burner level"), Exhaust->GetPlumeBurnerLevel(), 0.f);

		StepExhaust(1, 0.f, false);
		CheckPlumeHidden(TEXT("the step after the reset"));
	});

	It("beats ApplyGlow", [this]()
	{
		if (!Ship || !Exhaust || !Ship->Glow)
		{
			return;
		}
		StepExhaust(60, 1.f, true);
		Ship->Glow->ApplyGlow();
		TestEqual(TEXT("ApplyGlow wrote the tuning's intensity"), ScalarOf(Nozzle(), SKKBExhaustFxParams::Material::Intensity),
			SKKBExhaustComponentSpec::ThrustIntensity);

		StepExhaust(1, 1.f, true);
		TestEqual(TEXT("the next exhaust frame overwrote it"), ScalarOf(Nozzle(), SKKBExhaustFxParams::Material::Intensity),
			SKKBExhaustComponentSpec::BurnerIntensity, 1e-4f);
	});

	It("follows a rebuilt glow instance", [this]()
	{
		if (!Ship || !Exhaust || !FeedBallSource)
		{
			return;
		}
		StepExhaust(60, 1.f, true);
		UMaterialInstanceDynamic* OldMid = Nozzle();
		if (!TestNotNull(TEXT("the first MID"), OldMid))
		{
			return;
		}
		// A mark the exhaust must not overwrite after the hull rebuilt the instance.
		OldMid->SetScalarParameterValue(SKKBExhaustFxParams::Material::Intensity, 1.25f);

		Ship->ShipModelMesh = MakeHull(TEXT("FeedBallHull"), FeedBallSource);
		Ship->ApplyShipTuning();
		UMaterialInstanceDynamic* NewMid = Nozzle();
		if (!TestNotNull(TEXT("the rebuilt MID"), NewMid))
		{
			return;
		}
		TestTrue(TEXT("the glow rebuilt its instance"), NewMid != OldMid);

		StepExhaust(1, 1.f, true);
		TestEqual(TEXT("the new MID's intensity"), ScalarOf(NewMid, SKKBExhaustFxParams::Material::Intensity),
			SKKBExhaustComponentSpec::BurnerIntensity, 1e-4f);
		// The feed ball's instance sets no BurnerColor, so it inherits M_SKKBShipGlow's default, white: at full burner
		// the new MID is white, read from the new parent (the thruster's would be violet).
		CheckColour(TEXT("the new MID at full burner"), NewMid, FLinearColor::White);
		TestEqual(TEXT("the old MID is untouched"), ScalarOf(OldMid, SKKBExhaustFxParams::Material::Intensity), 1.25f);
	});

	It("gives the motes their velocity", [this]()
	{
		if (!Ship || !Exhaust)
		{
			return;
		}
		UNiagaraComponent* Motes = Exhaust->GetMotes();
		if (!TestNotNull(TEXT("motes"), Motes))
		{
			return;
		}
		TestTrue(*FString::Printf(TEXT("the ship faces +X: %s"), *Ship->GetActorForwardVector().ToString()),
			Ship->GetActorForwardVector().Equals(FVector::ForwardVector, 1e-4));

		// The motes face out of the nozzle: their +X is the ship's -X, so the eject speed pushes back down the ship's
		// -X. 1000 x 0.8 - 5 x 100 = 300.
		StepExhaust(1, 1.f, false, FVector(1000.0, 0.0, 0.0));
		const FVector3f BaseVelocity = VectorParam(Motes, SKKBExhaustFxParams::Motes::BaseVelocity);
		TestTrue(*FString::Printf(TEXT("the base velocity is (300, 0, 0): %s"), *BaseVelocity.ToString()),
			BaseVelocity.Equals(FVector3f(300.f, 0.f, 0.f), 1e-3f));
	});

	It("gives the haze its velocity", [this]()
	{
		if (!Ship || !Exhaust)
		{
			return;
		}
		UNiagaraComponent* Haze = Exhaust->GetHaze();
		if (!TestNotNull(TEXT("haze"), Haze))
		{
			return;
		}
		TestTrue(*FString::Printf(TEXT("the ship faces +X: %s"), *Ship->GetActorForwardVector().ToString()),
			Ship->GetActorForwardVector().Equals(FVector::ForwardVector, 1e-4));

		// The sprites keep the motes' share of the ship's velocity and travel the haze's length out of the nozzle (the
		// ship's -X) in one sprite life. Full thrust: (1000, 200, 0) x 0.8 - (2 m x 100 / 0.5 s, 0, 0) = (400, 160, 0).
		const FVector ShipVelocity(1000.0, 200.0, 0.0);
		StepExhaust(60, 1.f, false, ShipVelocity);
		FVector3f BaseVelocity = VectorParam(Haze, SKKBExhaustFxParams::Haze::BaseVelocity);
		TestTrue(*FString::Printf(TEXT("at full thrust the haze's base velocity is (400, 160, 0): %s"),
			*BaseVelocity.ToString()), BaseVelocity.Equals(FVector3f(400.f, 160.f, 0.f), 1e-3f));

		// Full burner: the 4 m length makes it (800, 160, 0) - (800, 0, 0): the haze hangs still along the ship's axis.
		StepExhaust(60, 1.f, true, ShipVelocity);
		BaseVelocity = VectorParam(Haze, SKKBExhaustFxParams::Haze::BaseVelocity);
		TestTrue(*FString::Printf(TEXT("at full burner the haze's base velocity is (0, 160, 0): %s"),
			*BaseVelocity.ToString()), BaseVelocity.Equals(FVector3f(0.f, 160.f, 0.f), 1e-3f));
	});

	It("ticks from the telemetry and the body", [this]()
	{
		if (!Ship || !Exhaust)
		{
			return;
		}
		UNiagaraComponent* Motes = Exhaust->GetMotes();
		UNiagaraComponent* Haze = Exhaust->GetHaze();
		UStaticMeshComponent* Body = Ship->GetBody();
		UStaticMesh* EngineCube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("motes"), Motes) || !TestNotNull(TEXT("haze"), Haze) || !TestNotNull(TEXT("the body"), Body)
			|| !TestNotNull(TEXT("the engine cube"), EngineCube))
		{
			return;
		}
		// A velocity needs a physics body, so the body gets a cube, as the SpeedFx spec's FlyShip does.
		Body->SetStaticMesh(EngineCube);
		Body->SetPhysicsLinearVelocity(FVector(2000.0, 0.0, 0.0));
		if (!TestTrue(TEXT("the body flies 20 m/s"), Body->GetPhysicsLinearVelocity().Equals(FVector(2000.0, 0.0, 0.0), 1.0)))
		{
			return;
		}

		Exhaust->TickComponent(0.1f, LEVELTICK_All, nullptr);

		// The telemetry has no throttle in a bare world: speed alone never lights the exhaust, but the motes inherit
		// the body's velocity. 2000 x 0.8 - 5 x 100 = 1100.
		const FVector3f BaseVelocity = VectorParam(Motes, SKKBExhaustFxParams::Motes::BaseVelocity);
		TestTrue(*FString::Printf(TEXT("the base velocity is (1100, 0, 0): %s"), *BaseVelocity.ToString()),
			BaseVelocity.Equals(FVector3f(1100.f, 0.f, 0.f), 1e-2f));
		TestEqual(TEXT("no motes from speed alone"), FloatParam(Motes, SKKBExhaustFxParams::Motes::SpawnRate), 0.f);

		// The dark haze has no length to travel, so its sprites would only inherit: 2000 x 0.8 = 1600. None spawn.
		const FVector3f HazeVelocity = VectorParam(Haze, SKKBExhaustFxParams::Haze::BaseVelocity);
		TestTrue(*FString::Printf(TEXT("the haze's base velocity is (1600, 0, 0): %s"), *HazeVelocity.ToString()),
			HazeVelocity.Equals(FVector3f(1600.f, 0.f, 0.f), 1e-2f));
		TestEqual(TEXT("no haze from speed alone"), FloatParam(Haze, SKKBExhaustFxParams::Haze::SpawnRate), 0.f);
	});

	It("ResetExhaust clears the rule", [this]()
	{
		if (!Exhaust)
		{
			return;
		}
		StepExhaust(60, 1.f, true);
		TestTrue(TEXT("the thrust level is lit"), Exhaust->GetThrustLevel() > 0.f);
		TestTrue(TEXT("the burner level is lit"), Exhaust->GetBurnerLevel() > 0.f);
		UNiagaraComponent* Haze = Exhaust->GetHaze();
		UNiagaraComponent* Motes = Exhaust->GetMotes();
		if (!TestNotNull(TEXT("haze"), Haze) || !TestNotNull(TEXT("motes"), Motes))
		{
			return;
		}
		TestEqual(TEXT("haze sprites spawn before the reset"), FloatParam(Haze, SKKBExhaustFxParams::Haze::SpawnRate),
			SKKBExhaustComponentSpec::HazeSpritesPerSecond);
		CheckPlume(TEXT("before the reset"), Exhaust, SKKBExhaustComponentSpec::PlumeBurnerLengthM,
			SKKBExhaustComponentSpec::PlumeBurnerIntensity, 1.f);

		Exhaust->ResetExhaust();
		// Hidden at once, on the reset's own frame, not through the fall.
		CheckPlumeHidden(TEXT("after the reset"));
		TestEqual(TEXT("the thrust level is 0"), Exhaust->GetThrustLevel(), 0.f);
		TestEqual(TEXT("the burner level is 0"), Exhaust->GetBurnerLevel(), 0.f);
		TestEqual(TEXT("the plume's thrust level is 0"), Exhaust->GetPlumeThrustLevel(), 0.f);
		TestEqual(TEXT("the plume's burner level is 0"), Exhaust->GetPlumeBurnerLevel(), 0.f);
		CheckHaze(TEXT("after the reset"), Haze, 0.f, 0.f, 0.f);
		TestEqual(TEXT("no motes spawn"), FloatParam(Motes, SKKBExhaustFxParams::Motes::SpawnRate), 0.f);
		// The nozzle drops to idle at once, not through its slow fall, in its cruise colour.
		TestEqual(TEXT("the nozzle is at idle at once"), ScalarOf(Nozzle(), SKKBExhaustFxParams::Material::Intensity),
			SKKBExhaustComponentSpec::NozzleIdleIntensity);
		CheckColour(TEXT("the nozzle after the reset"), Nozzle(), ThrusterColour);
		CheckHalo(TEXT("after the reset"),
			SKKBExhaustComponentSpec::NozzleIdleIntensity * SKKBExhaustComponentSpec::HaloShare);

		// The next step with zero input stays dark: the rule starts from the reset, not from the old levels.
		FSKKBExhaustInput In;
		In.Dt = 1.f / 60.f;
		Exhaust->StepExhaust(In, FVector::ZeroVector);
		TestEqual(TEXT("still no thrust"), Exhaust->GetThrustLevel(), 0.f);
		TestEqual(TEXT("still no burner"), Exhaust->GetBurnerLevel(), 0.f);
		CheckHaze(TEXT("the step after the reset"), Haze, 0.f, 0.f, 0.f);
		TestEqual(TEXT("still no motes"), FloatParam(Motes, SKKBExhaustFxParams::Motes::SpawnRate), 0.f);
		CheckPlumeHidden(TEXT("the step after the reset"));
		TestEqual(TEXT("the nozzle stays at idle"), ScalarOf(Nozzle(), SKKBExhaustFxParams::Material::Intensity),
			SKKBExhaustComponentSpec::NozzleIdleIntensity);
	});

	It("does nothing before BeginPlay", [this]()
	{
		if (!World || !Numbers)
		{
			return;
		}
		// A second ship whose play has not begun: its own exhaust is registered but not started. The fixture's ship has
		// begun play, and a component registered on it would be begun at registration, so that state cannot be reached
		// with a NewObject component there.
		ASKKBShipPawn* PendingShip = World->SpawnActor<ASKKBShipPawn>();
		USKKBExhaustFxComponent* Unstarted = PendingShip ? PendingShip->GetExhaustFx() : nullptr;
		if (!TestNotNull(TEXT("a ship before play"), PendingShip)
			|| !TestNotNull(TEXT("its exhaust component"), Unstarted))
		{
			return;
		}
		TestFalse(TEXT("play has not begun"), PendingShip->HasActorBegunPlay());

		// Every category: a "nothing logged" assert must not miss an engine or Niagara line in another category.
		SKKBExhaustTest::FSKKBExhaustTestLogCapture Capture{ NAME_None };

		FSKKBExhaustInput In;
		In.Throttle = 1.f;
		In.bAfterburner = true;
		In.Dt = 0.1f;
		Unstarted->StepExhaust(In, FVector::ZeroVector);
		Unstarted->ApplyFrame(FSKKBExhaustFrame(), *Numbers, FVector::ZeroVector);
		Unstarted->ResetExhaust();
		Unstarted->TickComponent(0.1f, LEVELTICK_All, nullptr);

		TestNull(TEXT("no haze"), Unstarted->GetHaze());
		TestNull(TEXT("no motes"), Unstarted->GetMotes());
		TestNull(TEXT("no halo"), Unstarted->GetHalo());
		TestNull(TEXT("no plume beam"), Unstarted->GetPlume());
		TestNull(TEXT("no plume glow"), Unstarted->GetPlumeGlow());
		TestEqual(TEXT("no warnings"), Capture.LinesContaining(ELogVerbosity::Warning, TEXT("")).Num(), 0);
		TestEqual(TEXT("no errors"), Capture.LinesContaining(ELogVerbosity::Error, TEXT("")).Num(), 0);
	});

	It("warns once and builds nothing on an owner that is not a ship", [this]()
	{
		// The one warning names the owner's class: on a plain actor there is no ship and no ExhaustNozzle point.
		AddExpectedMessage(TEXT("a ship as the owner (the owner is a Actor)"), ELogVerbosity::Warning,
			EAutomationExpectedMessageFlags::Contains, 1, /*IsRegex=*/false);

		if (!World || !Numbers)
		{
			return;
		}
		AActor* Plain = World->SpawnActor<AActor>();
		USKKBExhaustFxComponent* Lone = Plain
			? NewObject<USKKBExhaustFxComponent>(Plain, MakeUniqueName(TEXT("LoneExhaust")))
			: nullptr;
		if (!TestNotNull(TEXT("a plain actor"), Plain) || !TestNotNull(TEXT("its exhaust component"), Lone))
		{
			return;
		}
		Lone->RegisterComponent();
		TestFalse(TEXT("the plain actor has not begun play"), Plain->HasActorBegunPlay());

		const FName CategoryName = FName(SKKBExhaustComponentSpec::LogCategoryName);
		SKKBExhaustTest::FSKKBExhaustTestLogCapture Capture{ CategoryName };
		Plain->DispatchBeginPlay();
		TestTrue(TEXT("the component has begun play"), Lone->HasBegunPlay());

		FSKKBExhaustInput In;
		In.Throttle = 1.f;
		In.bAfterburner = true;
		In.Dt = 0.1f;
		Lone->StepExhaust(In, FVector::ZeroVector);
		Lone->TickComponent(0.1f, LEVELTICK_All, nullptr);
		Lone->ResetExhaust();
		Lone->TickComponent(0.1f, LEVELTICK_All, nullptr);

		TestNull(TEXT("no haze"), Lone->GetHaze());
		TestNull(TEXT("no motes"), Lone->GetMotes());
		TestNull(TEXT("no halo"), Lone->GetHalo());
		TestNull(TEXT("no plume beam"), Lone->GetPlume());
		TestNull(TEXT("no plume glow"), Lone->GetPlumeGlow());
		// The declared warning reaches the devices downgraded to Verbose (see "skips a missing asset").
		TestEqual(TEXT("exactly one warning"),
			Capture.LinesContaining(ELogVerbosity::Verbose, TEXT("the exhaust cannot build every part")).Num(), 1);
		TestEqual(TEXT("the warning names the owner's class"),
			Capture.LinesContaining(ELogVerbosity::Verbose, TEXT("the owner is a Actor")).Num(), 1);
		TestEqual(TEXT("no undeclared warning"), Capture.LinesContaining(ELogVerbosity::Warning, TEXT("")).Num(), 0);
	});

	It("hides the halo at a dark idle and shows it on thrust", [this]()
	{
		if (!Exhaust || !Numbers)
		{
			return;
		}
		// An idle glow of 0: at rest the nozzle is dark and the halo is hidden.
		Numbers->ExhaustNozzleIdleIntensity = 0.f;
		StepExhaust(1, 0.f, false);
		TestEqual(TEXT("the nozzle is dark at rest"),
			ScalarOf(Nozzle(), SKKBExhaustFxParams::Material::Intensity), 0.f);
		const UMaterialBillboardComponent* Halo = Exhaust->GetHalo();
		if (!TestNotNull(TEXT("the halo"), Halo))
		{
			return;
		}
		TestFalse(TEXT("the halo is hidden at rest"), Halo->IsVisible());

		// One frame of the nozzle's 0.15 s rise: its thrust level is (1/60) / 0.15 = 0.1111, so the nozzle reads
		// 0 + 0.1111 x (3 - 0) = 0.3333 and the halo that x 0.25.
		StepExhaust(1, 1.f, false);
		TestEqual(TEXT("the nozzle brightens"), ScalarOf(Nozzle(), SKKBExhaustFxParams::Material::Intensity),
			0.333333f, 1e-4f);
		CheckHalo(TEXT("after a throttle step"), 0.333333f * SKKBExhaustComponentSpec::HaloShare);
	});

	It("skips a missing asset", [this]()
	{
		// Each of the six cases builds its own component, so BeginPlay says the exhaust's one warning six times.
		// Declaring them keeps the framework from marking the case "succeeded with warnings"; the capture below still
		// pins exactly one warning per case.
		AddExpectedMessage(TEXT("the exhaust cannot build every part"), ELogVerbosity::Warning,
			EAutomationExpectedMessageFlags::Contains, 6, /*IsRegex=*/false);

		if (!Ship || !Numbers || !HaloSource || !PlumeMesh || !PlumeSource || !PlumeGlowSource)
		{
			return;
		}
		UNiagaraSystem* HazeSystem = LoadObject<UNiagaraSystem>(nullptr, SKKBExhaustFxParams::Paths::HazeSystem);
		UNiagaraSystem* MotesSystem = LoadObject<UNiagaraSystem>(nullptr, SKKBExhaustFxParams::Paths::MotesSystem);
		if (!TestNotNull(TEXT("NS_SKKBExhaustHaze"), HazeSystem) || !TestNotNull(TEXT("NS_SKKBExhaustMotes"), MotesSystem))
		{
			return;
		}

		// For each of the six assets missing in turn: BeginPlay, 10 burner steps, ResetExhaust. The layers that do
		// have their assets still get their values, and the one warning is said once for the whole run.
		const auto RunMissing = [this](const TCHAR* Case, UNiagaraSystem* UseHaze, UNiagaraSystem* UseMotes,
			UMaterialInterface* UseHalo, UStaticMesh* UsePlumeMesh, UMaterialInterface* UsePlume,
			UMaterialInterface* UsePlumeGlow, const TCHAR* MissingName)
		{
			// The exhaust's own category, so an engine or Niagara line cannot inflate the per-case count of one.
			const FName CategoryName = FName(SKKBExhaustComponentSpec::LogCategoryName);
			SKKBExhaustTest::FSKKBExhaustTestLogCapture Capture{ CategoryName };
			USKKBExhaustFxComponent* Partial = MakeComponent(UseHaze, UseMotes, UseHalo, UsePlumeMesh, UsePlume,
				UsePlumeGlow);
			if (!TestNotNull(*FString::Printf(TEXT("%s: the component"), Case), Partial))
			{
				return;
			}
			// The fixture's ship has begun play, so RegisterComponent already began the component, after SetAssetsForTest
			// set its assets: BeginPlay has built what it could.
			FSKKBExhaustInput In;
			In.Throttle = 1.f;
			In.bAfterburner = true;
			In.Dt = 1.f / 60.f;
			for (int32 Index = 0; Index < 10; ++Index)
			{
				Partial->StepExhaust(In, FVector::ZeroVector);
			}

			UNiagaraComponent* Haze = Partial->GetHaze();
			UNiagaraComponent* Motes = Partial->GetMotes();
			if (UseHaze)
			{
				if (TestNotNull(*FString::Printf(TEXT("%s: the haze"), Case), Haze))
				{
					CheckHaze(Case, Haze, SKKBExhaustComponentSpec::HazeBurnerStrength,
						SKKBExhaustComponentSpec::HazeBurnerLengthM, SKKBExhaustComponentSpec::HazeBurnerWidthM);
				}
			}
			else
			{
				TestNull(*FString::Printf(TEXT("%s: no haze"), Case), Haze);
			}
			if (UseMotes)
			{
				if (TestNotNull(*FString::Printf(TEXT("%s: the motes"), Case), Motes))
				{
					TestEqual(*FString::Printf(TEXT("%s: the spawn rate"), Case),
						FloatParam(Motes, SKKBExhaustFxParams::Motes::SpawnRate), SKKBExhaustComponentSpec::MotesBurnerPerSecond);
				}
			}
			else
			{
				TestNull(*FString::Printf(TEXT("%s: no motes"), Case), Motes);
			}
			UMaterialBillboardComponent* Halo = Partial->GetHalo();
			if (UseHalo)
			{
				TestNotNull(*FString::Printf(TEXT("%s: the halo"), Case), Halo);
			}
			else
			{
				TestNull(*FString::Printf(TEXT("%s: no halo"), Case), Halo);
			}
			// The beam needs the mesh and its instance, the outer glow the mesh and its own; each is skipped alone.
			constexpr float Width = SKKBExhaustComponentSpec::PlumeWidthM;
			if (UsePlumeMesh && UsePlume)
			{
				CheckPlumePart(*FString::Printf(TEXT("%s: the beam"), Case), Partial->GetPlume(),
					FVector(SKKBExhaustComponentSpec::PlumeBurnerLengthM, Width, Width),
					SKKBExhaustComponentSpec::PlumeBurnerIntensity, 1.f);
			}
			else
			{
				TestNull(*FString::Printf(TEXT("%s: no beam"), Case), Partial->GetPlume());
			}
			if (UsePlumeMesh && UsePlumeGlow)
			{
				const float GlowWidth = Width * SKKBExhaustComponentSpec::PlumeGlowWidthScale;
				CheckPlumePart(*FString::Printf(TEXT("%s: the outer glow"), Case), Partial->GetPlumeGlow(),
					FVector(SKKBExhaustComponentSpec::PlumeBurnerLengthM * SKKBExhaustComponentSpec::PlumeGlowLengthScale,
						GlowWidth, GlowWidth),
					SKKBExhaustComponentSpec::PlumeBurnerIntensity * SKKBExhaustComponentSpec::PlumeGlowShare, 1.f);
			}
			else
			{
				TestNull(*FString::Printf(TEXT("%s: no outer glow"), Case), Partial->GetPlumeGlow());
			}
			TestEqual(*FString::Printf(TEXT("%s: the nozzle is lit"), Case),
				ScalarOf(Nozzle(), SKKBExhaustFxParams::Material::Intensity), SKKBExhaustComponentSpec::BurnerIntensity,
				1e-4f);

			Partial->ResetExhaust();
			if (const UStaticMeshComponent* Beam = Partial->GetPlume())
			{
				TestFalse(*FString::Printf(TEXT("%s: the reset hides the beam"), Case), Beam->IsVisible());
			}
			if (const UStaticMeshComponent* Glow = Partial->GetPlumeGlow())
			{
				TestFalse(*FString::Printf(TEXT("%s: the reset hides the outer glow"), Case), Glow->IsVisible());
			}
			// An expected Warning is downgraded to Verbose before the log devices see it (AutomationTest.cpp,
			// FAutomationTestFramework::FAutomationTestMessageFilter::SerializeRecord), so each case's one warning is
			// counted at Verbose; a Warning here would be an undeclared one.
			TestEqual(*FString::Printf(TEXT("%s: exactly one warning"), Case),
				Capture.LinesContaining(ELogVerbosity::Verbose, TEXT("the exhaust cannot build every part")).Num(), 1);
			TestEqual(*FString::Printf(TEXT("%s: the warning names %s"), Case, MissingName),
				Capture.LinesContaining(ELogVerbosity::Verbose, MissingName).Num(), 1);
		};

		RunMissing(TEXT("no haze system"), nullptr, MotesSystem, HaloSource, PlumeMesh, PlumeSource, PlumeGlowSource,
			TEXT("NS_SKKBExhaustHaze"));
		RunMissing(TEXT("no motes system"), HazeSystem, nullptr, HaloSource, PlumeMesh, PlumeSource, PlumeGlowSource,
			TEXT("NS_SKKBExhaustMotes"));
		RunMissing(TEXT("no halo material"), HazeSystem, MotesSystem, nullptr, PlumeMesh, PlumeSource, PlumeGlowSource,
			TEXT("M_SKKBExhaustNozzleHalo"));
		// The beam's instance name is a prefix of the glow's, so each case looks for the words before it too.
		RunMissing(TEXT("no plume mesh"), HazeSystem, MotesSystem, HaloSource, nullptr, PlumeSource, PlumeGlowSource,
			TEXT("the plume mesh SM_SKKBExhaustPlume"));
		RunMissing(TEXT("no plume beam material"), HazeSystem, MotesSystem, HaloSource, PlumeMesh, nullptr,
			PlumeGlowSource, TEXT("the plume beam material MI_SKKBExhaustPlume"));
		RunMissing(TEXT("no plume glow material"), HazeSystem, MotesSystem, HaloSource, PlumeMesh, PlumeSource, nullptr,
			TEXT("the plume glow material MI_SKKBExhaustPlumeGlow"));
	});

	It("skips a missing nozzle slot", [this]()
	{
		if (!Ship || !Exhaust)
		{
			return;
		}
		// A plain cube as the hull carries no M_Thruster slot: the glow silently has no instance there.
		Ship->ShipModelMesh = CopyCube(TEXT("PlainHull"));
		Ship->ApplyShipTuning();
		TestNull(TEXT("no thruster MID without the slot"), Nozzle());

		// Every category: a "nothing logged" assert must not miss an engine or Niagara line in another category.
		SKKBExhaustTest::FSKKBExhaustTestLogCapture Capture{ NAME_None };
		StepExhaust(10, 1.f, true);
		UNiagaraComponent* Haze = Exhaust->GetHaze();
		if (TestNotNull(TEXT("the haze is still placed"), Haze))
		{
			TestTrue(TEXT("on the nozzle"), Haze->GetAttachParent() == Ship->GetAttachPoint(ESKKBAttachPoint::ExhaustNozzle));
			// The missing nozzle MID costs only the glow: the haze still spawns at the burner's size and strength.
			CheckHaze(TEXT("without the nozzle slot"), Haze, SKKBExhaustComponentSpec::HazeBurnerStrength,
				SKKBExhaustComponentSpec::HazeBurnerLengthM, SKKBExhaustComponentSpec::HazeBurnerWidthM);
		}
		// The halo still follows the frame's nozzle brightness; it keeps the colour it last had.
		CheckHalo(TEXT("without the nozzle slot"),
			SKKBExhaustComponentSpec::BurnerIntensity * SKKBExhaustComponentSpec::HaloShare);
		// The plume does not need the nozzle's material.
		CheckPlume(TEXT("without the nozzle slot"), Exhaust, SKKBExhaustComponentSpec::PlumeBurnerLengthM,
			SKKBExhaustComponentSpec::PlumeBurnerIntensity, 1.f);
		TestEqual(TEXT("no warning for a missing glow slot"), Capture.LinesContaining(ELogVerbosity::Warning, TEXT("")).Num(), 0);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

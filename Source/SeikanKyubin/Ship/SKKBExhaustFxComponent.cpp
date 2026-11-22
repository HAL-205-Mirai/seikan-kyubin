#include "Ship/SKKBExhaustFxComponent.h"

#include "Components/MaterialBillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Ship/SKKBExhaustFxParams.h"
#include "Ship/SKKBShipGlowComponent.h"
#include "Ship/SKKBShipLog.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "UObject/ConstructorHelpers.h"

#if !UE_BUILD_SHIPPING
#include "NiagaraEmitterInstance.h"
#include "NiagaraSystemInstance.h"
#include "NiagaraSystemInstanceController.h"
#endif

namespace
{
	/** The glow slot the exhaust brightens: the hull's engine nozzle (#51). */
	const FName SKKBExhaustThrusterSlot(TEXT("M_Thruster"));

	/** Centimetres in a metre: the haze's and the mote system's lengths and speeds are cm and cm/s. */
	constexpr double SKKBExhaustCmPerMeter = 100.0;

	/**
	 * A material sprite's half size in cm for a full diameter in m: FMaterialSpriteElement's BaseSizeX and BaseSizeY
	 * place the quad's corners at +-BaseSize (MaterialBillboardComponent.cpp, the corner vertices), so they are radii.
	 */
	float SKKBExhaustHaloRadiusCm(const float DiameterM)
	{
		return static_cast<float>(DiameterM * SKKBExhaustCmPerMeter * 0.5);
	}

#if !UE_BUILD_SHIPPING
	/** The particles alive in Effect's first emitter right now; 0 without a system instance (a -nullrhi test). */
	int32 SKKBExhaustLiveParticles(UNiagaraComponent* Effect)
	{
		if (!Effect)
		{
			return 0;
		}
		// The controller's instance pointer may be read only once its concurrent tick is done.
		const FNiagaraSystemInstanceControllerPtr Controller = Effect->GetSystemInstanceController();
		if (!Controller.IsValid())
		{
			return 0;
		}
		Controller->WaitForConcurrentTickAndFinalize();
		FNiagaraSystemInstance* Instance = Controller->GetSystemInstance_Unsafe();
		if (!Instance)
		{
			return 0;
		}
		const TArrayView<FNiagaraEmitterInstanceRef> Emitters = Instance->GetEmitters();
		return Emitters.Num() > 0 ? Emitters[0]->GetNumParticles() : 0;
	}
#endif
}

USKKBExhaustFxComponent::USKKBExhaustFxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the flight has stepped the body and the glow has been applied: the frame is written for this tick.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> HazeAsset(SKKBExhaustFxParams::Paths::HazeSystem);
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> MotesAsset(SKKBExhaustFxParams::Paths::MotesSystem);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> HaloAsset(SKKBExhaustFxParams::Paths::NozzleHaloMaterial);
	HazeSource = HazeAsset.Object;
	MotesSource = MotesAsset.Object;
	HaloSource = HaloAsset.Object;
	// The haze, the motes and the halo above are rooted by these constructor loads, so their asset tools edit them in
	// place. Only the plume's three assets are paths here, loaded at BeginPlay: their asset tools delete and rebuild
	// them, and rebuilding a rooted material asserts !IsRooted() in the editor.
	PlumeMeshSource = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(SKKBExhaustFxParams::Paths::PlumeMesh));
	PlumeSource = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(SKKBExhaustFxParams::Paths::PlumeMaterial));
	PlumeGlowSource = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(SKKBExhaustFxParams::Paths::PlumeGlowMaterial));
}

void USKKBExhaustFxComponent::BeginPlay()
{
	Super::BeginPlay();

	ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	const USKKBShipTuning* Numbers = Ship ? Ship->GetShipNumbers() : nullptr;
	USceneComponent* Nozzle = Ship ? Ship->GetAttachPoint(ESKKBAttachPoint::ExhaustNozzle) : nullptr;

	// One warning for the component's lifetime: a missing asset or attach point is said once, never once a frame.
	TArray<FString> Missing;
	if (!Ship)
	{
		// The real cause on another kind of owner is the owner itself, not a missing point on a ship that is not there.
		Missing.Add(GetOwner()
			? FString::Printf(TEXT("a ship as the owner (the owner is a %s)"), *GetOwner()->GetClass()->GetName())
			: FString(TEXT("a ship as the owner (there is no owner)")));
	}
	else if (!Nozzle)
	{
		Missing.Add(TEXT("the ExhaustNozzle attach point"));
	}
	if (!HazeSource)
	{
		Missing.Add(TEXT("the haze system NS_SKKBExhaustHaze"));
	}
	if (!MotesSource)
	{
		Missing.Add(TEXT("the motes system NS_SKKBExhaustMotes"));
	}
	if (!HaloSource)
	{
		Missing.Add(TEXT("the nozzle halo material M_SKKBExhaustNozzleHalo"));
	}
	// A null path stays null; a path whose asset is gone loads as null too.
	UStaticMesh* PlumeMeshAsset = PlumeMeshSource.LoadSynchronous();
	UMaterialInterface* PlumeAsset = PlumeSource.LoadSynchronous();
	UMaterialInterface* PlumeGlowAsset = PlumeGlowSource.LoadSynchronous();
	if (!PlumeMeshAsset)
	{
		Missing.Add(TEXT("the plume mesh SM_SKKBExhaustPlume"));
	}
	if (!PlumeAsset)
	{
		Missing.Add(TEXT("the plume beam material MI_SKKBExhaustPlume"));
	}
	if (!PlumeGlowAsset)
	{
		Missing.Add(TEXT("the plume glow material MI_SKKBExhaustPlumeGlow"));
	}
	if (!Missing.IsEmpty())
	{
		WarnMissingOnce(Missing);
	}

	if (!Ship || !Numbers || !Nozzle)
	{
		return;
	}

	if (HazeSource)
	{
		Haze = MakeEffect(Nozzle, TEXT("Haze"), HazeSource);
	}
	if (MotesSource)
	{
		Motes = MakeEffect(Nozzle, TEXT("Motes"), MotesSource);
	}
	if (HaloSource)
	{
		Halo = MakeHalo(Nozzle, HaloSource, Numbers->ExhaustHaloSizeM);
	}
	// The beam and its outer glow share the mesh; each needs its own instance.
	if (PlumeMeshAsset && PlumeAsset)
	{
		Plume = MakePlumePart(Nozzle, TEXT("Plume"), PlumeMeshAsset, PlumeAsset, PlumeMaterial);
	}
	if (PlumeMeshAsset && PlumeGlowAsset)
	{
		PlumeGlow = MakePlumePart(Nozzle, TEXT("PlumeGlow"), PlumeMeshAsset, PlumeGlowAsset, PlumeGlowMaterial);
	}

	// The systems' preview defaults would spawn before the first tick: hand the layers the rest frame (the motes and
	// the haze dark, the plume hidden, the nozzle and its halo at the idle glow), then start.
	ApplyFrame(Fx.Reset(*Numbers), *Numbers, Ship->GetFlightVelocity());
	if (Haze)
	{
		Haze->Activate();
	}
	if (Motes)
	{
		Motes->Activate();
	}
}

void USKKBExhaustFxComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	if (!Ship)
	{
		return;
	}
	StepExhaust(FSKKBExhaustFx::InputFromTelemetry(Ship->GetTelemetry(), DeltaTime), Ship->GetFlightVelocity());
}

void USKKBExhaustFxComponent::StepExhaust(const FSKKBExhaustInput& In, const FVector& ShipVelocityCmS)
{
	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	const USKKBShipTuning* Numbers = Ship ? Ship->GetShipNumbers() : nullptr;
	if (!Numbers)
	{
		return;
	}
	ApplyFrame(Fx.Step(In, *Numbers), *Numbers, ShipVelocityCmS);
}

void USKKBExhaustFxComponent::ApplyFrame(const FSKKBExhaustFrame& Frame, const USKKBShipTuning& Numbers,
	const FVector& ShipVelocityCmS)
{
	if (Haze)
	{
		// Sprites spawn only while the haze bends anything; the ones alive fade out over their own life.
		Haze->SetVariableFloat(SKKBExhaustFxParams::Haze::SpawnRate,
			Frame.HazeStrength > 0.f ? SKKBExhaust::HazeSpritesPerSecond : 0.f);
		Haze->SetVariableFloat(SKKBExhaustFxParams::Haze::Lifetime, SKKBExhaust::HazeLifetimeS);
		// Like the motes, the sprites keep a share of the ship's velocity; on top they leave out of the nozzle (the
		// system's +X) fast enough to travel the haze's length in one life.
		const FVector OutVelocity = Haze->GetForwardVector()
			* (Frame.HazeLengthM * SKKBExhaustCmPerMeter / SKKBExhaust::HazeLifetimeS);
		Haze->SetVariableVec3(SKKBExhaustFxParams::Haze::BaseVelocity,
			ShipVelocityCmS * Numbers.ExhaustMoteInheritShare + OutVelocity);
		Haze->SetVariableFloat(SKKBExhaustFxParams::Haze::SpriteSize,
			static_cast<float>(Frame.HazeWidthM * SKKBExhaustCmPerMeter));
		Haze->SetVariableFloat(SKKBExhaustFxParams::Haze::Strength, Frame.HazeStrength);
	}
	if (Motes)
	{
		Motes->SetVariableFloat(SKKBExhaustFxParams::Motes::SpawnRate, Frame.MotesPerSecond);
		Motes->SetVariableFloat(SKKBExhaustFxParams::Motes::Burner, Frame.BurnerLevel);
		Motes->SetVariableFloat(SKKBExhaustFxParams::Motes::Lifetime, Numbers.ExhaustMoteLifetimeS);
		// The mote system's +X is out of the nozzle (the parts are turned 180 degrees); the eject speed is m/s.
		const FVector EjectVelocity =
			Motes->GetForwardVector() * (Numbers.ExhaustMoteEjectSpeedMs * SKKBExhaustCmPerMeter);
		Motes->SetVariableVec3(SKKBExhaustFxParams::Motes::BaseVelocity,
			ShipVelocityCmS * Numbers.ExhaustMoteInheritShare + EjectVelocity);
		Motes->SetVariableFloat(SKKBExhaustFxParams::Motes::Spread,
			static_cast<float>(Numbers.ExhaustMoteSpreadMs * SKKBExhaustCmPerMeter));
		Motes->SetVariableFloat(SKKBExhaustFxParams::Motes::SpriteSize,
			static_cast<float>(Numbers.ExhaustMoteSizeM * SKKBExhaustCmPerMeter));
	}

	// The nozzle's instance is found through the glow component every frame: ApplyGlow rewrites it and a model
	// change rebuilds it, so a cached pointer would go stale. A missing slot is skipped silently.
	FLinearColor NozzleColour(ForceInit);
	bool bHasNozzleColour = false;
	if (UMaterialInstanceDynamic* Nozzle = NozzleMaterial())
	{
		Nozzle->SetScalarParameterValue(SKKBExhaustFxParams::Material::Intensity, Frame.NozzleIntensity);
		// The colour is mixed from the parent's, never from the instance's own: re-applying a frame cannot creep. It
		// runs from the parent's Color to its BurnerColor with the nozzle's burner level; a parent without BurnerColor
		// keeps its Color, and one without Color gets the intensity only.
		if (const UMaterialInterface* Parent = Nozzle->Parent.Get())
		{
			FLinearColor CruiseColour(ForceInit);
			if (Parent->GetVectorParameterValue(FHashedMaterialParameterInfo(SKKBExhaustFxParams::Material::Color),
				CruiseColour))
			{
				FLinearColor BurnerColour = CruiseColour;
				FLinearColor ParentBurnerColour(ForceInit);
				if (Parent->GetVectorParameterValue(
					FHashedMaterialParameterInfo(SKKBExhaustFxParams::Material::BurnerColor), ParentBurnerColour))
				{
					BurnerColour = ParentBurnerColour;
				}
				NozzleColour = FMath::Lerp(CruiseColour, BurnerColour, Frame.NozzleBurnerLevel);
				bHasNozzleColour = true;
				Nozzle->SetVectorParameterValue(SKKBExhaustFxParams::Material::Color, NozzleColour);
			}
		}
	}

	// The halo shines with a share of the nozzle's brightness, in the nozzle's colour; without a nozzle colour (no
	// glow slot, or a parent without Color) it keeps the colour it last had.
	if (Halo && HaloMaterial)
	{
		HaloMaterial->SetScalarParameterValue(SKKBExhaustFxParams::Material::Intensity,
			Frame.NozzleIntensity * Numbers.ExhaustHaloShare);
		if (bHasNozzleColour)
		{
			HaloMaterial->SetVectorParameterValue(SKKBExhaustFxParams::Material::Color, NozzleColour);
		}
		Halo->SetVisibility(Frame.NozzleIntensity > 0.f);
		// A live size edit: the sprite's elements change only when the size does, so the render state is not
		// rebuilt every frame.
		const float RadiusCm = SKKBExhaustHaloRadiusCm(Numbers.ExhaustHaloSizeM);
		if (Halo->Elements.Num() > 0
			&& (Halo->Elements[0].BaseSizeX != RadiusCm || Halo->Elements[0].BaseSizeY != RadiusCm))
		{
			TArray<FMaterialSpriteElement> Resized = Halo->Elements;
			Resized[0].BaseSizeX = RadiusCm;
			Resized[0].BaseSizeY = RadiusCm;
			Halo->SetElements(Resized);
			Halo->UpdateBounds();
		}
	}

	// The plume follows its own levels: hidden at rest, it grows at the motes' rate and, from the same input drop,
	// fades out over ExhaustPlumeFallS while the motes and the haze fall over ExhaustFallS; its Burner (the beam's
	// colour) fades with its own burner level. Its mesh is 1 m long and 1 m across at the nozzle, so the relative
	// scale is the size in metres; the outer glow is the same mesh, its length and width multiples of the beam's. The
	// scale is written only while it shows, so a hidden part never gets a zero scale.
	const bool bPlumeShown = Frame.PlumeLengthM > 0.f;
	const float PlumeWidthM = Numbers.ExhaustPlumeWidthM;
	if (Plume)
	{
		Plume->SetVisibility(bPlumeShown);
		if (bPlumeShown)
		{
			Plume->SetRelativeScale3D(FVector(Frame.PlumeLengthM, PlumeWidthM, PlumeWidthM));
		}
		if (PlumeMaterial)
		{
			PlumeMaterial->SetScalarParameterValue(SKKBExhaustFxParams::Plume::Intensity, Frame.PlumeIntensity);
			PlumeMaterial->SetScalarParameterValue(SKKBExhaustFxParams::Plume::Burner, Frame.PlumeBurnerLevel);
		}
	}
	if (PlumeGlow)
	{
		PlumeGlow->SetVisibility(bPlumeShown);
		if (bPlumeShown)
		{
			const float GlowWidthM = PlumeWidthM * Numbers.ExhaustPlumeGlowWidthScale;
			PlumeGlow->SetRelativeScale3D(
				FVector(Frame.PlumeLengthM * Numbers.ExhaustPlumeGlowLengthScale, GlowWidthM, GlowWidthM));
		}
		if (PlumeGlowMaterial)
		{
			PlumeGlowMaterial->SetScalarParameterValue(SKKBExhaustFxParams::Plume::Intensity,
				Frame.PlumeIntensity * Numbers.ExhaustPlumeGlowShare);
			PlumeGlowMaterial->SetScalarParameterValue(SKKBExhaustFxParams::Plume::Burner, Frame.PlumeBurnerLevel);
		}
	}
}

void USKKBExhaustFxComponent::ResetExhaust()
{
	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	const USKKBShipTuning* Numbers = Ship ? Ship->GetShipNumbers() : nullptr;
	if (Numbers)
	{
		ApplyFrame(Fx.Reset(*Numbers), *Numbers, Ship->GetFlightVelocity());
	}
	else
	{
		// No numbers to make the rest frame from, and nothing to write it to: the levels alone go back to 0.
		Fx = FSKKBExhaustFx();
	}
	// ResetSystem keeps the live instance and its particles, so the old sprites and motes would drift on from the
	// last place the ship was; this destroys each instance and starts a fresh one where the ship is now.
	if (Haze)
	{
		Haze->ReinitializeSystem();
	}
	if (Motes)
	{
		Motes->ReinitializeSystem();
	}
}

void USKKBExhaustFxComponent::ReapplyFrame()
{
	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	const USKKBShipTuning* Numbers = Ship ? Ship->GetShipNumbers() : nullptr;
	if (Numbers)
	{
		// The glow has just rewritten the nozzle instance, and a paused world runs no tick to correct it: the last
		// frame's levels go back on top, with the numbers as they are now (an edited idle glow shows at once).
		// ApplyFrame skips every part BeginPlay has not built yet.
		ApplyFrame(Fx.Refresh(*Numbers), *Numbers, Ship->GetFlightVelocity());
	}
}

float USKKBExhaustFxComponent::GetThrustLevel() const
{
	return Fx.GetLast().ThrustLevel;
}

float USKKBExhaustFxComponent::GetBurnerLevel() const
{
	return Fx.GetLast().BurnerLevel;
}

float USKKBExhaustFxComponent::GetPlumeThrustLevel() const
{
	return Fx.GetLast().PlumeThrustLevel;
}

float USKKBExhaustFxComponent::GetPlumeBurnerLevel() const
{
	return Fx.GetLast().PlumeBurnerLevel;
}

UMaterialBillboardComponent* USKKBExhaustFxComponent::GetHalo() const
{
	return Halo.Get();
}

UNiagaraComponent* USKKBExhaustFxComponent::GetHaze() const
{
	return Haze.Get();
}

UNiagaraComponent* USKKBExhaustFxComponent::GetMotes() const
{
	return Motes.Get();
}

UStaticMeshComponent* USKKBExhaustFxComponent::GetPlume() const
{
	return Plume.Get();
}

UStaticMeshComponent* USKKBExhaustFxComponent::GetPlumeGlow() const
{
	return PlumeGlow.Get();
}

int32 USKKBExhaustFxComponent::GetMoteCount() const
{
#if !UE_BUILD_SHIPPING
	return SKKBExhaustLiveParticles(Motes.Get());
#else
	return 0;
#endif
}

int32 USKKBExhaustFxComponent::GetHazeCount() const
{
#if !UE_BUILD_SHIPPING
	return SKKBExhaustLiveParticles(Haze.Get());
#else
	return 0;
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
void USKKBExhaustFxComponent::SetAssetsForTest(UNiagaraSystem* HazeSystem, UNiagaraSystem* MotesSystem,
	UMaterialInterface* HaloMaterialSource, UStaticMesh* PlumeMeshAsset, UMaterialInterface* PlumeMaterialSource,
	UMaterialInterface* PlumeGlowMaterialSource)
{
	// A later call would silently leave the parts BeginPlay built on the old assets.
	ensureMsgf(!HasBegunPlay(), TEXT("%s: SetAssetsForTest must run before BeginPlay; the parts are already built"),
		*GetName());
	HazeSource = HazeSystem;
	MotesSource = MotesSystem;
	HaloSource = HaloMaterialSource;
	// A null pointer makes a null path, which BeginPlay loads as missing.
	PlumeMeshSource = PlumeMeshAsset;
	PlumeSource = PlumeMaterialSource;
	PlumeGlowSource = PlumeGlowMaterialSource;
}
#endif

FName USKKBExhaustFxComponent::MakePartName(const TCHAR* Suffix) const
{
	return FName(*FString::Printf(TEXT("%s%s"), *GetName(), Suffix));
}

UNiagaraComponent* USKKBExhaustFxComponent::MakeEffect(USceneComponent* Nozzle, const TCHAR* Suffix,
	UNiagaraSystem* System)
{
	UNiagaraComponent* Effect = NewObject<UNiagaraComponent>(GetOwner(), MakePartName(Suffix));
	if (!Effect)
	{
		return nullptr;
	}
	Effect->SetAutoActivate(false);
	// Niagara schedules from its attach parent, before this component's PostPhysics write: run last to read this
	// frame's numbers.
	Effect->SetTickBehavior(ENiagaraTickBehavior::ForceTickLast);
	Effect->SetAsset(System);
	Effect->SetupAttachment(Nozzle);
	// The attach point faces forward like every point; the exhaust parts turn 180 degrees, so their +X is out of the
	// nozzle.
	Effect->SetRelativeRotation(FRotator(0.0, 180.0, 0.0));
	Effect->RegisterComponent();
	return Effect;
}

UMaterialBillboardComponent* USKKBExhaustFxComponent::MakeHalo(USceneComponent* Nozzle, UMaterialInterface* Material,
	const float DiameterM)
{
	UMaterialBillboardComponent* Sprite = NewObject<UMaterialBillboardComponent>(GetOwner(), MakePartName(TEXT("Halo")));
	HaloMaterial = Sprite ? UMaterialInstanceDynamic::Create(Material, this) : nullptr;
	if (!Sprite || !HaloMaterial)
	{
		return nullptr;
	}
	// Visual only, like the Niagara parts: no collision, no overlaps, no shadow, no decals, no navigation.
	Sprite->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sprite->SetGenerateOverlapEvents(false);
	Sprite->SetCastShadow(false);
	Sprite->SetReceivesDecals(false);
	Sprite->SetCanEverAffectNavigation(false);
	// A world-size, camera-facing quad. The halo keeps the depth test, so it sits behind the engine housing's rim (out
	// along the exhaust, the point's -X; see SKKBExhaust::HaloBackOffsetCm): the hull cannot cut it along a hard line.
	Sprite->AddElement(HaloMaterial, nullptr, /*bSizeIsInScreenSpace=*/false, SKKBExhaustHaloRadiusCm(DiameterM),
		SKKBExhaustHaloRadiusCm(DiameterM), nullptr);
	Sprite->SetupAttachment(Nozzle);
	Sprite->SetRelativeLocation(FVector(-SKKBExhaust::HaloBackOffsetCm, 0.0, 0.0));
	Sprite->RegisterComponent();
	return Sprite;
}

UStaticMeshComponent* USKKBExhaustFxComponent::MakePlumePart(USceneComponent* Nozzle, const TCHAR* Suffix,
	UStaticMesh* Mesh, UMaterialInterface* Material, TObjectPtr<UMaterialInstanceDynamic>& OutMid)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner(), MakePartName(Suffix));
	OutMid = Part ? UMaterialInstanceDynamic::Create(Material, this) : nullptr;
	if (!Part || !OutMid)
	{
		return nullptr;
	}
	Part->SetStaticMesh(Mesh);
	Part->SetMaterial(0, OutMid);
	// Visual only, like the halo: no collision, no overlaps, no shadow, no decals, no navigation.
	Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCastShadow(false);
	Part->SetReceivesDecals(false);
	Part->SetCanEverAffectNavigation(false);
	// Hidden until a frame gives it a length; the rest frame BeginPlay writes keeps it so.
	Part->SetVisibility(false);
	Part->SetupAttachment(Nozzle);
	// The attach point faces forward like every point; the plume turns 180 degrees, so the mesh's +X, its length, runs
	// out of the nozzle.
	Part->SetRelativeRotation(FRotator(0.0, 180.0, 0.0));
	Part->RegisterComponent();
	return Part;
}

UMaterialInstanceDynamic* USKKBExhaustFxComponent::NozzleMaterial() const
{
	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	return Ship && Ship->Glow ? Ship->Glow->GetGlowMaterial(SKKBExhaustThrusterSlot) : nullptr;
}

void USKKBExhaustFxComponent::WarnMissingOnce(const TArray<FString>& Missing)
{
	if (bWarnedMissingParts)
	{
		return;
	}
	bWarnedMissingParts = true;
	UE_LOG(LogSKKBShip, Warning,
		TEXT("%s: the exhaust cannot build every part; missing: %s"),
		*GetNameSafe(GetOwner()), *FString::Join(Missing, TEXT(", ")));
}

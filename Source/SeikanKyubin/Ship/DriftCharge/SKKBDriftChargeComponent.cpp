#include "Ship/DriftCharge/SKKBDriftChargeComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FlightShipPawn.h"
#include "FlightTelemetry.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Ship/DriftCharge/SKKBDriftShards.h"
#include "Ship/SKKBShipLog.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "UObject/ConstructorHelpers.h"

namespace SKKBDriftChargeComponentDetail
{
	/** The flame's shared bounds sit at the nozzle; the sphere must draw over the flame, so it sorts this much nearer, cm. */
	constexpr float ShellSortOffset = -300.f;

	/** The explosion draws over the charge sphere it bursts out of. */
	constexpr float ExplosionSortOffset = -301.f;

	/** The shards and chips draw over the explosion. */
	constexpr float StrokeSortOffset = -302.f;

	/** The name the hull flash goes by in ASKKBShipPawn::SetHullGlow. */
	const FName HullGlowSource(TEXT("DriftCharge"));

	/** The colour rules both spheres share: the tint, the rainbow and the windward side the shader lights. */
	void WriteColour(UMaterialInstanceDynamic& Material, const SKKBDriftCharge::EDriftColour Colour, const float RainbowPhase,
		const float ShownSide, const USKKBShipTuning& Tuning)
	{
		Material.SetVectorParameterValue(SKKBDriftShellParams::Tint, SKKBDriftCharge::TintOf(Colour, Tuning));
		Material.SetScalarParameterValue(SKKBDriftShellParams::Side, ShownSide);
		Material.SetScalarParameterValue(SKKBDriftShellParams::RainbowPhase, RainbowPhase);
		Material.SetScalarParameterValue(SKKBDriftShellParams::WarpSaturation, Tuning.ExhaustWarpSaturation);
		Material.SetScalarParameterValue(SKKBDriftShellParams::Rainbow, Colour == SKKBDriftCharge::EDriftColour::Rainbow ? 1.f : 0.f);
	}
}

USKKBDriftChargeComponent::USKKBDriftChargeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// The sphere turns to the ship's camera, which the flight moves in the ship's own tick; the exhaust's burst ticks earlier.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	PrimaryComponentTick.bTickEvenWhenPaused = true;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShellAsset(
		TEXT("/Game/FX/DriftCharge/M_SKKBDriftShell.M_SKKBDriftShell"));
	ShellMaterial = ShellAsset.Object;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> StrokeAsset(
		TEXT("/Game/FX/DriftCharge/M_SKKBDriftStroke.M_SKKBDriftStroke"));
	StrokeMaterial = StrokeAsset.Object;
}

void USKKBDriftChargeComponent::BeginPlay()
{
	Super::BeginPlay();
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		AddTickPrerequisiteActor(Ship);
		Ship->OnDriftBoost.AddDynamic(this, &USKKBDriftChargeComponent::HandleDriftBoost);
		Camera = Ship->FindComponentByClass<UCameraComponent>();
	}
}

void USKKBDriftChargeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		Ship->OnDriftBoost.RemoveDynamic(this, &USKKBDriftChargeComponent::HandleDriftBoost);
	}
	State = SKKBDriftCharge::FState();
	PendingReleaseLevel = 0;
	UpdateShell();
	Super::EndPlay(EndPlayReason);
}

ASKKBShipPawn* USKKBDriftChargeComponent::GetShip() const
{
	return Cast<ASKKBShipPawn>(GetOwner());
}

UCameraComponent* USKKBDriftChargeComponent::GetCamera() const
{
	return Camera.Get();
}

void USKKBDriftChargeComponent::HandleDriftBoost(const int32 Level)
{
	if (!bHeld)
	{
		PendingReleaseLevel = Level;
	}
}

void USKKBDriftChargeComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UWorld* World = GetWorld();
	if (World && World->IsPaused())
	{
		ClearHullFlash();
		return;
	}

	const ASKKBShipPawn* Ship = GetShip();
	if (!bHeld && Ship)
	{
		const FFlightTelemetry Telemetry = Ship->GetTelemetry();
		SKKBDriftCharge::FInput Input;
		Input.DriftCharge = Telemetry.DriftCharge;
		Input.bDrifting = Telemetry.bDrifting;
		Input.Throttle = Telemetry.Throttle;
		Input.ReleaseLevel = PendingReleaseLevel;
		PendingReleaseLevel = 0;
		const bool bWasVisible = State.Alpha > 0.f || State.Explosion.IsSet();
		SKKBDriftCharge::Advance(State, Input, DeltaTime);

		if (const UCameraComponent* View = GetCamera())
		{
			Side = SKKBDriftCharge::SideAfter(Side,
				SKKBDriftCharge::LateralSpeedInView(Ship->GetVelocity(), Ship->GetFlightForward(), View->GetRightVector()));
		}
		ShownSide = SKKBDriftCharge::ShownSideAfter(ShownSide, Side, bWasVisible, DeltaTime);
	}
	UpdateShell();
}

bool USKKBDriftChargeComponent::MeasureShape(const ASKKBShipPawn& Ship, const USKKBShipTuning& Tuning)
{
	const FBox HullBox = Ship.GetModelBox();
	if (!HullBox.IsValid)
	{
		ShellRadiusCm = 0.f;
		return false;
	}
	ShellCentreCm = HullBox.GetCenter();
	ShellRadiusCm = static_cast<float>(Tuning.DriftChargeShellDiameter * 0.5 * HullBox.GetSize().GetMax());
	if (ShellBounds)
	{
		ShellBounds->SetRelativeLocation(ShellCentreCm);
		ShellBounds->SetSphereRadius(ShellRadiusCm * SKKBDriftCharge::BoundsRadiusPerShellRadius, false);
		ShellBounds->UpdateBounds();
	}
	return true;
}

void USKKBDriftChargeComponent::RefreshShape()
{
	bShapeDirty = true;
}

bool USKKBDriftChargeComponent::EnsureShell(const ASKKBShipPawn& Ship)
{
	if (ShellMesh)
	{
		return true;
	}
	USceneComponent* VisualRoot = Ship.GetVisualRoot();
	if (!VisualRoot)
	{
		return false;
	}
	if (!ShellMaterial)
	{
		if (!bWarnedMissingMaterial)
		{
			bWarnedMissingMaterial = true;
			UE_LOG(LogSKKBShip, Warning, TEXT("%s: the drift charge material is not set; the sphere is skipped"), *GetName());
		}
		return false;
	}

	// One shared bounds at the hull's centre, so the translucent sort sees one distance for every charge mesh.
	ShellBounds = NewObject<USphereComponent>(GetOwner(), TEXT("DriftChargeBounds"));
	ShellBounds->SetupAttachment(VisualRoot);
	ShellBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShellBounds->SetGenerateOverlapEvents(false);
	ShellBounds->SetCanEverAffectNavigation(false);
	ShellBounds->SetVisibility(false, false);
	ShellBounds->SetHiddenInGame(true);
	ShellBounds->RegisterComponent();
	ShellBounds->SetRelativeLocation(FVector::ZeroVector);

	ShellMesh = CreateSphereMesh(TEXT("DriftChargeShell"), SKKBDriftChargeComponentDetail::ShellSortOffset, ShellMid);
	ExplosionMesh = CreateSphereMesh(TEXT("DriftChargeExplosion"), SKKBDriftChargeComponentDetail::ExplosionSortOffset, ExplosionMid);
	StrokeMesh = CreateStrokeMesh(SKKBDriftChargeComponentDetail::StrokeSortOffset);
	bShapeDirty = true;
	return true;
}

UProceduralMeshComponent* USKKBDriftChargeComponent::NewChargeMesh(const TCHAR* Name, const float SortOffset)
{
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(GetOwner(), Name);
	Mesh->SetupAttachment(ShellBounds);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);
	Mesh->bReceivesDecals = false;
	Mesh->bUseAttachParentBound = true;
	Mesh->TranslucencySortPriority = 0;
	Mesh->SetTranslucencySortDistanceOffset(SortOffset);
	Mesh->RegisterComponent();
	Mesh->SetVisibility(false, false);
	return Mesh;
}

UProceduralMeshComponent* USKKBDriftChargeComponent::CreateSphereMesh(const TCHAR* Name, const float SortOffset,
	TObjectPtr<UMaterialInstanceDynamic>& OutMaterial)
{
	UProceduralMeshComponent* Mesh = NewChargeMesh(Name, SortOffset);
	const SKKBDriftCharge::FSphereMeshData& Sphere = SKKBDriftCharge::GetSphereMesh();
	Mesh->CreateMeshSection_LinearColor(0, Sphere.Positions, Sphere.Triangles, Sphere.Normals, Sphere.UV0, Sphere.UV1, {}, {},
		{}, {}, /*bCreateCollision*/ false);
	OutMaterial = UMaterialInstanceDynamic::Create(ShellMaterial, this);
	Mesh->SetMaterial(0, OutMaterial);
	return Mesh;
}

UProceduralMeshComponent* USKKBDriftChargeComponent::CreateStrokeMesh(const float SortOffset)
{
	if (!StrokeMaterial)
	{
		if (!bWarnedMissingStrokeMaterial)
		{
			bWarnedMissingStrokeMaterial = true;
			UE_LOG(LogSKKBShip, Warning, TEXT("%s: the drift charge stroke material is not set; shards and chips are skipped"), *GetName());
		}
		return nullptr;
	}
	UProceduralMeshComponent* Mesh = NewChargeMesh(TEXT("DriftChargeStrokes"), SortOffset);
	// A section keeps its vertex count, so it starts at the most a frame ever draws.
	SKKBDriftShards::FStrokeMesh Blank;
	Blank.PadTo(SKKBDriftShards::MaxStrokeVertices);
	Mesh->CreateMeshSection_LinearColor(0, Blank.Positions, Blank.Triangles, {}, Blank.UV0, Blank.UV1, {}, {}, {}, {},
		/*bCreateCollision*/ false);
	Mesh->SetMaterial(0, StrokeMaterial);
	return Mesh;
}

void USKKBDriftChargeComponent::HideMeshes()
{
	for (UProceduralMeshComponent* Mesh : { ShellMesh.Get(), ExplosionMesh.Get(), StrokeMesh.Get() })
	{
		if (Mesh)
		{
			Mesh->SetVisibility(false, false);
		}
	}
}

void USKKBDriftChargeComponent::UpdateHullFlash(ASKKBShipPawn& Ship, const USKKBShipTuning& Tuning, const SKKBDriftCharge::FShell& Shell)
{
	const TOptional<int32> PeriodToCompare = bHeld ? TOptional<int32>() : LastFlashPeriod;
	const SKKBDriftCharge::FHullFlash Flash = SKKBDriftCharge::HullFlashAt(Shell, PeriodToCompare, Tuning);
	LastFlashPeriod = Flash.Period;

	SKKBRewardFx::FHullGlow Glow;
	Glow.Flash = Flash.Strength;
	Glow.FlashColour =SKKBDriftShards::StrokeColourOf(Flash.Colour, Flash.RainbowPhase, Tuning).At(0.f);
	Ship.SetHullGlow(SKKBDriftChargeComponentDetail::HullGlowSource, Glow);
}

void USKKBDriftChargeComponent::ClearHullFlash()
{
	if (ASKKBShipPawn* Ship = GetShip())
	{
		Ship->SetHullGlow(SKKBDriftChargeComponentDetail::HullGlowSource, {});
	}
}

void USKKBDriftChargeComponent::UpdateShell()
{
	ASKKBShipPawn* Ship = GetShip();
	const USKKBShipTuning* Tuning = Ship ? Ship->GetShipNumbers() : nullptr;
	const SKKBDriftCharge::FShell Shell = SKKBDriftCharge::ShellAt(State);
	if (Ship && Tuning)
	{
		UpdateHullFlash(*Ship, *Tuning, Shell);
	}
	const bool bAnythingToShow = Shell.Gain > 0.f || State.Explosion.IsSet();
	if (!Ship || !Tuning || !bAnythingToShow || !EnsureShell(*Ship))
	{
		HideMeshes();
		return;
	}
	if (bShapeDirty)
	{
		bShapeDirty = false;
		MeasureShape(*Ship, *Tuning);
	}
	if (!(ShellRadiusCm > 0.f))
	{
		HideMeshes();
		return;
	}

	const UCameraComponent* View = GetCamera();
	const FQuat CameraRotation = View ? View->GetComponentQuat() : FQuat::Identity;
	UpdateChargeSphere(Shell, *Tuning, CameraRotation);
	UpdateExplosionSphere(*Tuning, CameraRotation);
	UpdateStrokes(Shell, *Tuning, CameraRotation);
}

void USKKBDriftChargeComponent::UpdateChargeSphere(const SKKBDriftCharge::FShell& Shell, const USKKBShipTuning& Tuning,
	const FQuat& CameraRotation)
{
	if (!(Shell.Gain > 0.f))
	{
		ShellMesh->SetVisibility(false, false);
		return;
	}
	ShellMesh->SetWorldTransform(FTransform(CameraRotation, ShellBounds->GetComponentLocation(), FVector(ShellRadiusCm)));

	SKKBDriftChargeComponentDetail::WriteColour(*ShellMid, Shell.Colour, Shell.RainbowPhase, ShownSide, Tuning);
	ShellMid->SetScalarParameterValue(SKKBDriftShellParams::Gain, Shell.Gain);
	ShellMid->SetVectorParameterValue(SKKBDriftShellParams::Air,
		FLinearColor(Shell.Air.Gain, Shell.Air.Front, SKKBDriftCharge::AirWave, SKKBDriftCharge::AirStreaks));
	ShellMid->SetScalarParameterValue(SKKBDriftShellParams::AirTint, SKKBDriftCharge::AirTint);
	ShellMid->SetScalarParameterValue(SKKBDriftShellParams::AirCap, Tuning.DriftChargeAirflowOpacity);
	const FName BandNames[SKKBDriftCharge::MaxAirBands] = {
		SKKBDriftShellParams::Band0, SKKBDriftShellParams::Band1, SKKBDriftShellParams::Band2 };
	for (int32 Index = 0; Index < SKKBDriftCharge::MaxAirBands; ++Index)
	{
		const SKKBDriftCharge::FAirBand Band = Index < Shell.Air.BandCount ? Shell.Air.Bands[Index] : SKKBDriftCharge::FAirBand();
		ShellMid->SetVectorParameterValue(BandNames[Index], FLinearColor(Band.Angle, Band.Light, Band.Seed, 0.f));
	}
	ShellMesh->SetVisibility(true, false);
}

void USKKBDriftChargeComponent::UpdateExplosionSphere(const USKKBShipTuning& Tuning, const FQuat& CameraRotation)
{
	const SKKBDriftCharge::FExplosion* Explosion = State.Explosion.GetPtrOrNull();
	const SKKBDriftCharge::FExplosionPose Pose = Explosion ? SKKBDriftCharge::ExplosionAt(*Explosion, Tuning) : SKKBDriftCharge::FExplosionPose();
	if (!Explosion || !(Pose.Kick > 0.f))
	{
		ExplosionMesh->SetVisibility(false, false);
		return;
	}
	ExplosionMesh->SetWorldTransform(FTransform(CameraRotation, ShellBounds->GetComponentLocation(), FVector(ShellRadiusCm * Pose.Scale)));

	SKKBDriftChargeComponentDetail::WriteColour(*ExplosionMid, SKKBDriftCharge::ExplosionColourOf(*Explosion), Pose.RainbowPhase, ShownSide, Tuning);
	ExplosionMid->SetScalarParameterValue(SKKBDriftShellParams::Burst, 1.f);
	ExplosionMid->SetVectorParameterValue(SKKBDriftShellParams::BurstShape,
		FLinearColor(Pose.Kick, Pose.Fracture, static_cast<float>(Explosion->Level), Explosion->PatternSeed));
	ExplosionMid->SetScalarParameterValue(SKKBDriftShellParams::Cut, Pose.bCut ? 1.f : 0.f);
	ExplosionMesh->SetVisibility(true, false);
}

void USKKBDriftChargeComponent::UpdateStrokes(const SKKBDriftCharge::FShell& Shell, const USKKBShipTuning& Tuning,
	const FQuat& CameraRotation)
{
	if (!StrokeMesh)
	{
		return;
	}
	SKKBDriftShards::FStrokeMesh Strokes;
	SKKBDriftShards::AppendChargeShards(Strokes, Shell, SKKBDriftShards::StrokeColourOf(Shell.Colour, Shell.RainbowPhase, Tuning),
		Tuning.DriftChargeIntakeOpacity);
	if (const SKKBDriftCharge::FExplosion* Explosion = State.Explosion.GetPtrOrNull())
	{
		const SKKBDriftCharge::FExplosionPose Pose = SKKBDriftCharge::ExplosionAt(*Explosion, Tuning);
		if (Pose.Kick > 0.f)
		{
			SKKBDriftShards::AppendExplosionChips(Strokes, Pose, Explosion->PatternSeed,
				SKKBDriftShards::StrokeColourOf(SKKBDriftCharge::ExplosionColourOf(*Explosion), Pose.RainbowPhase, Tuning));
		}
	}
	if (Strokes.NumVertices() == 0)
	{
		StrokeMesh->SetVisibility(false, false);
		return;
	}

	Strokes.PadTo(SKKBDriftShards::MaxStrokeVertices);
	StrokeMesh->SetWorldTransform(FTransform(CameraRotation, ShellBounds->GetComponentLocation(), FVector(ShellRadiusCm)));
	StrokeMesh->UpdateMeshSection_LinearColor(0, Strokes.Positions, {}, Strokes.UV0, Strokes.UV1, {}, {}, {}, {});
	StrokeMesh->SetVisibility(true, false);
}

void USKKBDriftChargeComponent::Clear()
{
	bHeld = false;
	State = SKKBDriftCharge::FState();
	PendingReleaseLevel = 0;
	UpdateShell();
}

void USKKBDriftChargeComponent::SetHold(const SKKBDriftCharge::FState& HeldState, const int32 HeldSide)
{
	bHeld = true;
	State = HeldState;
	Side = HeldSide < 0 ? -1 : 1;
	ShownSide = static_cast<float>(Side);
	UpdateShell();
}

void USKKBDriftChargeComponent::ClearHold()
{
	Clear();
}

#if !UE_BUILD_SHIPPING
namespace SKKBDriftChargeConsoleDetail
{
	void Hold(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		const bool bOff = Args.Num() == 1 && Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase);
		const bool bShape = Args.Num() == 3 || Args.Num() == 6;
		const int32 Level = bShape ? FCString::Atoi(*Args[0]) : 0;
		const int32 ExplosionLevel = Args.Num() == 6 ? FCString::Atoi(*Args[3]) : 0;
		if (!bOff && (!bShape || Level < 0 || Level > SKKBDriftCharge::HighestLevel
			|| (Args.Num() == 6 && (ExplosionLevel < SKKBDriftCharge::LowestLevel || ExplosionLevel > SKKBDriftCharge::HighestLevel))))
		{
			UE_LOG(LogSKKBShip, Warning, TEXT("usage: skkb.DriftCharge.Hold <level 0-3> <clockFrames> <side -1|1> [<explosionLevel 1-3> <explosionFrame> <release 0|1>] | off"));
			return;
		}
		for (TActorIterator<ASKKBShipPawn> It(World); It; ++It)
		{
			USKKBDriftChargeComponent* DriftCharge = It->DriftCharge;
			if (!DriftCharge)
			{
				continue;
			}
			if (bOff)
			{
				DriftCharge->ClearHold();
				continue;
			}
			const double ExplosionFrame = Args.Num() == 6 ? FMath::Max(0.0, FCString::Atod(*Args[4])) : 0.0;
			const bool bRelease = Args.Num() == 6 && FCString::Atoi(*Args[5]) != 0;
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(Level, FMath::Max(0.0, FCString::Atod(*Args[1])), ExplosionLevel,
				ExplosionFrame, bRelease), FCString::Atoi(*Args[2]));
		}
	}

	FAutoConsoleCommandWithWorldAndArgs ConsoleHold(TEXT("skkb.DriftCharge.Hold"),
		TEXT("Freezes the drift charge sphere for captures: <level 0-3> <clockFrames> <side -1|1> [<explosionLevel 1-3> <explosionFrame> <release 0|1>], or off."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Hold));
}
#endif // !UE_BUILD_SHIPPING

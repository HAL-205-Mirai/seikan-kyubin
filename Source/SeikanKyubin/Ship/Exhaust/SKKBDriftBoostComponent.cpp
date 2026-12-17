#include "Ship/Exhaust/SKKBDriftBoostComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "FlightShipPawn.h"
#include "FlightTelemetry.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Ship/Exhaust/SKKBExhaustFlameComponent.h"
#include "Ship/SKKBShipLog.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "UObject/ConstructorHelpers.h"

namespace SKKBDriftBoostComponentDetail
{
	/** The flame pieces take sort ranks 0 to 14 and the sparkles 15 to 19; the burst is rank 20, in front of them all. */
	constexpr float BurstSortOffset = 9.5f - 20.f;

	/** The ripple's band reaches 1.24 radii out at its widest; the quad is a little larger so the band ends before its edge. */
	constexpr float WaveQuadHalfExtentPerRadius = 1.3f;

	constexpr double CentimetresPerMetre = 100.0;

	/** One billboard element with Mid as its material, sized as a world-space quad with half extents (HalfCm, HalfCm). */
	void SetWaveQuadElement(UMaterialBillboardComponent& Billboard, UMaterialInstanceDynamic* Mid, const float HalfCm)
	{
		FMaterialSpriteElement Element;
		Element.Material = Mid;
		Element.bSizeIsInScreenSpace = false;
		Element.BaseSizeX = HalfCm;
		Element.BaseSizeY = HalfCm;
		Billboard.SetElements({ Element });
	}
}

USKKBDriftBoostComponent::USKKBDriftBoostComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the flight's own tick, which has already broadcast this frame's event; the exhaust ticks after this.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BurstAsset(
		TEXT("/Game/FX/Exhaust/M_SKKBDriftBurst.M_SKKBDriftBurst"));
	BurstMaterial = BurstAsset.Object;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WaveAsset(
		TEXT("/Game/FX/Exhaust/M_SKKBDriftWave.M_SKKBDriftWave"));
	WaveMaterial = WaveAsset.Object;
}

void USKKBDriftBoostComponent::BeginPlay()
{
	Super::BeginPlay();
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		AddTickPrerequisiteActor(Ship);
		Ship->OnDriftBoost.AddDynamic(this, &USKKBDriftBoostComponent::HandleDriftBoost);
		PullbackCamera = Ship->FindComponentByClass<UCameraComponent>();
		if (PullbackCamera.IsValid())
		{
			CameraBaseRelativeLocation = PullbackCamera->GetRelativeLocation();
		}
	}
}

void USKKBDriftBoostComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ApplyCameraPullback(0.0);
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		Ship->OnDriftBoost.RemoveDynamic(this, &USKKBDriftBoostComponent::HandleDriftBoost);
	}
	Super::EndPlay(EndPlayReason);
}

ASKKBShipPawn* USKKBDriftBoostComponent::GetShip() const
{
	return Cast<ASKKBShipPawn>(GetOwner());
}

bool USKKBDriftBoostComponent::IsWarpActive(const ASKKBShipPawn& Ship, const USKKBShipTuning& Tuning) const
{
	const float WarpMix = Ship.Exhaust ? Ship.Exhaust->GetLevels().WarpMix : 0.f;
	const bool bRiding = Ship.ExpresswayRider && Ship.ExpresswayRider->GetRide() == ESKKBExpresswayRide::Riding;
	return SKKBDriftBoost::IsWarpActive(WarpMix, bRiding, Ship.GetTelemetry().SpeedMs, Tuning);
}

void USKKBDriftBoostComponent::HandleDriftBoost(const int32 Level)
{
	const ASKKBShipPawn* Ship = GetShip();
	const USKKBShipTuning* Tuning = Ship ? Ship->GetShipNumbers() : nullptr;
	if (bHeld || !Tuning || Level < SKKBDriftBoost::LowestLevel || Level > SKKBDriftBoost::HighestLevel
		|| IsWarpActive(*Ship, *Tuning))
	{
		return;
	}
	Release = SKKBDriftBoost::Begin(Level);
	Burst = SKKBDriftBoost::Begin(Level);
}

void USKKBDriftBoostComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ASKKBShipPawn* Ship = GetShip();
	const USKKBShipTuning* Tuning = Ship ? Ship->GetShipNumbers() : nullptr;
	if (!bHeld && Tuning)
	{
		const bool bWarpActive = IsWarpActive(*Ship, *Tuning);
		if (Release.IsSet())
		{
			const FFlightTelemetry Telemetry = Ship->GetTelemetry();
			if (!SKKBDriftBoost::Advance(*Release, DeltaTime, Telemetry.BoostRemaining, Telemetry.SlipDeg, bWarpActive))
			{
				Release.Reset();
			}
		}
		if (Burst.IsSet() && !SKKBDriftBoost::AdvanceBurst(*Burst, DeltaTime, bWarpActive, *Tuning))
		{
			Burst.Reset();
		}
	}
	UpdateBurst();
}

bool USKKBDriftBoostComponent::EnsureBurstMesh(const ASKKBShipPawn& Ship)
{
	if (BurstMesh)
	{
		return true;
	}
	USphereComponent* BoundsParent = Ship.Exhaust ? Ship.Exhaust->GetBoundsParent() : nullptr;
	if (!BoundsParent)
	{
		return false;
	}
	if (!BurstMaterial)
	{
		if (!bWarnedMissingBurstMaterial)
		{
			bWarnedMissingBurstMaterial = true;
			UE_LOG(LogSKKBShip, Warning, TEXT("%s: the drift boost burst material is not set; the burst is skipped"), *GetName());
		}
		return false;
	}

	// Set up like the flame pieces: no collision, shadow or decals, and the shared bounds so the sort sees one distance.
	BurstMesh = NewObject<UProceduralMeshComponent>(GetOwner(), TEXT("DriftBurst"));
	BurstMesh->SetupAttachment(BoundsParent);
	BurstMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BurstMesh->SetGenerateOverlapEvents(false);
	BurstMesh->SetCastShadow(false);
	BurstMesh->bReceivesDecals = false;
	BurstMesh->bUseAttachParentBound = true;
	BurstMesh->TranslucencySortPriority = 0;
	BurstMesh->SetTranslucencySortDistanceOffset(SKKBDriftBoostComponentDetail::BurstSortOffset);
	BurstMesh->RegisterComponent();
	BurstMesh->SetRelativeTransform(FTransform::Identity);

	TArray<FVector> PlaceholderVertices;
	PlaceholderVertices.Init(FVector::ZeroVector, SKKBDriftBoost::BurstVertexCount);
	BurstMesh->CreateMeshSection_LinearColor(0, PlaceholderVertices, SKKBDriftBoost::GetBurstTriangles(), {}, {}, {}, {}, {},
		{}, {}, /*bCreateCollision*/ false);
	BurstMid = UMaterialInstanceDynamic::Create(BurstMaterial, this);
	BurstMesh->SetMaterial(0, BurstMid);
	BurstMesh->SetVisibility(false, false);
	return true;
}

void USKKBDriftBoostComponent::UpdateBurst()
{
	const ASKKBShipPawn* Ship = GetShip();
	const USKKBShipTuning* Tuning = Ship ? Ship->GetShipNumbers() : nullptr;
	const USKKBExhaustFlameComponent* Exhaust = Ship ? Ship->Exhaust.Get() : nullptr;
	SKKBDriftBoost::FBurst Playing;
	if (Burst.IsSet() && Tuning && Exhaust && Exhaust->HasParts())
	{
		Playing = SKKBDriftBoost::BurstAt(*Burst, *Tuning);
	}
	ApplyCameraPullback(Playing.bActive ? Playing.Kick : 0.0);
	UpdateWave(Playing);
	if (!Playing.bActive || !EnsureBurstMesh(*Ship))
	{
		if (BurstMesh)
		{
			BurstMesh->SetVisibility(false, false);
		}
		return;
	}

	const FVector2f Lean = SKKBDriftBoost::CentralLean(Exhaust->GetAppliedTurnBendDeg(), Exhaust->GetLevels().MotionTimeS);
	SKKBDriftBoost::FBurstMeshData Mesh;
	SKKBDriftBoost::BuildBurstMesh(Playing, Lean, Exhaust->GetUnitsToCm(), Mesh);
	BurstMesh->UpdateMeshSection_LinearColor(0, Mesh.Positions, {}, Mesh.UV0, Mesh.UV1, Mesh.UV2, {}, {}, {});

	const auto SetScalar = [this](const FName& Name, const double Value)
	{
		BurstMid->SetScalarParameterValue(Name, static_cast<float>(Value));
	};
	SetScalar(SKKBDriftBurstParams::AgeFrames, Playing.AgeFrames);
	SetScalar(SKKBDriftBurstParams::Tier, Playing.Tier);
	SetScalar(SKKBDriftBurstParams::Level, Playing.Level);
	SetScalar(SKKBDriftBurstParams::Impact, Playing.Impact);
	SetScalar(SKKBDriftBurstParams::Accent, Playing.Accent);
	SetScalar(SKKBDriftBurstParams::Flash, Playing.Flash);
	SetScalar(SKKBDriftBurstParams::Alpha, Playing.Alpha);
	SetScalar(SKKBDriftBurstParams::RingAlpha, Playing.RingAlpha);
	SetScalar(SKKBDriftBurstParams::Tear, Playing.Tear);
	SetScalar(SKKBDriftBurstParams::Fragments, Playing.Fragments);
	SetScalar(SKKBDriftBurstParams::Erosion, Playing.Erosion);
	SetScalar(SKKBDriftBurstParams::RimNoise, Playing.RimNoise);
	SetScalar(SKKBDriftBurstParams::RimDepth, Playing.RimDepth);
	SetScalar(SKKBDriftBurstParams::RedRoot, Playing.RedRoot);
	SetScalar(SKKBDriftBurstParams::RainbowStart, Playing.RainbowStart);
	SetScalar(SKKBDriftBurstParams::WarpSaturation, Tuning->ExhaustWarpSaturation);
	BurstMid->SetVectorParameterValue(SKKBDriftBurstParams::Body, Playing.Body);
	BurstMid->SetVectorParameterValue(SKKBDriftBurstParams::Edge, Playing.Edge);
	BurstMid->SetVectorParameterValue(SKKBDriftBurstParams::Red, Playing.Red);
	BurstMesh->SetVisibility(true, false);
}

bool USKKBDriftBoostComponent::EnsureWaveBillboard(const ASKKBShipPawn& Ship)
{
	if (WaveBillboard)
	{
		return true;
	}
	USphereComponent* BoundsParent = Ship.Exhaust ? Ship.Exhaust->GetBoundsParent() : nullptr;
	if (!BoundsParent)
	{
		return false;
	}
	if (!WaveMaterial)
	{
		if (!bWarnedMissingWaveMaterial)
		{
			bWarnedMissingWaveMaterial = true;
			UE_LOG(LogSKKBShip, Warning, TEXT("%s: the drift boost ripple material is not set; the ripple is skipped"), *GetName());
		}
		return false;
	}

	WaveBillboard = NewObject<UMaterialBillboardComponent>(GetOwner(), TEXT("DriftWave"));
	WaveBillboard->SetupAttachment(BoundsParent);
	WaveBillboard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WaveBillboard->SetGenerateOverlapEvents(false);
	WaveBillboard->SetCastShadow(false);
	WaveBillboard->bReceivesDecals = false;
	WaveBillboard->bUseAttachParentBound = true;
	WaveBillboard->RegisterComponent();
	WaveBillboard->SetRelativeLocation(FVector::ZeroVector);
	WaveMid = UMaterialInstanceDynamic::Create(WaveMaterial, this);
	WaveBillboard->SetVisibility(false, false);
	AppliedWaveHalfExtentCm = -1.f;
	return true;
}

void USKKBDriftBoostComponent::UpdateWave(const SKKBDriftBoost::FBurst& Playing)
{
	const ASKKBShipPawn* Ship = GetShip();
	const USKKBShipTuning* Tuning = Ship ? Ship->GetShipNumbers() : nullptr;
	const USKKBExhaustFlameComponent* Exhaust = Ship ? Ship->Exhaust.Get() : nullptr;
	if (!Playing.bActive || !(Playing.Wave > 0.0) || !Tuning || !Exhaust || !EnsureWaveBillboard(*Ship))
	{
		if (WaveBillboard)
		{
			WaveBillboard->SetVisibility(false, false);
		}
		return;
	}

	const float UnitsToCm = Exhaust->GetUnitsToCm();
	const float HalfExtentCm = SKKBDriftBoostComponentDetail::WaveQuadHalfExtentPerRadius
		* static_cast<float>(SKKBDriftBoost::MaxWaveRadiusUnits * Tuning->DriftBoostBurstScale) * UnitsToCm;
	if (!FMath::IsNearlyEqual(HalfExtentCm, AppliedWaveHalfExtentCm, 0.01f))
	{
		AppliedWaveHalfExtentCm = HalfExtentCm;
		SKKBDriftBoostComponentDetail::SetWaveQuadElement(*WaveBillboard, WaveMid, HalfExtentCm);
	}
	WaveMid->SetScalarParameterValue(SKKBDriftWaveParams::RadiusCm, static_cast<float>(Playing.WaveRadiusUnits * UnitsToCm));
	WaveMid->SetScalarParameterValue(SKKBDriftWaveParams::PushPx, static_cast<float>(Playing.Wave));
	WaveMid->SetScalarParameterValue(SKKBDriftWaveParams::HalfExtentCm, HalfExtentCm);
	WaveBillboard->SetVisibility(true, false);
}

void USKKBDriftBoostComponent::ApplyCameraPullback(const double PullbackM)
{
	UCameraComponent* Camera = PullbackCamera.Get();
	if (!Camera || PullbackM == AppliedPullbackM)
	{
		return;
	}
	AppliedPullbackM = PullbackM;

	FVector Relative = CameraBaseRelativeLocation;
	if (PullbackM != 0.0)
	{
		// The arm's socket carries the body's scale, which the camera's own relative scale cancels; X is the view axis.
		const USceneComponent* Arm = Camera->GetAttachParent();
		const double SocketScale = Arm ? Arm->GetSocketTransform(Camera->GetAttachSocketName()).GetScale3D().X : 1.0;
		Relative.X -= PullbackM * SKKBDriftBoostComponentDetail::CentimetresPerMetre / FMath::Max(SocketScale, static_cast<double>(UE_KINDA_SMALL_NUMBER));
	}
	Camera->SetRelativeLocation(Relative);
}

SKKBDriftBoost::FFlameTint USKKBDriftBoostComponent::GetFlameTint() const
{
	const ASKKBShipPawn* Ship = GetShip();
	const USKKBShipTuning* Tuning = Ship ? Ship->GetShipNumbers() : nullptr;
	if (!Release.IsSet() || !Tuning)
	{
		return SKKBDriftBoost::FFlameTint();
	}
	return SKKBDriftBoost::FlameTintAt(*Release, *Tuning);
}

void USKKBDriftBoostComponent::ClearRelease()
{
	Release.Reset();
	Burst.Reset();
	UpdateBurst();
}

void USKKBDriftBoostComponent::SetHold(const int32 Level, const double AgeFrames)
{
	bHeld = true;
	SKKBDriftBoost::FRelease Held = SKKBDriftBoost::Begin(Level);
	Held.AgeS = AgeFrames / SKKBDriftBoost::PrototypeFramesPerSecond;
	Held.bFirstFrameShown = true;
	Release = Held;
	Burst = Held;
	UpdateBurst();
}

void USKKBDriftBoostComponent::ClearHold()
{
	bHeld = false;
	Release.Reset();
	Burst.Reset();
	UpdateBurst();
}

#if !UE_BUILD_SHIPPING
namespace SKKBDriftBoostConsoleDetail
{
	void Hold(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		const bool bOff = Args.Num() == 1 && Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase);
		const int32 Level = Args.Num() == 2 ? FCString::Atoi(*Args[0]) : 0;
		if (!bOff && (Args.Num() != 2 || Level < SKKBDriftBoost::LowestLevel || Level > SKKBDriftBoost::HighestLevel))
		{
			UE_LOG(LogSKKBShip, Warning, TEXT("usage: skkb.DriftBoost.Hold <level 1-3> <ageFrames> | off"));
			return;
		}
		for (TActorIterator<ASKKBShipPawn> It(World); It; ++It)
		{
			USKKBDriftBoostComponent* DriftBoost = It->DriftBoost;
			if (!DriftBoost)
			{
				continue;
			}
			if (bOff)
			{
				DriftBoost->ClearHold();
			}
			else
			{
				DriftBoost->SetHold(Level, FMath::Max(0.0, FCString::Atod(*Args[1])));
			}
		}
	}

	FAutoConsoleCommandWithWorldAndArgs ConsoleHold(TEXT("skkb.DriftBoost.Hold"),
		TEXT("Freezes the drift boost's flame tint, nozzle burst, camera pullback and ripple for captures: <level 1-3> <ageFrames>, or off."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Hold));
}
#endif // !UE_BUILD_SHIPPING

#include "Ship/Exhaust/SKKBExhaustFlameComponent.h"

#include "Async/Fundamental/Scheduler.h"
#include "Async/ParallelFor.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "FlightTelemetry.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameters.h"
#include "ProceduralMeshComponent.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Ship/Exhaust/SKKBDriftBoostComponent.h"
#include "Ship/Exhaust/SKKBExhaustMaterialParams.h"
#include "Ship/Exhaust/SKKBExhaustNozzle.h"
#include "Ship/SKKBShipGlowComponent.h"
#include "Ship/SKKBShipLog.h"
#include "Ship/SKKBShipModelMotionComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Stats/Stats.h"
#include "UObject/ConstructorHelpers.h"

DECLARE_STATS_GROUP(TEXT("SKKBExhaust"), STATGROUP_SKKBExhaust, STATCAT_Advanced);
DECLARE_CYCLE_STAT(TEXT("Exhaust build"), STAT_SKKBExhaust_Build, STATGROUP_SKKBExhaust);
DECLARE_CYCLE_STAT(TEXT("Exhaust upload"), STAT_SKKBExhaust_Upload, STATGROUP_SKKBExhaust);
CSV_DEFINE_CATEGORY(SKKBExhaust, true);

namespace SKKBExhaustFlameComponentDetail
{
	/** The hull's slot that decides eligibility (the scout import, #51). */
	const FName ThrusterSlot(TEXT("M_Thruster"));

	/** The M_Thruster material's vector parameter the exhaust writes its colour into. */
	const FName ThrusterColourParam(TEXT("Color"));

	constexpr int32 PieceCount = SKKBExhaustShape::PieceCount;
	constexpr int32 SparkleCount = SKKBExhaustShape::SparkleCount;

	/** One billboard element with Mid as its material, sized as a world-space quad with half extents (HalfCm, HalfCm). */
	void SetBillboardElement(UMaterialBillboardComponent& Billboard, UMaterialInstanceDynamic* Mid, const float HalfCm)
	{
		TArray<FMaterialSpriteElement> Elements;
		FMaterialSpriteElement Element;
		Element.Material = Mid;
		Element.bSizeIsInScreenSpace = false;
		Element.BaseSizeX = HalfCm;
		Element.BaseSizeY = HalfCm;
		Elements.Add(Element);
		Billboard.SetElements(Elements);
	}

	/** The vertex count one procedural piece section holds; the grid never changes, only its positions. */
	constexpr int32 PieceVertexCount = (SKKBExhaustShape::SegU + 1) * (SKKBExhaustShape::SegAlpha + 1);

	/** The root glow's sphere grid: 17 rows x 25 columns (SphereGeometry(0.5, 24, 16)). */
	constexpr int32 RootGlowVertexCount = 17 * 25;

	/** Creates the placeholder vertices an empty procedural section needs before its first UpdateMeshSection. */
	void MakePlaceholderVertices(TArray<FVector>& Vertices, TArray<FVector>& Normals, TArray<FVector2D>& UV0,
		TArray<FVector2D>& UV1, TArray<FVector2D>& UV2, const int32 Count)
	{
		Vertices.Init(FVector::ZeroVector, Count);
		Normals.Init(FVector::ZeroVector, Count);
		UV0.Init(FVector2D::ZeroVector, Count);
		UV1.Init(FVector2D::ZeroVector, Count);
		UV2.Init(FVector2D::ZeroVector, Count);
	}

	/** Gives the procedural component its one section: fixed triangles, placeholder vertices. */
	void CreateProceduralSection(UProceduralMeshComponent& Component, const TArray<int32>& Triangles, const int32 Count)
	{
		TArray<FVector> Vertices;
		TArray<FVector> Normals;
		TArray<FVector2D> UV0;
		TArray<FVector2D> UV1;
		TArray<FVector2D> UV2;
		MakePlaceholderVertices(Vertices, Normals, UV0, UV1, UV2, Count);
		TArray<FVector2D> UV3;
		TArray<FLinearColor> Colours;
		TArray<FProcMeshTangent> Tangents;
		Component.CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UV0, UV1, UV2, UV3, Colours,
			Tangents, /*bCreateCollision*/ false);
	}

	/** Writes one built mesh into section 0; the caller counts the call where the tests need it. */
	void UploadMeshSection(UProceduralMeshComponent& Component, const FSKKBExhaustMeshData& Mesh)
	{
		TArray<FLinearColor> Colours;
		TArray<FProcMeshTangent> Tangents;
		Component.UpdateMeshSection_LinearColor(0, Mesh.Positions, Mesh.Normals, Mesh.UV0, Mesh.UV1, Mesh.UV2, Mesh.UV3,
			Colours, Tangents);
	}
}

USKKBExhaustFlameComponent::USKKBExhaustFlameComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the flight's own tick, which moves the body the exhaust hangs on.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	// The four exhaust materials: their names are the pipeline's, so a missing one is a real error at construction.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FlameAsset(
		TEXT("/Game/FX/Exhaust/M_SKKBExhaustFlame.M_SKKBExhaustFlame"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RootGlowAsset(
		TEXT("/Game/FX/Exhaust/M_SKKBExhaustRootGlow.M_SKKBExhaustRootGlow"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> NozzleGlowAsset(
		TEXT("/Game/FX/Exhaust/M_SKKBExhaustNozzleGlow.M_SKKBExhaustNozzleGlow"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SparkleAsset(
		TEXT("/Game/FX/Exhaust/M_SKKBExhaustSparkle.M_SKKBExhaustSparkle"));
	FlameMaterial = FlameAsset.Object;
	RootGlowMaterial = RootGlowAsset.Object;
	NozzleGlowMaterial = NozzleGlowAsset.Object;
	SparkleMaterial = SparkleAsset.Object;
}

void USKKBExhaustFlameComponent::BeginPlay()
{
	Super::BeginPlay();
	bBegunPlay = true;

	// The tick order the ship's own components use: after the actor (it moves the body and the visual root) and after
	// the model motion (it swings the wings and turns the radar).
	if (ASKKBShipPawn* Ship = GetShip())
	{
		AddTickPrerequisiteActor(Ship);
		if (Ship->ModelMotion)
		{
			AddTickPrerequisiteComponent(Ship->ModelMotion.Get());
		}
		// The drift boost's tint is read in UpdateRender, so its tick must have run first.
		if (Ship->DriftBoost)
		{
			AddTickPrerequisiteComponent(Ship->DriftBoost.Get());
		}
	}
	RefreshFromShip();
}

void USKKBExhaustFlameComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ASKKBShipPawn* Ship = GetShip();
	if (!Ship)
	{
		return;
	}
	const bool bRiding = Ship->ExpresswayRider
		&& Ship->ExpresswayRider->GetRide() == ESKKBExpresswayRide::Riding;
	StepExhaust(FSKKBExhaustDrive::InputFrom(Ship->GetTelemetry(), bRiding), DeltaTime);
}

ASKKBShipPawn* USKKBExhaustFlameComponent::GetShip() const
{
	return Cast<ASKKBShipPawn>(GetOwner());
}

const USKKBShipTuning* USKKBExhaustFlameComponent::GetTuning() const
{
	const ASKKBShipPawn* Ship = GetShip();
	return Ship ? Ship->GetShipNumbers() : nullptr;
}

bool USKKBExhaustFlameComponent::IsInGameWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->IsGameWorld();
}

float USKKBExhaustFlameComponent::GetUnitsToCm() const
{
	const USKKBShipTuning* Tuning = GetTuning();
	return SKKBExhaustNozzle::UnitsToCm(Tuning ? Tuning->ModelRadiusM : SKKBExhaustNozzle::MeasuredAtModelRadiusM);
}

UProceduralMeshComponent* USKKBExhaustFlameComponent::GetPiece(const int32 Index) const
{
	return PieceComponents.IsValidIndex(Index) ? PieceComponents[Index].Get() : nullptr;
}

UMaterialBillboardComponent* USKKBExhaustFlameComponent::GetSparkle(const int32 Index) const
{
	return SparkleComponents.IsValidIndex(Index) ? SparkleComponents[Index].Get() : nullptr;
}

int32 USKKBExhaustFlameComponent::PieceRank(const int32 Index)
{
	if (Index <= 0)
	{
		return 2;
	}
	// Roll order puts tier 0 in slots 1-3, tier 1 in 4-6, tier 2 in 7-9 and tier 3 in 10-12. The long skirts (tier 2)
	// draw first, then the burner skirts (tier 3), the mid skirts (tier 1) and the short ones (tier 0).
	const int32 Tier = (Index - 1) / 3;
	const int32 Within = (Index - 1) % 3;
	const int32 TierBase[4] = { 12, 9, 3, 6 };
	return TierBase[Tier] + Within;
}

void USKKBExhaustFlameComponent::StepExhaust(const FSKKBExhaustInput& Input, const float DeltaSeconds)
{
	CSV_SCOPED_TIMING_STAT(SKKBExhaust, ExhaustFrame);
	if (!bBegunPlay)
	{
		return;
	}
	ASKKBShipPawn* Ship = GetShip();
	const USKKBShipTuning* Tuning = GetTuning();
	if (!Ship || !Tuning || !IsInGameWorld())
	{
		return;
	}

	if (BoundsParent && DeltaSeconds > 0.f && FMath::IsFinite(DeltaSeconds))
	{
		const FQuat CurrentRotation = BoundsParent->GetComponentQuat();
		FVector2f SwingRateDegS = FVector2f::ZeroVector;
		if (bHasPreviousNozzleRotation)
		{
			const FRotator Swing = (PreviousNozzleRotation.Inverse() * CurrentRotation).Rotator();
			SwingRateDegS = FVector2f(static_cast<float>(Swing.Yaw / DeltaSeconds),
				static_cast<float>(Swing.Pitch / DeltaSeconds));
		}
		PreviousNozzleRotation = CurrentRotation;
		bHasPreviousNozzleRotation = true;
		TurnBend.Advance(SwingRateDegS, DeltaSeconds, *Tuning);
	}

	if (Hold.IsSet())
	{
		Levels = Hold.GetValue();
	}
	else
	{
		Levels = Drive.Advance(Input, DeltaSeconds, *Tuning);
	}

	// A hull that lost its M_Thruster slot stops the exhaust: no build, no material write, no thruster write.
	if (!bEligible)
	{
		// No rebuild can happen this frame, and the CSV value is held until written: clear the marker.
		CSV_CUSTOM_STAT(SKKBExhaust, ExhaustRebuilt, 0, ECsvCustomStatOp::Max);
		return;
	}

	UpdateRender(*Tuning, SKKBExhaustNozzle::UnitsToCm(Tuning->ModelRadiusM));
	WriteThruster(*Tuning);
}

void USKKBExhaustFlameComponent::ResetExhaust()
{
	if (!bBegunPlay)
	{
		return;
	}
	Drive.Reset();
	TurnBend.Reset();
	bHasPreviousNozzleRotation = false;
	Levels = Drive.GetLevels();
	bForceRebuild = true;
	bool bDrew = false;
	if (const USKKBShipTuning* Tuning = GetTuning())
	{
		if (IsInGameWorld() && bEligible)
		{
			UpdateRender(*Tuning, SKKBExhaustNozzle::UnitsToCm(Tuning->ModelRadiusM));
			WriteThruster(*Tuning);
			bDrew = true;
		}
	}
	// The reset drew rest at the drive's motion time, which carries on. A hold restores its levels on the next tick and
	// its time can equal that one, so force that single held draw; without a hold the next draw is the same rest.
	if (bDrew)
	{
		bForceRebuild = Hold.IsSet();
	}
}

void USKKBExhaustFlameComponent::RefreshFromShip()
{
	if (!bBegunPlay || !IsInGameWorld())
	{
		return;
	}
	ASKKBShipPawn* Ship = GetShip();
	const USKKBShipTuning* Tuning = GetTuning();
	if (!Ship || !Tuning)
	{
		return;
	}
	const UStaticMesh* Hull = Ship->ShipModel ? Ship->ShipModel->GetStaticMesh() : nullptr;
	const bool bNowEligible = Hull && Hull->GetMaterialIndex(SKKBExhaustFlameComponentDetail::ThrusterSlot) != INDEX_NONE;
	if (!bNowEligible)
	{
		// No log here: the engine-cube fallback and fixtures without the slot are ordinary ships.
		bEligible = false;
		HideAllParts();
		return;
	}

	Levels = Hold.IsSet() ? Hold.GetValue() : Drive.GetLevels();
	if (!bPartsMade)
	{
		MakeParts(*Ship, *Tuning);
		bForceRebuild = true;
	}
	bEligible = true;
	// An ineligible phase hides the parts but keeps the geometry cache: returning to a hull with an unchanged hold
	// reuses it rather than uploading identical sections again. The cache's tuning is a weak reference, so one that was
	// replaced and collected meanwhile cannot be mistaken for a new object in its slot.

	const float UnitsToCm = SKKBExhaustNozzle::UnitsToCm(Tuning->ModelRadiusM);
	UpdateRender(*Tuning, UnitsToCm);
	WriteThruster(*Tuning);
}

void USKKBExhaustFlameComponent::SetHold(const TOptional<FSKKBExhaustLevels>& NewHold)
{
	const auto SameLevels = [](const FSKKBExhaustLevels& A, const FSKKBExhaustLevels& B)
	{
		return A.Step == B.Step && A.Throttle == B.Throttle && A.Burner == B.Burner && A.AfterburnerMix == B.AfterburnerMix
			&& A.WarpMix == B.WarpMix && A.WarpPhase == B.WarpPhase && A.MotionTimeS == B.MotionTimeS;
	};
	// Re-applying the same hold must not force another upload: only a changed hold invalidates the geometry. The
	// redraw below still runs on every eligible call, so a pending one (after a reset, or an edit) is not skipped.
	const bool bUnchanged = Hold.IsSet() == NewHold.IsSet()
		&& (!NewHold.IsSet() || SameLevels(Hold.GetValue(), NewHold.GetValue()));
	Hold = NewHold;
	if (!bUnchanged)
	{
		bForceRebuild = true;
	}
	if (!bBegunPlay)
	{
		if (NewHold.IsSet())
		{
			Levels = NewHold.GetValue();
		}
		return;
	}
	Levels = Hold.IsSet() ? Hold.GetValue() : Drive.GetLevels();
	const USKKBShipTuning* Tuning = GetTuning();
	if (!Tuning || !IsInGameWorld() || !bEligible)
	{
		return;
	}
	// The cache avoids an upload when nothing is pending; the colours and the thruster follow the held levels either way.
	UpdateRender(*Tuning, SKKBExhaustNozzle::UnitsToCm(Tuning->ModelRadiusM));
	WriteThruster(*Tuning);
}

void USKKBExhaustFlameComponent::SetCaptureParts(const int32 Mask)
{
	CaptureMask = Mask & 15;
	if (bBegunPlay && bEligible && bPartsMade && IsInGameWorld())
	{
		if (const USKKBShipTuning* Tuning = GetTuning())
		{
			ApplyVisibility(DrawnFrame, *Tuning);
		}
	}
}

void USKKBExhaustFlameComponent::SetDebugCoverage(const bool bOn)
{
	bDebugCoverage = bOn;
	const float Value = bOn ? 1.f : 0.f;
	for (UMaterialInstanceDynamic* Mid : PieceMids)
	{
		if (Mid)
		{
			Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::DebugCoverage, Value);
		}
	}
	if (RootGlowMid)
	{
		RootGlowMid->SetScalarParameterValue(SKKBExhaustMaterialParams::DebugCoverage, Value);
	}
}

void USKKBExhaustFlameComponent::MakeParts(ASKKBShipPawn& Ship, const USKKBShipTuning& Tuning)
{
	USceneComponent* Point = Ship.GetAttachPoint(ESKKBAttachPoint::ExhaustNozzle);
	if (!Point)
	{
		// Every SKKB ship makes the point in its constructor; a null one only gets this guard.
		return;
	}
	const float UnitsToCm = SKKBExhaustNozzle::UnitsToCm(Tuning.ModelRadiusM);

	// A null material's parts are skipped, with one warning per component lifetime.
	TArray<FString> Missing;
	if (!FlameMaterial)
	{
		Missing.Add(TEXT("FlameMaterial"));
	}
	if (!RootGlowMaterial)
	{
		Missing.Add(TEXT("RootGlowMaterial"));
	}
	if (!NozzleGlowMaterial)
	{
		Missing.Add(TEXT("NozzleGlowMaterial"));
	}
	if (!SparkleMaterial)
	{
		Missing.Add(TEXT("SparkleMaterial"));
	}
	if (Missing.Num() > 0 && !bWarnedMissingMaterials)
	{
		bWarnedMissingMaterials = true;
		UE_LOG(LogSKKBShip, Warning, TEXT("%s: the exhaust materials %s are not set; their parts are skipped"),
			*GetName(), *FString::Join(Missing, TEXT(", ")));
	}

	// The one hidden, non-colliding sphere every part shares, at the nozzle exit: one bounds origin for every part,
	// so the translucent painter's sort sees one distance and the offsets decide the order.
	BoundsParent = NewObject<USphereComponent>(GetOwner(), TEXT("ExhaustBounds"));
	BoundsParent->SetupAttachment(Point);
	BoundsParent->InitSphereRadius(20.f * UnitsToCm);
	BoundsParent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoundsParent->SetGenerateOverlapEvents(false);
	BoundsParent->SetCanEverAffectNavigation(false);
	BoundsParent->SetVisibility(false, false);
	BoundsParent->SetHiddenInGame(true);
	BoundsParent->RegisterComponent();
	BoundsParent->SetRelativeLocation(FVector::ZeroVector);
	BoundsParent->UpdateBounds();
	bPartsMade = true;

	if (FlameMaterial)
	{
		const TArray<int32>& PieceTriangles = SKKBExhaustShape::GetPieceTriangles();
		for (int32 Index = 0; Index < SKKBExhaustShape::PieceCount; ++Index)
		{
			UProceduralMeshComponent* Piece = NewObject<UProceduralMeshComponent>(GetOwner(),
				FName(*FString::Printf(TEXT("ExhaustPiece%d"), Index)));
			Piece->SetupAttachment(BoundsParent);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetGenerateOverlapEvents(false);
			Piece->SetCastShadow(false);
			Piece->bReceivesDecals = false;
			Piece->bUseAttachParentBound = true;
			Piece->TranslucencySortPriority = 0;
			Piece->SetTranslucencySortDistanceOffset(9.5f - PieceRank(Index));
			Piece->RegisterComponent();
			Piece->SetRelativeTransform(FTransform::Identity);
			SKKBExhaustFlameComponentDetail::CreateProceduralSection(*Piece, PieceTriangles,
				SKKBExhaustFlameComponentDetail::PieceVertexCount);
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(FlameMaterial, this);
			Piece->SetMaterial(0, Mid);
			if (Mid)
			{
				Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::DebugCoverage, bDebugCoverage ? 1.f : 0.f);
			}
			PieceComponents.Add(Piece);
			PieceMids.Add(Mid);
		}
		bPieceMidsExposeUnitsToCm = PieceMids.Num() > 0
			&& SetUnitsToCmIfExposed(PieceMids[0], UnitsToCm);
	}

	if (RootGlowMaterial)
	{
		const TArray<int32>& RootTriangles = SKKBExhaustShape::GetRootGlowTriangles();
		RootGlowComponent = NewObject<UProceduralMeshComponent>(GetOwner(), TEXT("ExhaustRootGlow"));
		RootGlowComponent->SetupAttachment(BoundsParent);
		RootGlowComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		RootGlowComponent->SetGenerateOverlapEvents(false);
		RootGlowComponent->SetCastShadow(false);
		RootGlowComponent->bReceivesDecals = false;
		RootGlowComponent->bUseAttachParentBound = true;
		RootGlowComponent->TranslucencySortPriority = 0;
		RootGlowComponent->SetTranslucencySortDistanceOffset(8.5f);
		RootGlowComponent->RegisterComponent();
		RootGlowComponent->SetRelativeTransform(FTransform::Identity);
		SKKBExhaustFlameComponentDetail::CreateProceduralSection(*RootGlowComponent, RootTriangles,
			SKKBExhaustFlameComponentDetail::RootGlowVertexCount);
		RootGlowMid = UMaterialInstanceDynamic::Create(RootGlowMaterial, this);
		RootGlowComponent->SetMaterial(0, RootGlowMid);
		if (RootGlowMid)
		{
			RootGlowMid->SetScalarParameterValue(SKKBExhaustMaterialParams::DebugCoverage, bDebugCoverage ? 1.f : 0.f);
		}
		bRootGlowMidExposesUnitsToCm = RootGlowMid && SetUnitsToCmIfExposed(RootGlowMid, UnitsToCm);
	}

	if (NozzleGlowMaterial)
	{
		NozzleGlowComponent = NewObject<UMaterialBillboardComponent>(GetOwner(), TEXT("ExhaustNozzleGlow"));
		NozzleGlowComponent->SetupAttachment(BoundsParent);
		NozzleGlowComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		NozzleGlowComponent->SetGenerateOverlapEvents(false);
		NozzleGlowComponent->SetCastShadow(false);
		NozzleGlowComponent->bReceivesDecals = false;
		NozzleGlowComponent->bUseAttachParentBound = true;
		NozzleGlowComponent->TranslucencySortPriority = 0;
		NozzleGlowComponent->SetTranslucencySortDistanceOffset(9.5f);
		NozzleGlowComponent->RegisterComponent();
		// Ten centimetres aft of the exit; the point is the exit's centre.
		NozzleGlowComponent->SetRelativeLocation(FVector(-10.0, 0.0, 0.0));
		NozzleGlowMid = UMaterialInstanceDynamic::Create(NozzleGlowMaterial, this);
		LastNozzleGlowHalfCm = NozzleGlowHalfExtentCm(Tuning, UnitsToCm);
		SKKBExhaustFlameComponentDetail::SetBillboardElement(*NozzleGlowComponent, NozzleGlowMid,
			LastNozzleGlowHalfCm);
		bNozzleGlowMidExposesUnitsToCm = NozzleGlowMid && SetUnitsToCmIfExposed(NozzleGlowMid, UnitsToCm);
	}

	if (SparkleMaterial)
	{
		LastSparkleHalfCm = SparkleHalfExtentCm(Tuning, UnitsToCm);
		for (int32 Index = 0; Index < SKKBExhaustShape::SparkleCount; ++Index)
		{
			UMaterialBillboardComponent* Sparkle = NewObject<UMaterialBillboardComponent>(GetOwner(),
				FName(*FString::Printf(TEXT("ExhaustSparkle%d"), Index)));
			Sparkle->SetupAttachment(BoundsParent);
			Sparkle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Sparkle->SetGenerateOverlapEvents(false);
			Sparkle->SetCastShadow(false);
			Sparkle->bReceivesDecals = false;
			Sparkle->bUseAttachParentBound = true;
			Sparkle->TranslucencySortPriority = 0;
			Sparkle->SetTranslucencySortDistanceOffset(9.5f - (15 + Index));
			Sparkle->RegisterComponent();
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(SparkleMaterial, this);
			SKKBExhaustFlameComponentDetail::SetBillboardElement(*Sparkle, Mid, LastSparkleHalfCm);
			SparkleComponents.Add(Sparkle);
			SparkleMids.Add(Mid);
		}
		bSparkleMidsExposeUnitsToCm = SparkleMids.Num() > 0
			&& SetUnitsToCmIfExposed(SparkleMids[0], UnitsToCm);
	}

	LightComponent = NewObject<UPointLightComponent>(GetOwner(), TEXT("ExhaustLight"));
	LightComponent->SetupAttachment(BoundsParent);
	LightComponent->SetMobility(EComponentMobility::Movable);
	LightComponent->SetIntensityUnits(ELightUnits::Candelas);
	LightComponent->SetLightingChannels(false, true, false);
	LightComponent->SetCastShadows(false);
	LightComponent->SetUseInverseSquaredFalloff(true);
	LightComponent->SetIndirectLightingIntensity(0.f);
	LightComponent->SetVolumetricScatteringIntensity(0.f);
	LightComponent->SetIntensity(0.f);
	LastLightRadiusCm = Tuning.ExhaustLightRadius * UnitsToCm;
	LastLightOffsetCm = -0.65f * UnitsToCm;
	LightComponent->SetAttenuationRadius(LastLightRadiusCm);
	LightComponent->bUseAttachParentBound = true;
	LightComponent->RegisterComponent();
	// 0.65 prototype units aft of the exit (the prototype's bounce light).
	LightComponent->SetRelativeLocation(FVector(LastLightOffsetCm, 0.0, 0.0));
	LightComponent->SetVisibility(false);
}

bool USKKBExhaustFlameComponent::SetUnitsToCmIfExposed(UMaterialInstanceDynamic* Mid, const float UnitsToCm)
{
	if (!Mid)
	{
		return false;
	}
	TArray<FMaterialParameterInfo> Infos;
	TArray<FGuid> Ids;
	Mid->GetAllScalarParameterInfo(Infos, Ids);
	for (const FMaterialParameterInfo& Info : Infos)
	{
		if (Info.Name == SKKBExhaustMaterialParams::UnitsToCm)
		{
			Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::UnitsToCm, UnitsToCm);
			return true;
		}
	}
	return false;
}

void USKKBExhaustFlameComponent::UpdateRender(const USKKBShipTuning& Tuning, const float UnitsToCm)
{
	const bool bForce = bForceRebuild;
	bForceRebuild = false;
	const bool bTimeChanged = Levels.MotionTimeS != LastRenderedMotionTimeS;
	// The tuning's identity as well as its version: a same-size, same-version replacement is a different tuning. The
	// weak pointer reads null once the built-from tuning is collected, so a new object in its freed slot still counts.
	const bool bTuningReplaced = LastTuning.Get() != &Tuning;
	const bool bOtherChanged = bForce || bTuningReplaced || Tuning.GetEditVersion() != LastTuningEditVersion
		|| !FMath::IsNearlyEqual(UnitsToCm, LastUnitsToCm, 0.001f);

	bool bUploaded = false;
	if (bTimeChanged || bOtherChanged)
	{
		if (Levels.Step != LastSparkleStep)
		{
			SparkleRoll = SKKBExhaustShape::Roll(Levels.Step);
			LastSparkleStep = Levels.Step;
		}
		FSKKBExhaustRoll Rolled = SKKBExhaustShape::LifecycleRoll(Levels.MotionTimeS);
		for (int32 Index = 0; Index < SKKBExhaustShape::SparkleCount; ++Index)
		{
			Rolled.Sparkles[Index] = SparkleRoll.Sparkles[Index];
		}
		DrawnFrame = SKKBExhaustShape::Scale(Rolled, Levels.Throttle, Levels.Burner, Tuning);
		SKKBExhaustShape::FocusFlare(DrawnFrame, Levels.Burner, Levels.WarpMix, Tuning);
		AppliedTurnBendDeg = Hold.IsSet() ? FVector2f::ZeroVector : TurnBend.GetBendDeg();
		SKKBExhaustShape::ApplyTurnBend(DrawnFrame, AppliedTurnBendDeg);
		bUploaded = RebuildGeometry(DrawnFrame, Tuning, UnitsToCm);
		LastRenderedMotionTimeS = Levels.MotionTimeS;
		LastTuning = &Tuning;
		LastTuningEditVersion = Tuning.GetEditVersion();
		LastUnitsToCm = UnitsToCm;
	}

	Colours = SKKBExhaustColour::Evaluate(Levels.Throttle, Levels.Burner, Levels.AfterburnerMix, Levels.WarpMix,
		Levels.WarpPhase, Tuning);
	const ASKKBShipPawn* Ship = GetShip();
	BoostTint = Ship && Ship->DriftBoost ? Ship->DriftBoost->GetFlameTint() : SKKBDriftBoost::FFlameTint();
	SKKBDriftBoost::ApplyTint(Colours, BoostTint, Tuning.ExhaustWarpSaturation);

	ResizeBillboards(Tuning, UnitsToCm);
	ApplyMaterials(DrawnFrame, Tuning, UnitsToCm);
	ApplyVisibility(DrawnFrame, Tuning);

	// Max: a refresh earlier in the frame may have submitted a mesh, and this later call must not clear that marker.
	// The value is also written every call, because an unwritten frame keeps the previous value.
	CSV_CUSTOM_STAT(SKKBExhaust, ExhaustRebuilt, bUploaded ? 1 : 0, ECsvCustomStatOp::Max);
}

float USKKBExhaustFlameComponent::NozzleGlowHalfExtentCm(const USKKBShipTuning& Tuning, const float UnitsToCm)
{
	// The prototype's Gaussian blob's reach: 2.5 x the blob radius, which is the glow radius times the exit radius.
	return 2.5f * Tuning.ExhaustNozzleGlowRadius * SKKBExhaustNozzle::ProtoOuterExitRadius * UnitsToCm;
}

float USKKBExhaustFlameComponent::SparkleHalfExtentCm(const USKKBShipTuning& Tuning, const float UnitsToCm)
{
	return 0.5f * SKKBExhaustShape::MaxSparkleSizeP(Tuning) * UnitsToCm;
}

void USKKBExhaustFlameComponent::ResizeBillboards(const USKKBShipTuning& Tuning, const float UnitsToCm)
{
	const float NozzleHalf = NozzleGlowHalfExtentCm(Tuning, UnitsToCm);
	if (NozzleGlowComponent && !FMath::IsNearlyEqual(NozzleHalf, LastNozzleGlowHalfCm, 0.01f))
	{
		LastNozzleGlowHalfCm = NozzleHalf;
		SKKBExhaustFlameComponentDetail::SetBillboardElement(*NozzleGlowComponent, NozzleGlowMid, NozzleHalf);
	}
	const float SparkleHalf = SparkleHalfExtentCm(Tuning, UnitsToCm);
	if (!FMath::IsNearlyEqual(SparkleHalf, LastSparkleHalfCm, 0.01f))
	{
		LastSparkleHalfCm = SparkleHalf;
		for (int32 Index = 0; Index < SparkleComponents.Num(); ++Index)
		{
			if (SparkleComponents[Index])
			{
				SKKBExhaustFlameComponentDetail::SetBillboardElement(*SparkleComponents[Index],
					SparkleMids.IsValidIndex(Index) ? SparkleMids[Index].Get() : nullptr, SparkleHalf);
			}
		}
	}
	const float LightRadius = Tuning.ExhaustLightRadius * UnitsToCm;
	if (LightComponent && !FMath::IsNearlyEqual(LightRadius, LastLightRadiusCm, 0.01f))
	{
		LastLightRadiusCm = LightRadius;
		LightComponent->SetAttenuationRadius(LightRadius);
	}
	// The light's offset is in the same units as everything else: a live resize must move it, not only its radius.
	const float LightOffset = -0.65f * UnitsToCm;
	if (LightComponent && !FMath::IsNearlyEqual(LightOffset, LastLightOffsetCm, 0.01f))
	{
		LastLightOffsetCm = LightOffset;
		LightComponent->SetRelativeLocation(FVector(LightOffset, 0.0, 0.0));
	}
}

bool USKKBExhaustFlameComponent::RebuildGeometry(const FSKKBExhaustFrame& Frame, const USKKBShipTuning& Tuning,
	const float UnitsToCm)
{
	const TArray<int32>& PieceTriangles = SKKBExhaustShape::GetPieceTriangles(); // the static list, once, on this thread
	FSKKBExhaustMeshData PieceMeshes[SKKBExhaustShape::PieceCount];
	bool bBuildPiece[SKKBExhaustShape::PieceCount] = {};
	bool bAnyPiece = false;
	for (int32 Index = 0; Index < SKKBExhaustShape::PieceCount; ++Index)
	{
		bBuildPiece[Index] = Frame.Pieces[Index].bVisible && PieceComponents.IsValidIndex(Index)
			&& PieceComponents[Index] && PieceMids.IsValidIndex(Index) && PieceMids[Index];
		bAnyPiece |= bBuildPiece[Index];
	}
	const bool bBuildRoot = Frame.bRootGlowVisible && RootGlowComponent && RootGlowMid;
	const bool bHasWork = bAnyPiece || bBuildRoot;
	FSKKBExhaustMeshData RootMesh;
	bool bUploaded = false;

	// An empty pass (a rest frame) submits nothing, so it must not time or mark a rebuild.
	if (bHasWork)
	{
		{
			CSV_SCOPED_TIMING_STAT(SKKBExhaust, ExhaustBuild);
			SCOPE_CYCLE_COUNTER(STAT_SKKBExhaust_Build);
			ParallelFor(SKKBExhaustShape::PieceCount, [&PieceMeshes, &bBuildPiece, &Frame, UnitsToCm](const int32 Index)
			{
				if (bBuildPiece[Index])
				{
					SKKBExhaustShape::BuildPiece(Frame.Pieces[Index], UnitsToCm, PieceMeshes[Index]);
				}
			});
			if (bBuildRoot)
			{
				SKKBExhaustShape::BuildRootGlow(Frame, UnitsToCm, RootMesh);
			}
		}
	}

	// Use the original double offsets for straight geometry so captures keep the same transforms.
	const bool bBent = !AppliedTurnBendDeg.IsZero();
	for (int32 Index = 0; Index < SKKBExhaustShape::SparkleCount; ++Index)
	{
		if (!SparkleComponents.IsValidIndex(Index) || !SparkleComponents[Index])
		{
			continue;
		}
		const FSKKBExhaustRolledSparkle& Sparkle = SparkleRoll.Sparkles[Index];
		const FVector3d Offset = bBent ? FVector3d(Frame.SparkleOffsetP[Index]) : FVector3d(Sparkle.X, Sparkle.Y, Sparkle.Z);
		SparkleComponents[Index]->SetRelativeLocation(SKKBExhaustShape::ToUe(Offset, UnitsToCm));
	}

	// The parents' bounds must already cover this frame's geometry when the child meshes are submitted, so the shared
	// sphere and the sparkles' reach are updated after the CPU build and before the uploads.
	GrowBounds(Tuning, UnitsToCm, PieceMeshes, bBuildRoot ? &RootMesh : nullptr);

	if (bHasWork)
	{
		{
			CSV_SCOPED_TIMING_STAT(SKKBExhaust, ExhaustUpload);
			SCOPE_CYCLE_COUNTER(STAT_SKKBExhaust_Upload);
			for (int32 Index = 0; Index < SKKBExhaustShape::PieceCount; ++Index)
			{
				if (bBuildPiece[Index])
				{
					SKKBExhaustFlameComponentDetail::UploadMeshSection(*PieceComponents[Index], PieceMeshes[Index]);
					++RebuildCount;
				}
			}
			if (bBuildRoot)
			{
				SKKBExhaustFlameComponentDetail::UploadMeshSection(*RootGlowComponent, RootMesh);
				++RebuildCount;
			}
			bUploaded = true;
		}
	}

	return bUploaded;
}

void USKKBExhaustFlameComponent::GrowBounds(const USKKBShipTuning& Tuning,
	const float UnitsToCm, const FSKKBExhaustMeshData* PieceMeshes, const FSKKBExhaustMeshData* RootGlowMesh)
{
	if (!BoundsParent)
	{
		return;
	}

	// Every reach is a distance from the shared origin (the nozzle exit), in the bounds parent's own frame.
	float Reach = 20.f * UnitsToCm;
	const auto IncludePosition = [&Reach](const FVector& Position)
	{
		Reach = FMath::Max(Reach, static_cast<float>(Position.Size()));
	};
	for (int32 Index = 0; Index < SKKBExhaustShape::PieceCount; ++Index)
	{
		if (PieceMeshes)
		{
			for (const FVector& Position : PieceMeshes[Index].Positions)
			{
				IncludePosition(Position);
			}
		}
	}
	if (RootGlowMesh)
	{
		for (const FVector& Position : RootGlowMesh->Positions)
		{
			IncludePosition(Position);
		}
	}
	const float NozzleHalf = NozzleGlowHalfExtentCm(Tuning, UnitsToCm);
	// The billboard's centre is 10 cm aft of the exit; its quad's half diagonal reaches out from there.
	Reach = FMath::Max(Reach, 10.0f + FMath::Sqrt(2.f) * NozzleHalf);
	const float SparkleHalf = SparkleHalfExtentCm(Tuning, UnitsToCm);
	for (const TObjectPtr<UMaterialBillboardComponent>& Sparkle : SparkleComponents)
	{
		if (Sparkle)
		{
			const FVector Offset = Sparkle->GetRelativeLocation();
			Reach = FMath::Max(Reach, static_cast<float>(Offset.Size()) + FMath::Sqrt(2.f) * SparkleHalf);
		}
	}

	const float CurrentRadius = BoundsParent->GetUnscaledSphereRadius();
	if (Reach > CurrentRadius)
	{
		// Grow only, with 10% margin; the parent's bounds update first, then every child copies them (a child copies
		// its attach parent's bounds only when its own bounds update).
		BoundsParent->SetSphereRadius(1.1f * Reach, false);
		BoundsParent->UpdateBounds();
		TArray<USceneComponent*> Children;
		Children.Add(RootGlowComponent);
		Children.Add(NozzleGlowComponent);
		for (const TObjectPtr<UProceduralMeshComponent>& Piece : PieceComponents)
		{
			Children.Add(Piece);
		}
		for (const TObjectPtr<UMaterialBillboardComponent>& Sparkle : SparkleComponents)
		{
			Children.Add(Sparkle);
		}
		Children.Add(LightComponent);
		for (USceneComponent* Child : Children)
		{
			if (Child)
			{
				Child->UpdateBounds();
				Child->MarkRenderTransformDirty();
			}
		}
	}
}

void USKKBExhaustFlameComponent::ApplyMaterials(const FSKKBExhaustFrame& Frame, const USKKBShipTuning& Tuning,
	const float UnitsToCm)
{
	for (int32 Index = 0; Index < PieceMids.Num(); ++Index)
	{
		UMaterialInstanceDynamic* Mid = PieceMids[Index];
		if (!Mid)
		{
			continue;
		}
		const FSKKBExhaustPiece& Piece = Frame.Pieces[Index];
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::IsCentral, Piece.IsCentral);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::Seed, Piece.Seed);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::SkirtIndex, Piece.SkirtIndex);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::TeethAmp, Piece.TeethAmp);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::PieceFade, Piece.PieceFade);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::Intensity, Piece.Intensity);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::ThickWhiteThresh, Tuning.ExhaustThickWhiteThresh);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::EdgeSoftness, Tuning.ExhaustEdgeSoftness);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::TailOpacity, Tuning.ExhaustTailOpacity);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::WarpMix, Levels.WarpMix);
		// The shader skips the rainbow below WarpMix 0, so a phase written every frame would only send a render-thread
		// parameter update; the first frame with a positive mix writes it before the shader reads it.
		if (Levels.WarpMix > 0.f)
		{
			Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::WarpPhase, Levels.WarpPhase);
		}
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::WarpBandFreq, Tuning.ExhaustWarpBandFreq);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::WarpSaturation, Tuning.ExhaustWarpSaturation);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::AfterburnerMix, Levels.AfterburnerMix);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::PacketStart,
			Piece.Packet.IsSet() ? static_cast<float>(Piece.Packet->Start) : 0.f);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::PacketEnd,
			Piece.Packet.IsSet() ? static_cast<float>(Piece.Packet->End) : 1.f);
		Mid->SetVectorParameterValue(SKKBExhaustMaterialParams::CoreColour, Colours.Core);
		Mid->SetVectorParameterValue(SKKBExhaustMaterialParams::TeethColour, Colours.Teeth);
		Mid->SetVectorParameterValue(SKKBExhaustMaterialParams::DeepColour, Colours.Deep);
		// The shader skips the tint at weight 0, so the other values are written only while it shows.
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::BoostWeight, BoostTint.Weight);
		if (BoostTint.Weight > 0.f)
		{
			Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::BoostAge, BoostTint.AgeFrames);
			Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::BoostLevel, static_cast<float>(BoostTint.Level));
			Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::BoostHighlight, BoostTint.Highlight);
			Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::BoostRedRoot, BoostTint.RedRoot);
			Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::BoostRainbowStart, BoostTint.RainbowStart);
			Mid->SetVectorParameterValue(SKKBExhaustMaterialParams::BoostBody, BoostTint.Body);
			Mid->SetVectorParameterValue(SKKBExhaustMaterialParams::BoostEdge, BoostTint.Edge);
			Mid->SetVectorParameterValue(SKKBExhaustMaterialParams::BoostRed, BoostTint.Red);
		}
		if (bPieceMidsExposeUnitsToCm)
		{
			Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::UnitsToCm, UnitsToCm);
		}
	}

	if (RootGlowMid)
	{
		RootGlowMid->SetScalarParameterValue(SKKBExhaustMaterialParams::Power, Frame.RootGlowPower);
		RootGlowMid->SetVectorParameterValue(SKKBExhaustMaterialParams::CoreColour, Colours.RootCore);
		RootGlowMid->SetVectorParameterValue(SKKBExhaustMaterialParams::RimColour, Colours.RootRim);
		if (bRootGlowMidExposesUnitsToCm)
		{
			RootGlowMid->SetScalarParameterValue(SKKBExhaustMaterialParams::UnitsToCm, UnitsToCm);
		}
	}

	if (NozzleGlowMid)
	{
		NozzleGlowMid->SetVectorParameterValue(SKKBExhaustMaterialParams::Colour, Colours.NozzleTint);
		NozzleGlowMid->SetScalarParameterValue(SKKBExhaustMaterialParams::Strength,
			Tuning.ExhaustNozzleGlowStrength * Levels.EffLevel() * Levels.OffFade());
		if (bNozzleGlowMidExposesUnitsToCm)
		{
			NozzleGlowMid->SetScalarParameterValue(SKKBExhaustMaterialParams::UnitsToCm, UnitsToCm);
		}
	}

	const float MaxSparkleSize = FMath::Max(1e-4f, SKKBExhaustShape::MaxSparkleSizeP(Tuning));
	for (int32 Index = 0; Index < SparkleMids.Num(); ++Index)
	{
		UMaterialInstanceDynamic* Mid = SparkleMids[Index];
		if (!Mid)
		{
			continue;
		}
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::Size, Frame.SparkleSizeP[Index] / MaxSparkleSize);
		Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::Alpha, Frame.SparkleAlpha[Index]);
		Mid->SetVectorParameterValue(SKKBExhaustMaterialParams::Colour, Colours.Sparkle[Index]);
		if (bSparkleMidsExposeUnitsToCm)
		{
			Mid->SetScalarParameterValue(SKKBExhaustMaterialParams::UnitsToCm, UnitsToCm);
		}
	}
}

void USKKBExhaustFlameComponent::ApplyVisibility(const FSKKBExhaustFrame& Frame, const USKKBShipTuning& Tuning)
{
	const bool bFlameMask = (CaptureMask & 1) != 0;
	for (int32 Index = 0; Index < PieceComponents.Num(); ++Index)
	{
		if (PieceComponents[Index])
		{
			PieceComponents[Index]->SetVisibility(bFlameMask && Frame.Pieces[Index].bVisible, false);
		}
	}
	if (RootGlowComponent)
	{
		RootGlowComponent->SetVisibility(bFlameMask && Frame.bRootGlowVisible, false);
	}

	// The nozzle glow hides below the prototype's visibility threshold; its strength is folded on the CPU.
	const float Strength = Tuning.ExhaustNozzleGlowStrength * Levels.EffLevel() * Levels.OffFade();
	if (NozzleGlowComponent)
	{
		NozzleGlowComponent->SetVisibility(((CaptureMask & 2) != 0) && Strength > 0.002f, false);
	}
	for (int32 Index = 0; Index < SparkleComponents.Num(); ++Index)
	{
		if (SparkleComponents[Index])
		{
			SparkleComponents[Index]->SetVisibility(((CaptureMask & 4) != 0) && Frame.bSparkleVisible[Index], false);
		}
	}

	const float LightIntensity = Tuning.ExhaustLightIntensity * Levels.EffLevel();
	if (LightComponent)
	{
		LightComponent->SetIntensity(LightIntensity);
		// The evaluator returns linear RGB; the light stores sRGB bytes, so let the setter encode them.
		LightComponent->SetLightColor(Colours.Light);
		LightComponent->SetVisibility(((CaptureMask & 8) != 0) && LightIntensity > 0.f, false);
	}
}

void USKKBExhaustFlameComponent::HideAllParts()
{
	for (const TObjectPtr<UProceduralMeshComponent>& Piece : PieceComponents)
	{
		if (Piece)
		{
			Piece->SetVisibility(false, false);
		}
	}
	if (RootGlowComponent)
	{
		RootGlowComponent->SetVisibility(false, false);
	}
	if (NozzleGlowComponent)
	{
		NozzleGlowComponent->SetVisibility(false, false);
	}
	for (const TObjectPtr<UMaterialBillboardComponent>& Sparkle : SparkleComponents)
	{
		if (Sparkle)
		{
			Sparkle->SetVisibility(false, false);
		}
	}
	if (LightComponent)
	{
		LightComponent->SetIntensity(0.f);
		LightComponent->SetVisibility(false, false);
	}
}

void USKKBExhaustFlameComponent::WriteThruster(const USKKBShipTuning& Tuning)
{
	ASKKBShipPawn* Ship = GetShip();
	if (!Ship || !Ship->Glow)
	{
		return;
	}
	// Looked up on every write: a hull swap rebuilds the glow's instances.
	UMaterialInstanceDynamic* Thruster = Ship->Glow->GetGlowMaterial(SKKBExhaustFlameComponentDetail::ThrusterSlot);
	if (!Thruster)
	{
		return;
	}
	// Exact compare: the drive's ramps clamp to exactly 0, and any level above 0 must already leave the preheat.
	if (Levels.Throttle == 0.f && Levels.Burner == 0.f && Levels.WarpMix == 0.f)
	{
		const double PeriodS = FMath::Max(0.1f, Tuning.ExhaustThrusterPreheatPeriodS);
		const float Pulse = static_cast<float>(0.5 - 0.5 * FMath::Cos(UE_DOUBLE_TWO_PI * Levels.MotionTimeS / PeriodS));
		Thruster->SetScalarParameterValue(SKKBShipGlow::IntensityParam,
			FMath::Lerp(Tuning.ExhaustThrusterPreheatIntensityMin, Tuning.ExhaustThrusterPreheatIntensityMax, Pulse));
		Thruster->SetVectorParameterValue(
			SKKBExhaustFlameComponentDetail::ThrusterColourParam, Tuning.ExhaustThrusterPreheatColour);
		return;
	}
	const float Intensity = FMath::Lerp(
		FMath::Lerp(Tuning.ExhaustThrusterIdleIntensity, Tuning.GlowThrusterIntensity, Levels.Throttle),
		Tuning.ExhaustThrusterBurnerIntensity, Levels.Burner);
	Thruster->SetScalarParameterValue(SKKBShipGlow::IntensityParam, Intensity);
	Thruster->SetVectorParameterValue(SKKBExhaustFlameComponentDetail::ThrusterColourParam,
		FMath::Lerp(Tuning.ExhaustThrusterIdleColour, Colours.Thruster, Levels.OffFade()));
}

#if !UE_BUILD_SHIPPING
namespace SKKBExhaustConsoleDetail
{
	/** Runs Call on every SKKB ship's exhaust component in World. */
	void ForEachExhaust(UWorld* World, TFunctionRef<void(USKKBExhaustFlameComponent&)> Call)
	{
		if (!World)
		{
			return;
		}
		for (TActorIterator<ASKKBShipPawn> It(World); It; ++It)
		{
			if (It->Exhaust)
			{
				Call(*It->Exhaust);
			}
		}
	}

	void Hold(const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() == 1 && Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase))
		{
			ForEachExhaust(World, [](USKKBExhaustFlameComponent& Exhaust)
			{
				Exhaust.SetHold(TOptional<FSKKBExhaustLevels>());
			});
			return;
		}
		if (Args.Num() != 7)
		{
			UE_LOG(LogSKKBShip, Warning,
				TEXT("usage: skkb.Exhaust.Hold <step> <throttle> <burner> <afterburnerMix> <warpMix> <warpPhase> <motionTimeS> | off"));
			return;
		}
		FSKKBExhaustLevels Held;
		Held.Step = static_cast<uint32>(FMath::Max(0, FCString::Atoi(*Args[0])));
		Held.Throttle = FMath::Clamp(FCString::Atof(*Args[1]), 0.f, 1.f);
		Held.Burner = FMath::Clamp(FCString::Atof(*Args[2]), 0.f, 1.f);
		Held.AfterburnerMix = FMath::Clamp(FCString::Atof(*Args[3]), 0.f, 1.f);
		Held.WarpMix = FMath::Clamp(FCString::Atof(*Args[4]), 0.f, 1.f);
		Held.WarpPhase = FCString::Atof(*Args[5]);
		Held.MotionTimeS = FMath::Max(0.0, FCString::Atod(*Args[6]));
		const TOptional<FSKKBExhaustLevels> NewHold(Held);
		ForEachExhaust(World, [&NewHold](USKKBExhaustFlameComponent& Exhaust)
		{
			Exhaust.SetHold(NewHold);
		});
	}

	void CaptureParts(const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() != 1)
		{
			UE_LOG(LogSKKBShip, Warning, TEXT("usage: skkb.Exhaust.CaptureParts <mask> (1 flame, 2 nozzle, 4 sparkles, 8 light)"));
			return;
		}
		const int32 Mask = FCString::Atoi(*Args[0]);
		ForEachExhaust(World, [Mask](USKKBExhaustFlameComponent& Exhaust)
		{
			Exhaust.SetCaptureParts(Mask);
		});
	}

	void Coverage(const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() != 1)
		{
			UE_LOG(LogSKKBShip, Warning, TEXT("usage: skkb.Exhaust.Coverage 1|0"));
			return;
		}
		const bool bOn = FCString::Atoi(*Args[0]) != 0;
		ForEachExhaust(World, [bOn](USKKBExhaustFlameComponent& Exhaust)
		{
			Exhaust.SetDebugCoverage(bOn);
		});
	}

	FAutoConsoleCommandWithWorldAndArgs ConsoleHold(TEXT("skkb.Exhaust.Hold"),
		TEXT("Holds the exhaust at a step, levels and motion time for captures: <step> <throttle> <burner> <afterburnerMix> <warpMix> <warpPhase> <motionTimeS>, or off."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Hold));
	FAutoConsoleCommandWithWorldAndArgs ConsoleCaptureParts(TEXT("skkb.Exhaust.CaptureParts"),
		TEXT("Shows only the masked exhaust parts: 1 flame pieces and root glow, 2 nozzle glow, 4 sparkles, 8 light."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CaptureParts));
	FAutoConsoleCommandWithWorldAndArgs ConsoleCoverage(TEXT("skkb.Exhaust.Coverage"),
		TEXT("1: draws the exhaust pieces and root glow white with their alpha unchanged (the PIE geometry check)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Coverage));

	/** The engine keeps the task graph's worker count in C++ only; the cost report reads it through this CVar. */
	TAutoConsoleVariable<int32> CVarTaskWorkers(TEXT("skkb.Exhaust.TaskWorkers"), 0,
		TEXT("Filled by skkb.Exhaust.ReportWorkers: UE's task worker thread count."), ECVF_Default);

	void ReportWorkers(const TArray<FString>& Args, UWorld* World)
	{
		const int32 Workers = static_cast<int32>(LowLevelTasks::FScheduler::Get().GetNumWorkers());
		CVarTaskWorkers->Set(Workers);
		UE_LOG(LogSKKBShip, Display, TEXT("SKKBExhaust: %d task worker threads"), Workers);
	}

	FAutoConsoleCommandWithWorldAndArgs ConsoleReportWorkers(TEXT("skkb.Exhaust.ReportWorkers"),
		TEXT("Records UE's task worker thread count in skkb.Exhaust.TaskWorkers for the cost report."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ReportWorkers));
}
#endif // !UE_BUILD_SHIPPING

#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Ship/Exhaust/SKKBExhaustNozzle.h"
#include "Ship/SKKBShipAttachPoints.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"

#if WITH_EDITOR
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBExhaustNozzleSpec, "SKKB.Ship.Exhaust.Nozzle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** The temp tunings this test made; AfterEach discards them. */
	FSKKBShipTempTunings TempTunings;

	/** A USKKBShipTuning asset in /Temp, never the designers' asset. */
	USKKBShipTuning* MakeTuning()
	{
		return TempTunings.Make(TEXT("ExhaustNozzleTuning"));
	}

	/** BP_SKKBShip spawned in a throwaway game world, flying a temp tuning at RadiusM (the rest are class defaults). */
	ASKKBShipPawn* SpawnShip(float RadiusM, UWorld*& OutWorld);

#if WITH_EDITOR
	/**
	 * Measures the hull's M_Thruster polygon group through the ship's own hull component, in the ship's frame (cm) at the
	 * size the ship is tuned to: the area-weighted plate centre, the plate diameter (the mean of the plate's full extents
	 * along ship Y and Z) and the exit centre, ProtoPlateToExit prototype units aft of the plate centre. False, with the
	 * reason, when the hull, its mesh description or the M_Thruster slot is missing.
	 */
	bool MeasureThrusterPlate(const ASKKBShipPawn* Ship, FVector& OutPlateCentreCm, float& OutDiameterCm,
		FVector& OutExitCentreCm)
	{
		UStaticMeshComponent* HullComponent = Ship ? Ship->GetShipModel() : nullptr;
		UStaticMesh* HullMesh = HullComponent ? HullComponent->GetStaticMesh() : nullptr;
		if (!TestNotNull(TEXT("the scout's hull component and its mesh"), HullMesh))
		{
			return false;
		}
		const FMeshDescription* PlateDescription = HullMesh->GetMeshDescription(0);
		if (!TestNotNull(TEXT("the scout hull's mesh description (LOD 0)"), PlateDescription))
		{
			return false;
		}

		// The plate is the triangles whose polygon group carries the M_Thruster imported material slot name
		// (StaticMeshAttributes.h:119-120). The attribute is fetched by its name and the triangles are walked through
		// header-inline accessors: the exported MeshAttribute constant and the polygon-group index both live in modules
		// this module does not link.
		const FName ImportedSlotName(TEXT("ImportedMaterialSlotName"));
		if (!TestTrue(TEXT("the hull's mesh description names its imported material slots"),
			PlateDescription->PolygonGroupAttributes().HasAttribute(ImportedSlotName)))
		{
			return false;
		}
		const TPolygonGroupAttributesConstRef<FName> SlotNames =
			PlateDescription->PolygonGroupAttributes().GetAttributesRef<FName>(ImportedSlotName);
		const FName ThrusterSlot(TEXT("M_Thruster"));

		// The hull's mesh is in its own frame: the hull component carries it into the ship's frame, where the attach
		// point table lives.
		const FTransform HullToShip = HullComponent->GetRelativeTransform();
		FVector WeightedCentre = FVector::ZeroVector;
		double TotalArea = 0.0;
		FBox PlateBounds(ForceInit);
		bool bFoundPlate = false;
		for (const FTriangleID TriangleID : PlateDescription->Triangles().GetElementIDs())
		{
			if (SlotNames[PlateDescription->GetTrianglePolygonGroup(TriangleID)] != ThrusterSlot)
			{
				continue;
			}
			bFoundPlate = true;
			const TArrayView<const FVertexID> VertexIDs = PlateDescription->GetTriangleVertices(TriangleID);
			const FVector A = HullToShip.TransformPosition(FVector(PlateDescription->GetVertexPosition(VertexIDs[0])));
			const FVector B = HullToShip.TransformPosition(FVector(PlateDescription->GetVertexPosition(VertexIDs[1])));
			const FVector C = HullToShip.TransformPosition(FVector(PlateDescription->GetVertexPosition(VertexIDs[2])));
			const double Area = 0.5 * FVector::CrossProduct(B - A, C - A).Size();
			WeightedCentre += (A + B + C) / 3.0 * Area;
			TotalArea += Area;
			PlateBounds += A;
			PlateBounds += B;
			PlateBounds += C;
		}
		if (!TestTrue(TEXT("the scout hull has M_Thruster triangles"), bFoundPlate)
			|| !TestTrue(TEXT("the M_Thruster plate has area"), TotalArea > 0.0))
		{
			return false;
		}

		OutPlateCentreCm = WeightedCentre / TotalArea;
		// GetExtent() gives half-extents: their Y and Z sum is the mean of the plate's full widths along ship Y and Z.
		const FVector HalfExtent = PlateBounds.GetExtent();
		OutDiameterCm = static_cast<float>(HalfExtent.Y + HalfExtent.Z);
		OutExitCentreCm = OutPlateCentreCm
			- FVector(SKKBExhaustNozzle::ProtoPlateToExit * OutDiameterCm / SKKBExhaustNozzle::ProtoPlateDiameter, 0.0, 0.0);

		AddInfo(FString::Printf(
			TEXT("M_Thruster plate: centre (%.6f, %.6f, %.6f) cm, diameter %.6f cm (%.6f cm per prototype unit), exit centre (%.6f, %.6f, %.6f) cm"),
			OutPlateCentreCm.X, OutPlateCentreCm.Y, OutPlateCentreCm.Z, OutDiameterCm,
			OutDiameterCm / SKKBExhaustNozzle::ProtoPlateDiameter,
			OutExitCentreCm.X, OutExitCentreCm.Y, OutExitCentreCm.Z));
		return true;
	}
#endif

END_DEFINE_SPEC(FSKKBExhaustNozzleSpec)

ASKKBShipPawn* FSKKBExhaustNozzleSpec::SpawnShip(const float RadiusM, UWorld*& OutWorld)
{
	OutWorld = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("test world"), OutWorld))
	{
		return nullptr;
	}
	UClass* ShipClass = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
	if (!TestNotNull(TEXT("BP_SKKBShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
	{
		return nullptr;
	}
	ASKKBShipPawn* Ship = OutWorld->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
	if (!TestNotNull(TEXT("a BP_SKKBShip instance"), Ship))
	{
		return nullptr;
	}
	USKKBShipTuning* Tuning = MakeTuning();
	if (!TestNotNull(TEXT("a temp tuning"), Tuning))
	{
		return nullptr;
	}
	Tuning->ModelRadiusM = RadiusM;
	Tuning->NotifyEdited();
	SetShipTuning(Ship, Tuning);
	Ship->ApplyShipTuning();
	return Ship;
}

void FSKKBExhaustNozzleSpec::Define()
{
	AfterEach([this]()
	{
		TempTunings.DiscardAll();
	});

#if WITH_EDITOR
	It("sits on the M_Thruster plate's exit, 0.26 units aft", [this]()
	{
		UWorld* World = nullptr;
		ASKKBShipPawn* Ship = SpawnShip(SKKBExhaustNozzle::MeasuredAtModelRadiusM, World);
		FVector PlateCentreCm = FVector::ZeroVector;
		float DiameterCm = 0.f;
		FVector ExitCentreCm = FVector::ZeroVector;
		if (TestNotNull(TEXT("a BP_SKKBShip at the measured size"), Ship)
			&& MeasureThrusterPlate(Ship, PlateCentreCm, DiameterCm, ExitCentreCm))
		{
			const FVector Point = Ship->ComputeAttachPointLocation(ESKKBAttachPoint::ExhaustNozzle);
			// The table's row is metres from the model's tail, the anchor's place in the ship's frame.
			const FBox ModelBox = Ship->GetModelBox();
			const FVector OffsetM = (ExitCentreCm - FVector(ModelBox.Min.X, 0.0, 0.0)) / 100.0;
			const double DistanceCm = FVector::Dist(Point, ExitCentreCm);
			AddInfo(FString::Printf(TEXT("the exhaust point is %s cm, %.6f cm from the measured exit centre; row offset FVector(%.6f, %.6f, %.6f)"),
				*Point.ToString(), DistanceCm, OffsetM.X, OffsetM.Y, OffsetM.Z));
			TestTrue(*FString::Printf(TEXT("the exhaust point %s is within 1 cm of the plate's exit at %s (%.6f cm)"),
				*Point.ToString(), *ExitCentreCm.ToString(), DistanceCm), DistanceCm <= 1.0);
		}
		if (World)
		{
			World->DestroyWorld(false);
		}
	});

	It("scales the prototype to the plate", [this]()
	{
		UWorld* World = nullptr;
		ASKKBShipPawn* Ship = SpawnShip(SKKBExhaustNozzle::MeasuredAtModelRadiusM, World);
		FVector PlateCentreCm = FVector::ZeroVector;
		float DiameterCm = 0.f;
		FVector ExitCentreCm = FVector::ZeroVector;
		if (TestNotNull(TEXT("a BP_SKKBShip at the measured size"), Ship)
			&& MeasureThrusterPlate(Ship, PlateCentreCm, DiameterCm, ExitCentreCm))
		{
			const double MeasuredUnitsToCm = DiameterCm / SKKBExhaustNozzle::ProtoPlateDiameter;
			TestTrue(*FString::Printf(TEXT("the plate measures %.6f cm per prototype unit; the constant is %.6f"),
				MeasuredUnitsToCm, SKKBExhaustNozzle::UnitsToCmAtMeasured),
				FMath::Abs(MeasuredUnitsToCm - SKKBExhaustNozzle::UnitsToCmAtMeasured)
					<= 0.01 * SKKBExhaustNozzle::UnitsToCmAtMeasured);

			// The prototype's own scaling: its raw GLB is 3.675 times the game ship (PORTING-H.md section 1). This is
			// only a gross-error guard: the remade UE nozzle is about 3.8% smaller in mean diameter than the prototype
			// GLB's (one axis 7.6% narrower), so the measured scale sits about 5.7% below 27.21 by design. The bound
			// catches a unit mistake or a different hull, not the remake's deliberate difference.
			constexpr double PrototypeUnitsToCm = 100.0 / 3.675;
			TestTrue(*FString::Printf(TEXT("the measured scale %.6f is within 10%% of the prototype's %.6f"),
				SKKBExhaustNozzle::UnitsToCmAtMeasured, PrototypeUnitsToCm),
				FMath::Abs(SKKBExhaustNozzle::UnitsToCmAtMeasured - PrototypeUnitsToCm) <= 0.10 * PrototypeUnitsToCm);
		}
		if (World)
		{
			World->DestroyWorld(false);
		}
	});
#endif

	It("follows ModelRadiusM", [this]()
	{
		TestTrue(TEXT("5.2 m is exactly twice 2.6 m"),
			SKKBExhaustNozzle::UnitsToCm(5.2f) == 2.0f * SKKBExhaustNozzle::UnitsToCm(2.6f));
		TestTrue(TEXT("2.6 m is exactly the measured size"),
			SKKBExhaustNozzle::UnitsToCm(2.6f) == SKKBExhaustNozzle::UnitsToCmAtMeasured);
	});

	It("hangs on the visual root", [this]()
	{
		TestEqual(TEXT("the exhaust nozzle's parent"), SKKBAttachPoints::GetParent(ESKKBAttachPoint::ExhaustNozzle),
			ESKKBAttachParent::Visual);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

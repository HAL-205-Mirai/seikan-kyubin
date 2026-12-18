#include "Misc/AutomationTest.h"

#include "Components/MaterialBillboardComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/Scene.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "Expressway/Tests/SKKBExpresswayTestWorld.h"
#include "FlightInput.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Ship/Exhaust/SKKBExhaustFlameComponent.h"
#include "Ship/Exhaust/SKKBExhaustMaterialParams.h"
#include "Ship/Exhaust/SKKBExhaustNozzle.h"
#include "Ship/Exhaust/SKKBExhaustShape.h"
#include "Ship/Exhaust/Tests/SKKBExhaustTestTuning.h"
#include "Ship/Exhaust/Tests/Golden/SKKBExhaustGoldenShape.h"
#include "Ship/Exhaust/Tests/SKKBExhaustTestLogCapture.h"
#include "Ship/SKKBShipGlowComponent.h"
#include "Ship/SKKBShipLog.h"
#include "Ship/SKKBShipModelMotionComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBExhaustComponentSpecDetail
{
	/** The hull's slot that makes a ship eligible (the scout import, #51). */
	const FName ThrusterSlot(TEXT("M_Thruster"));

	/** The thruster material parameter the exhaust writes its colour into. */
	const FName ColourParam(TEXT("Color"));

	/** The prototype's draw ranks of pieces 1..12, then the central clump: Global Constraints, "Draw order". */
	constexpr int32 PieceRankTable[13] = { 2, 12, 13, 14, 9, 10, 11, 3, 4, 5, 6, 7, 8 };

	/** The thruster source's slot name must survive a MID's parameter reads; the mesh slot name is what glow finds. */
	UMaterialInstanceConstant* MakeSource(UMaterialInterface* Parent, const TCHAR* Name, int32& Counter,
		TArray<UMaterialInstanceConstant*>& Keep)
	{
		UMaterialInstanceConstant* Source = NewObject<UMaterialInstanceConstant>(GetTransientPackage(),
			FName(*FString::Printf(TEXT("SKKBExhaustComponentSource%d_%s"), ++Counter, Name)));
		if (Source)
		{
			Source->Parent = Parent;
			Keep.Add(Source);
		}
		return Source;
	}

	/** Adds a socket at Location (cm, Mesh's own frame) to a mesh copy. */
	void AddSocket(UStaticMesh* Mesh, const FName Name, const FVector& Location)
	{
		if (!Mesh)
		{
			return;
		}
		UStaticMeshSocket* Socket = NewObject<UStaticMeshSocket>(Mesh);
		Socket->SocketName = Name;
		Socket->RelativeLocation = Location;
		Mesh->AddSocket(Socket);
	}

	/** The sockets the model's parts hang on, so a swapped hull logs no missing-socket warning. */
	void AddPartSockets(UStaticMesh* Hull)
	{
		AddSocket(Hull, ASKKBShipPawn::WingLeft, FVector(50.0, 0.0, 0.0));
		AddSocket(Hull, ASKKBShipPawn::WingRight, FVector(-50.0, 0.0, 0.0));
		AddSocket(Hull, ASKKBShipPawn::DishBase, FVector(0.0, 0.0, 50.0));
	}

	/** True when Tick lists Prerequisite among its prerequisites. */
	bool HasPrerequisite(const FTickFunction& Tick, const FTickFunction& Prerequisite)
	{
		return Tick.GetPrerequisites().ContainsByPredicate([&Prerequisite](const FTickPrerequisite& Entry)
		{
			return Entry.PrerequisiteTickFunction == &Prerequisite;
		});
	}

	/** A linear colour's RGB within Tolerance of each other. */
	bool ColoursNear(const FLinearColor& A, const FLinearColor& B, const float Tolerance)
	{
		return FMath::IsNearlyEqual(A.R, B.R, Tolerance) && FMath::IsNearlyEqual(A.G, B.G, Tolerance)
			&& FMath::IsNearlyEqual(A.B, B.B, Tolerance);
	}

	/** A world point at the actor's tube middle, SideCm across it in the slide's Right direction (the rider spec's). */
	FVector BesideTubePointCm(const ASKKBExpressway* Expressway, const double SideCm)
	{
		if (!Expressway)
		{
			return FVector::ZeroVector;
		}
		const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
		const FVector SegmentCm = Shape.GateBCm - Shape.GateACm;
		FVector Up;
		FVector Right;
		SKKBExpresswayMath::SlideFrame(SegmentCm.GetSafeNormal(), Up, Right);
		return Shape.GateACm + SegmentCm * 0.5 + Right * SideCm;
	}

	/** The section's X extent: the flame runs toward -X (aft), so the tip's travel is the whole span. */
	float SectionExtentX(const FProcMeshSection& Section)
	{
		float MinX = TNumericLimits<float>::Max();
		float MaxX = -TNumericLimits<float>::Max();
		for (const FProcMeshVertex& Vertex : Section.ProcVertexBuffer)
		{
			MinX = FMath::Min(MinX, static_cast<float>(Vertex.Position.X));
			MaxX = FMath::Max(MaxX, static_cast<float>(Vertex.Position.X));
		}
		return MaxX - MinX;
	}
}

BEGIN_DEFINE_SPEC(FSKKBExhaustComponentSpec, "SKKB.Ship.Exhaust.Component",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** A bare game world, like the scout lifecycle spec's: no game mode and no player controller. */
	UWorld* World = nullptr;

	/** A BP_SKKBShip spawned by BeforeEach; construction has run, BeginPlay has not. */
	ASKKBShipPawn* Ship = nullptr;

	USKKBExhaustFlameComponent* Exhaust = nullptr;

	/** The prototype's exhaust numbers, made per test; the tests that assert on a number edit it here. */
	USKKBShipTuning* Numbers = nullptr;

	/** The engine cube every swapped hull is a copy of. */
	UStaticMesh* Cube = nullptr;

	/** The copies this test made; the transient package owns them and Numbers' hull keeps none. */
	TArray<UStaticMesh*> MeshCopies;

	/** The source materials the fixture hulls' slots use, so Glow can make MIDs from them. */
	TArray<UMaterialInstanceConstant*> Sources;

	UMaterialInterface* BaseMaterial = nullptr;

	/** The glow material the thruster source is parented to: it exposes both Intensity and Color. */
	UMaterialInterface* ThrusterMaterial = nullptr;

	/** The reset test's expressway and the transient tunings the fixture keeps for cleanup. */
	ASKKBExpressway* RideExpressway = nullptr;
	TArray<TObjectPtr<USKKBExpresswayTuning>> ExpresswayTunings;

	int32 SourceCount = 0;

	/** The hull the Blueprint spawned with, to swap back to. */
	UStaticMesh* OriginalHullMesh = nullptr;

	static UClass* LoadShipClass()
	{
		return LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
	}

	UMaterialInstanceDynamic* AsMid(UMaterialInterface* Material) const
	{
		return Cast<UMaterialInstanceDynamic>(Material);
	}

	/** Sets Numbers on the ship and runs BeginPlay, whose ApplyShipTuning makes the parts. */
	void Begin()
	{
		SetShipTuning(Ship, Numbers);
		Ship->DispatchBeginPlay();
	}

	/** Re-applies the numbers through the pawn's own path (Glow then Exhaust). */
	void ApplyTuning()
	{
		SetShipTuning(Ship, Numbers);
		Ship->ApplyShipTuning();
	}

	static FSKKBExhaustInput MakeInput(const float Throttle, const bool bAfterburner = false,
		const float BoostRemaining = 0.f, const float BoostPower = 0.f, const float SpeedMs = 0.f,
		const bool bRiding = false)
	{
		FSKKBExhaustInput Input;
		Input.Throttle = Throttle;
		Input.bAfterburner = bAfterburner;
		Input.BoostRemaining = BoostRemaining;
		Input.BoostPower = BoostPower;
		Input.SpeedMs = SpeedMs;
		Input.bRiding = bRiding;
		return Input;
	}

	void Step(const FSKKBExhaustInput& Input, const float Dt)
	{
		Exhaust->StepExhaust(Input, Dt);
	}

	/** Steps Dt at a time for Seconds: the driver's own ticks, so the ramps and the 30 Hz step act. */
	void Run(const FSKKBExhaustInput& Input, const float Dt, const float Seconds)
	{
		const int32 Count = FMath::Max(1, FMath::RoundToInt(Seconds / Dt));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Step(Input, Dt);
		}
	}

	void TickComponent(const float Dt)
	{
		Exhaust->TickComponent(Dt, LEVELTICK_All, nullptr);
	}

	int32 VisiblePieceCount() const
	{
		int32 Visible = 0;
		for (int32 Index = 0; Index < 13; ++Index)
		{
			const UProceduralMeshComponent* Piece = Exhaust->GetPiece(Index);
			if (Piece && Piece->IsVisible())
			{
				++Visible;
			}
		}
		return Visible;
	}

	UMaterialInstanceDynamic* PieceMid(const int32 Index) const
	{
		const UProceduralMeshComponent* Piece = Exhaust->GetPiece(Index);
		return Piece ? Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0)) : nullptr;
	}

	UMaterialInstanceDynamic* RootMid() const
	{
		const UProceduralMeshComponent* Root = Exhaust->GetRootGlow();
		return Root ? Cast<UMaterialInstanceDynamic>(Root->GetMaterial(0)) : nullptr;
	}

	UMaterialInstanceDynamic* NozzleMid() const
	{
		const UMaterialBillboardComponent* Nozzle = Exhaust->GetNozzleGlow();
		return Nozzle ? Cast<UMaterialInstanceDynamic>(Nozzle->GetMaterial(0)) : nullptr;
	}

	UMaterialInstanceDynamic* SparkleMid(const int32 Index) const
	{
		const UMaterialBillboardComponent* Sparkle = Exhaust->GetSparkle(Index);
		return Sparkle ? Cast<UMaterialInstanceDynamic>(Sparkle->GetMaterial(0)) : nullptr;
	}

	UMaterialInstanceDynamic* ThrusterMid() const
	{
		return Ship && Ship->Glow ? Ship->Glow->GetGlowMaterial(SKKBExhaustComponentSpecDetail::ThrusterSlot) : nullptr;
	}

	float Scalar(UMaterialInstanceDynamic* Mid, const FName Name) const
	{
		return Mid ? Mid->K2_GetScalarParameterValue(Name) : -1.f;
	}

	FLinearColor Vector(UMaterialInstanceDynamic* Mid, const FName Name) const
	{
		return Mid ? Mid->K2_GetVectorParameterValue(Name) : FLinearColor::Black;
	}

	/** The roll the last StepExhaust drew: the pieces at the motion time, the sparkles of the step. */
	FSKKBExhaustRoll ExpectedRoll() const
	{
		const FSKKBExhaustLevels& Levels = Exhaust->GetLevels();
		FSKKBExhaustRoll Rolled = SKKBExhaustShape::LifecycleRoll(Levels.MotionTimeS);
		const FSKKBExhaustRoll Stepped = SKKBExhaustShape::Roll(Levels.Step);
		for (int32 Index = 0; Index < SKKBExhaustShape::SparkleCount; ++Index)
		{
			Rolled.Sparkles[Index] = Stepped.Sparkles[Index];
		}
		return Rolled;
	}

	/** The frame the last StepExhaust drew its geometry and materials from, rebuilt from the levels it holds. */
	FSKKBExhaustFrame ExpectedFrame() const
	{
		const FSKKBExhaustLevels& Levels = Exhaust->GetLevels();
		FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(ExpectedRoll(), Levels.Throttle, Levels.Burner, *Numbers);
		SKKBExhaustShape::FocusFlare(Frame, Levels.Burner, Levels.WarpMix, *Numbers);
		return Frame;
	}

	/** A copy of the positions in piece Index's section 0; empty when the piece has no section. */
	TArray<FVector> PieceVertices(const int32 Index) const
	{
		TArray<FVector> Positions;
		UProceduralMeshComponent* Piece = Exhaust->GetPiece(Index);
		const FProcMeshSection* Section = Piece ? Piece->GetProcMeshSection(0) : nullptr;
		if (Section)
		{
			for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
			{
				Positions.Add(Vertex.Position);
			}
		}
		return Positions;
	}

	void RunTurn(const FRotator& Start, const FRotator& PerTick)
	{
		for (int32 Tick = 1; Tick <= 60; ++Tick)
		{
			Ship->SetActorRotation(Start + PerTick * Tick);
			Step(MakeInput(1.f), 1.f / 60.f);
		}
	}

	void CheckTurnSections(const FSKKBExhaustFrame& Frame)
	{
		for (int32 Index = 0; Index < SKKBExhaustShape::PieceCount; ++Index)
		{
			const FString Label = FString::Printf(TEXT("piece %d"), Index);
			UProceduralMeshComponent* Piece = Exhaust->GetPiece(Index);
			if (!TestNotNull(*Label, Piece))
			{
				continue;
			}
			TestEqual(Label + TEXT(" visibility"), Piece->IsVisible(), Frame.Pieces[Index].bVisible);
			if (!Frame.Pieces[Index].bVisible)
			{
				continue;
			}
			const FProcMeshSection* Section = Piece->GetProcMeshSection(0);
			if (!TestNotNull(*(Label + TEXT(" section")), Section))
			{
				continue;
			}
			FSKKBExhaustMeshData Expected;
			SKKBExhaustShape::BuildPiece(Frame.Pieces[Index], Exhaust->GetUnitsToCm(), Expected);
			if (!TestEqual(Label + TEXT(" vertex count"), Section->ProcVertexBuffer.Num(), Expected.Positions.Num()))
			{
				continue;
			}
			for (int32 VertexIndex = 0; VertexIndex < Expected.Positions.Num(); ++VertexIndex)
			{
				const FProcMeshVertex& Vertex = Section->ProcVertexBuffer[VertexIndex];
				if (!TestTrue(FString::Printf(TEXT("%s vertex %d matches the built mesh"), *Label, VertexIndex),
					Vertex.Position.Equals(Expected.Positions[VertexIndex], 1e-4)
					&& Vertex.Normal.Equals(Expected.Normals[VertexIndex], 1e-4)
					&& Vertex.UV0.Equals(Expected.UV0[VertexIndex], 1e-4)
					&& Vertex.UV1.Equals(Expected.UV1[VertexIndex], 1e-4)
					&& Vertex.UV2.Equals(Expected.UV2[VertexIndex], 1e-4)))
				{
					break;
				}
			}
		}
	}

	void CheckTurnTail(const FSKKBExhaustFrame& Straight, const FVector& Direction)
	{
		UProceduralMeshComponent* Central = Exhaust->GetPiece(0);
		const FProcMeshSection* Section = Central ? Central->GetProcMeshSection(0) : nullptr;
		if (!TestNotNull(TEXT("central piece section"), Section))
		{
			return;
		}
		FSKKBExhaustMeshData Mesh;
		SKKBExhaustShape::BuildPiece(Straight.Pieces[0], Exhaust->GetUnitsToCm(), Mesh);
		if (!TestEqual(TEXT("central piece vertex count"), Section->ProcVertexBuffer.Num(), Mesh.Positions.Num()))
		{
			return;
		}
		constexpr int32 LastRow = SKKBExhaustShape::SegU * (SKKBExhaustShape::SegAlpha + 1);
		for (int32 Index = LastRow; Index < Mesh.Positions.Num(); ++Index)
		{
			const FVector Delta = Section->ProcVertexBuffer[Index].Position - Mesh.Positions[Index];
			TestTrue(FString::Printf(TEXT("tail vertex %d moves toward the turn"), Index),
				FVector::DotProduct(Delta, Direction) > 0.0);
		}
	}

	/** A copy of the engine cube with the part sockets and, optionally, the M_Thruster slot. */
	UStaticMesh* MakeHullCopy(const TCHAR* Name, const bool bWithThruster)
	{
		UStaticMesh* Hull = Cube ? DuplicateObject<UStaticMesh>(Cube, GetTransientPackage(), FName(Name)) : nullptr;
		if (!Hull)
		{
			return nullptr;
		}
		MeshCopies.Add(Hull);
		SKKBExhaustComponentSpecDetail::AddPartSockets(Hull);
		Hull->GetStaticMaterials().Reset();
		Hull->GetStaticMaterials().Add(FStaticMaterial(BaseMaterial, NAME_None));
		if (bWithThruster)
		{
			UMaterialInstanceConstant* Source = SKKBExhaustComponentSpecDetail::MakeSource(
				ThrusterMaterial ? ThrusterMaterial : BaseMaterial, TEXT("Thruster"), SourceCount, Sources);
			Hull->GetStaticMaterials().Add(FStaticMaterial(Source, SKKBExhaustComponentSpecDetail::ThrusterSlot));
		}
		return Hull;
	}

	/** Sets the ship's hull mesh through its EditDefaultsOnly property and re-applies the numbers. */
	void SwapHull(UStaticMesh* Hull)
	{
		Ship->ShipModelMesh = Hull;
		Ship->ApplyShipTuning();
	}

	/** Real input: the pawn's own tick reads the override into its telemetry before the component ticks. */
	void TickPawn(const float Dt)
	{
		static_cast<AActor*>(Ship)->Tick(Dt);
	}

	void HoldLevels(const uint32 StepIndex, const float Throttle, const float Burner, const float WarpMix,
		const float WarpPhase, const double MotionTimeS = 0.0)
	{
		FSKKBExhaustLevels Held;
		Held.Step = StepIndex;
		Held.Throttle = Throttle;
		Held.Burner = Burner;
		Held.WarpMix = WarpMix;
		Held.WarpPhase = WarpPhase;
		Held.MotionTimeS = MotionTimeS;
		Exhaust->SetHold(Held);
	}

	/** The preheat's intensity: the minimum at time 0, the maximum at half a period. */
	float ExpectedPreheatIntensity(const double MotionTimeS) const
	{
		const double Pulse = 0.5 - 0.5 * FMath::Cos(UE_DOUBLE_TWO_PI * MotionTimeS / Numbers->ExhaustThrusterPreheatPeriodS);
		return FMath::Lerp(Numbers->ExhaustThrusterPreheatIntensityMin, Numbers->ExhaustThrusterPreheatIntensityMax,
			static_cast<float>(Pulse));
	}

	/** The plate shows the preheat at MotionTimeS: the pulse's intensity and the preheat colour. */
	void CheckThrusterPreheat(UMaterialInstanceDynamic* Thruster, const double MotionTimeS, const FString& Label)
	{
		TestEqual(Label + TEXT(": the preheat intensity"), Scalar(Thruster, SKKBShipGlow::IntensityParam),
			ExpectedPreheatIntensity(MotionTimeS), 1e-4f);
		TestTrue(Label + TEXT(": the preheat colour"),
			SKKBExhaustComponentSpecDetail::ColoursNear(Vector(Thruster, SKKBExhaustComponentSpecDetail::ColourParam),
				Numbers->ExhaustThrusterPreheatColour, 1e-4f));
	}

	/** The plate shows the rule above rest for Levels: idle to full by the throttle, then to the burner, the colour by OffFade. */
	void CheckThrusterOldRule(UMaterialInstanceDynamic* Thruster, const FSKKBExhaustLevels& Levels, const FString& Label)
	{
		const float ExpectedIntensity = FMath::Lerp(
			FMath::Lerp(Numbers->ExhaustThrusterIdleIntensity, Numbers->GlowThrusterIntensity, Levels.Throttle),
			Numbers->ExhaustThrusterBurnerIntensity, Levels.Burner);
		const FSKKBExhaustColours Colours = SKKBExhaustColour::Evaluate(Levels.Throttle, Levels.Burner,
			Levels.AfterburnerMix, Levels.WarpMix, Levels.WarpPhase, *Numbers);
		TestEqual(Label + TEXT(": the old rule's intensity"), Scalar(Thruster, SKKBShipGlow::IntensityParam),
			ExpectedIntensity, 1e-4f);
		TestTrue(Label + TEXT(": the old rule's colour"),
			SKKBExhaustComponentSpecDetail::ColoursNear(Vector(Thruster, SKKBExhaustComponentSpecDetail::ColourParam),
				FMath::Lerp(Numbers->ExhaustThrusterIdleColour, Colours.Thruster, Levels.OffFade()), 1e-4f));
	}

END_DEFINE_SPEC(FSKKBExhaustComponentSpec)

void FSKKBExhaustComponentSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		// A delegate-dispatched UFUNCTION is silently dropped without it, as the flight's own specs found.
		World->InitializeActorsForPlay(FURL());
		UClass* ShipClass = LoadShipClass();
		if (!TestNotNull(TEXT("BP_SKKBShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
		{
			return;
		}
		Ship = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
		if (!TestNotNull(TEXT("a BP_SKKBShip instance"), Ship))
		{
			return;
		}
		Exhaust = Ship->Exhaust;
		if (!TestNotNull(TEXT("the ship's exhaust component"), Exhaust))
		{
			return;
		}
		OriginalHullMesh = Ship->ShipModelMesh;
		Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		TestNotNull(TEXT("the engine cube"), Cube);
		BaseMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
		TestNotNull(TEXT("the default material"), BaseMaterial);
		// The glow parent writes both parameters the exhaust puts on the thruster: Intensity and Color.
		ThrusterMaterial = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Ship/Scout/M_SKKBShipGlow.M_SKKBShipGlow"));
		TestNotNull(TEXT("the glow material (Intensity and Color)"), ThrusterMaterial);

		// The prototype's numbers, with the values the brief names pinned on this test's own tuning.
		Numbers = MakeSKKBExhaustProtoTuning();
		if (TestNotNull(TEXT("the transient tuning"), Numbers))
		{
			Numbers->ModelRadiusM = 2.6f;
			Numbers->GlowThrusterIntensity = 2.f;
			Numbers->ExhaustThrusterIdleIntensity = 0.2f;
			Numbers->ExhaustThrusterBurnerIntensity = 2.5f;
			Numbers->ExhaustThrusterIdleColour = FLinearColor(FColor(0x22, 0x60, 0x78, 255));
			Numbers->ExhaustThrusterPreheatColour = FLinearColor(FColor(0xFF, 0xB6, 0x50, 255));
			Numbers->ExhaustThrusterPreheatIntensityMin = 0.3f;
			Numbers->ExhaustThrusterPreheatIntensityMax = 0.7f;
			Numbers->ExhaustThrusterPreheatPeriodS = 2.f;
			Numbers->ExhaustLightIntensity = 0.11f;
			Numbers->ExhaustLightRadius = 9.5f;
		}
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
		Exhaust = nullptr;
		Numbers = nullptr;
		Cube = nullptr;
		ThrusterMaterial = nullptr;
		RideExpressway = nullptr;
		ExpresswayTunings.Reset();
		MeshCopies.Reset();
		Sources.Reset();
	});

	Describe("Turn bend", [this]()
	{
		BeforeEach([this]()
		{
			if (Ship && Exhaust && Numbers)
			{
				Numbers->ExhaustTurnBendMaxDeg = 10.f;
				Numbers->ExhaustTurnBendFullRateDegS = 90.f;
				Numbers->ExhaustTurnBendLagS = 0.15f;
				Begin();
			}
		});

		It("bends toward a right turn", [this]()
		{
			if (!Ship || !Exhaust || !Numbers)
			{
				return;
			}
			Numbers->bExhaustBurnerSparkles = true;
			Numbers->ExhaustBurnerRampS = 0.02f;
			RunTurn(FRotator::ZeroRotator, FRotator(0.0, 1.5, 0.0));
			TestTrue(TEXT("the live bend is nearly full yaw"),
				Exhaust->GetTurnBendDeg().Equals(FVector2f(9.985778f, 0.f), 1e-3f));
			const FVector2f Applied = Exhaust->GetAppliedTurnBendDeg();
			TestTrue(TEXT("the last rebuild used near-full right bend"), Applied.X > 9.5f);
			const FSKKBExhaustFrame Straight = ExpectedFrame();
			FSKKBExhaustFrame Bent = Straight;
			SKKBExhaustShape::ApplyTurnBend(Bent, Applied);
			CheckTurnSections(Bent);
			CheckTurnTail(Straight, FVector::RightVector);

			const int32 Uploads = Exhaust->GetRebuildCountForTest();
			const FVector2f LiveBend = Exhaust->GetTurnBendDeg();
			Step(MakeInput(1.f, true), 1.f / 120.f);
			TestTrue(TEXT("the live bend decays"), Exhaust->GetTurnBendDeg().X < LiveBend.X);
			TestTrue(TEXT("the applied bend follows the live bend on the same frame"),
				Exhaust->GetAppliedTurnBendDeg() == Exhaust->GetTurnBendDeg());
			TestEqual(TEXT("the advanced frame uploads the visible sections"),
				Exhaust->GetRebuildCountForTest(), Uploads + VisiblePieceCount() + 1);
			FSKKBExhaustFrame BentAfter = ExpectedFrame();
			SKKBExhaustShape::ApplyTurnBend(BentAfter, Exhaust->GetAppliedTurnBendDeg());
			CheckTurnSections(BentAfter);

			const USphereComponent* Bounds = Exhaust->GetBoundsParent();
			if (!TestNotNull(TEXT("shared sparkle bounds"), Bounds))
			{
				return;
			}
			bool bSawVisibleSparkle = false;
			for (int32 Index = 0; Index < SKKBExhaustShape::SparkleCount; ++Index)
			{
				const FString Label = FString::Printf(TEXT("sparkle %d"), Index);
				const UMaterialBillboardComponent* Sparkle = Exhaust->GetSparkle(Index);
				if (!TestNotNull(Label, Sparkle))
				{
					continue;
				}
				TestEqual(Label + TEXT(" visibility"), Sparkle->IsVisible(), BentAfter.bSparkleVisible[Index]);
				if (!Sparkle->IsVisible())
				{
					continue;
				}
				bSawVisibleSparkle = true;
				const FVector ExpectedOffset = SKKBExhaustShape::ToUe(FVector3d(BentAfter.SparkleOffsetP[Index]),
					Exhaust->GetUnitsToCm());
				TestEqual(Label + TEXT(" uses its bent roll position"), Sparkle->GetRelativeLocation(),
					ExpectedOffset, 1e-3f);
				if (TestEqual(Label + TEXT(" billboard element count"), Sparkle->Elements.Num(), 1))
				{
					const FMaterialSpriteElement& Element = Sparkle->Elements[0];
					const double HalfDiagonal = FMath::Sqrt(FMath::Square(Element.BaseSizeX)
						+ FMath::Square(Element.BaseSizeY));
					const double Distance = FVector::Dist(Sparkle->GetComponentLocation(), Bounds->Bounds.Origin);
					TestTrue(Label + TEXT(" fits in the shared sphere"),
						Distance + HalfDiagonal <= Bounds->Bounds.SphereRadius + 1e-3);
				}
			}
			TestTrue(TEXT("the burner reveals at least one sparkle on the rebuilt frame"), bSawVisibleSparkle);
		});

		It("bends up in a pitch-up", [this]()
		{
			if (!Ship || !Exhaust || !Numbers)
			{
				return;
			}
			RunTurn(FRotator(-45.0, 0.0, 0.0), FRotator(1.5, 0.0, 0.0));
			const FVector2f Applied = Exhaust->GetAppliedTurnBendDeg();
			TestTrue(TEXT("the last rebuild used near-full upward bend"), Applied.Y > 9.5f);
			TestTrue(TEXT("pitch gives less than 0.01 deg of live yaw bend"), FMath::Abs(Exhaust->GetTurnBendDeg().X) < 0.01f);
			TestTrue(TEXT("pitch gives less than 0.01 deg of applied yaw bend"), FMath::Abs(Applied.X) < 0.01f);
			CheckTurnTail(ExpectedFrame(), FVector::UpVector);
		});

		It("keeps straight in a roll", [this]()
		{
			if (!Ship || !Exhaust || !Numbers)
			{
				return;
			}
			RunTurn(FRotator::ZeroRotator, FRotator(0.0, 0.0, 1.5));
			TestTrue(TEXT("roll gives less than 0.01 deg of bend"), Exhaust->GetTurnBendDeg().Size() < 0.01f);
		});

		It("holds without a bend", [this]()
		{
			if (!Ship || !Exhaust || !Numbers)
			{
				return;
			}
			HoldLevels(5, 1.f, 1.f, 0.f, 0.f);
			RunTurn(FRotator::ZeroRotator, FRotator(0.0, 1.5, 0.0));
			TestTrue(TEXT("the live bend continues to follow the turn"), Exhaust->GetTurnBendDeg().X > 9.5f);
			TestTrue(TEXT("held geometry applies zero bend"), Exhaust->GetAppliedTurnBendDeg() == FVector2f::ZeroVector);
			CheckTurnSections(ExpectedFrame());
		});

		It("forgets the turn on a reset", [this]()
		{
			if (!Ship || !Exhaust || !Numbers)
			{
				return;
			}
			RunTurn(FRotator::ZeroRotator, FRotator(0.0, 1.5, 0.0));
			TestTrue(TEXT("the turn has bent the flame"), Exhaust->GetTurnBendDeg().X > 9.5f);
			Exhaust->ResetExhaust();
			TestTrue(TEXT("reset clears the bend immediately"), Exhaust->GetTurnBendDeg() == FVector2f::ZeroVector);
			Ship->SetActorRotation(FRotator(0.0, 180.0, 0.0));
			Step(MakeInput(1.f), 1.f / 60.f);
			TestTrue(TEXT("the first step samples the new orientation"), Exhaust->GetTurnBendDeg() == FVector2f::ZeroVector);
		});
	});

	It("makes its parts in a game world only", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();

		TestTrue(TEXT("the ship is eligible"), Exhaust->HasParts());
		USphereComponent* Bounds = Exhaust->GetBoundsParent();
		if (!TestNotNull(TEXT("the bounds parent"), Bounds))
		{
			return;
		}
		TestTrue(TEXT("it hangs on the exhaust nozzle point"),
			Bounds->GetAttachParent() == Ship->GetAttachPoint(ESKKBAttachPoint::ExhaustNozzle));
		TestTrue(TEXT("it sits at the point"), Bounds->GetRelativeTransform().Equals(FTransform::Identity, 0.0));
		TestTrue(TEXT("it is hidden"), !Bounds->IsVisible());
		TestEqual(TEXT("no collision"), static_cast<int32>(Bounds->GetCollisionEnabled()),
			static_cast<int32>(ECollisionEnabled::NoCollision));
		TestEqual(TEXT("its radius is 20 prototype units"), Bounds->GetUnscaledSphereRadius(),
			20.f * Exhaust->GetUnitsToCm(), 0.01f);

		TArray<USceneComponent*> Children;
		for (int32 Index = 0; Index < 13; ++Index)
		{
			UProceduralMeshComponent* Piece = Exhaust->GetPiece(Index);
			if (TestNotNull(*FString::Printf(TEXT("piece %d"), Index), Piece))
			{
				Children.Add(Piece);
			}
		}
		Children.Add(Exhaust->GetRootGlow());
		Children.Add(Exhaust->GetNozzleGlow());
		for (int32 Index = 0; Index < 5; ++Index)
		{
			Children.Add(Exhaust->GetSparkle(Index));
		}
		Children.Add(Exhaust->GetLight());
		for (USceneComponent* Child : Children)
		{
			if (!TestNotNull(TEXT("a part"), Child))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("%s hangs under the bounds parent"), *Child->GetName()),
				Child->GetAttachParent() == Bounds);
			TestTrue(*FString::Printf(TEXT("%s copies the parent bounds"), *Child->GetName()), Child->bUseAttachParentBound);
			if (const UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Child))
			{
				TestFalse(*FString::Printf(TEXT("%s casts no shadow"), *Child->GetName()), Primitive->CastShadow);
			}
		}

		// An editor-world ship and the class default make nothing: no material calls and no parts.
		UWorld* EditorWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		if (TestNotNull(TEXT("the editor world"), EditorWorld))
		{
			ASKKBShipPawn* EditorShip = EditorWorld->SpawnActor<ASKKBShipPawn>(LoadShipClass(), FTransform::Identity);
			if (TestNotNull(TEXT("the editor-world ship"), EditorShip) && TestNotNull(TEXT("its exhaust"), EditorShip->Exhaust.Get()))
			{
				EditorShip->DispatchBeginPlay();
				TestFalse(TEXT("an editor-world ship has no parts"), EditorShip->Exhaust->HasParts());
				TestNull(TEXT("no bounds parent in the editor"), EditorShip->Exhaust->GetBoundsParent());
				TestNull(TEXT("no piece in the editor"), EditorShip->Exhaust->GetPiece(0));
			}
			EditorWorld->DestroyWorld(false);
		}

		const ASKKBShipPawn* Defaults = GetDefault<ASKKBShipPawn>();
		if (TestNotNull(TEXT("the class defaults"), Defaults) && TestNotNull(TEXT("their exhaust"), Defaults->Exhaust.Get()))
		{
			TestFalse(TEXT("the class default has no parts"), Defaults->Exhaust->HasParts());
			TestNull(TEXT("no bounds parent on the class default"), Defaults->Exhaust->GetBoundsParent());
		}
	});

	It("waits for the hull mesh", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		// Construction applied the numbers with a hull; clear it before BeginPlay so the hull only arrives with
		// BeginPlay's own ApplyShipTuning.
		Ship->ShipModelMesh = nullptr;
		Ship->ApplyShipTuning();
		TestFalse(TEXT("no parts before BeginPlay"), Exhaust->HasParts());
		Ship->ShipModelMesh = OriginalHullMesh;
		Begin();
		TestTrue(TEXT("parts after BeginPlay's ApplyShipTuning sets the hull"), Exhaust->HasParts());
	});

	It("follows a hull swap", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		HoldLevels(0, 1.f, 1.f, 0.f, 0.f);
		TestEqual(TEXT("all 13 pieces show at full burner"), VisiblePieceCount(), 13);

		UProceduralMeshComponent* FirstPiece = Exhaust->GetPiece(0);
		UMaterialBillboardComponent* Nozzle = Exhaust->GetNozzleGlow();
		UPointLightComponent* Light = Exhaust->GetLight();
		USphereComponent* Bounds = Exhaust->GetBoundsParent();
		UProceduralMeshComponent* Root = Exhaust->GetRootGlow();
		UProceduralMeshComponent* Pieces[13] = {};
		UMaterialBillboardComponent* Sparkles[5] = {};
		for (int32 Index = 0; Index < 13; ++Index)
		{
			Pieces[Index] = Exhaust->GetPiece(Index);
		}
		for (int32 Index = 0; Index < 5; ++Index)
		{
			Sparkles[Index] = Exhaust->GetSparkle(Index);
		}
		const int32 Rebuilds = Exhaust->GetRebuildCountForTest();

		UStaticMesh* CubeHull = MakeHullCopy(TEXT("SKKBExhaustSwapCube"), false);
		if (!TestNotNull(TEXT("the engine-cube hull"), CubeHull))
		{
			return;
		}
		SwapHull(CubeHull);
		TestFalse(TEXT("the cube hull is not eligible"), Exhaust->HasParts());
		for (int32 Index = 0; Index < 13; ++Index)
		{
			TestFalse(*FString::Printf(TEXT("piece %d is hidden"), Index), Exhaust->GetPiece(Index)->IsVisible());
		}
		TestFalse(TEXT("the root glow is hidden"), Exhaust->GetRootGlow()->IsVisible());
		TestFalse(TEXT("the nozzle glow is hidden"), Nozzle->IsVisible());
		for (int32 Index = 0; Index < 5; ++Index)
		{
			TestFalse(*FString::Printf(TEXT("sparkle %d is hidden"), Index),
				Exhaust->GetSparkle(Index)->IsVisible());
		}
		TestFalse(TEXT("the light is off"), Light->IsVisible());
		TestTrue(TEXT("the parts stay for the return"), Exhaust->GetBoundsParent() == Bounds);
		Step(MakeInput(1.f, true), 0.1f);
		TestFalse(TEXT("stepping changes nothing while ineligible"), Exhaust->GetPiece(0)->IsVisible());
		TestEqual(TEXT("nothing is rebuilt while ineligible"), Exhaust->GetRebuildCountForTest(), Rebuilds);

		SwapHull(OriginalHullMesh);
		TestTrue(TEXT("the scout is eligible again"), Exhaust->HasParts());
		TestEqual(TEXT("returning to the unchanged hull does not redraw"), Exhaust->GetRebuildCountForTest(), Rebuilds);
		TestTrue(TEXT("the same piece object"), Exhaust->GetPiece(0) == FirstPiece);
		for (int32 Index = 0; Index < 13; ++Index)
		{
			TestTrue(*FString::Printf(TEXT("piece %d survives the swap"), Index),
				Exhaust->GetPiece(Index) == Pieces[Index]);
		}
		TestTrue(TEXT("the same root glow"), Exhaust->GetRootGlow() == Root);
		TestTrue(TEXT("the same nozzle glow"), Exhaust->GetNozzleGlow() == Nozzle);
		TestTrue(TEXT("the same light"), Exhaust->GetLight() == Light);
		TestTrue(TEXT("the same bounds parent"), Exhaust->GetBoundsParent() == Bounds);
		for (int32 Index = 0; Index < 5; ++Index)
		{
			TestTrue(*FString::Printf(TEXT("sparkle %d survives the swap"), Index),
				Exhaust->GetSparkle(Index) == Sparkles[Index]);
		}
		TestEqual(TEXT("all 13 pieces show again"), VisiblePieceCount(), 13);

		// The held burner roll decides the sparkles: the same slots as the frame Scale draws at (1, 1).
		const FSKKBExhaustFrame Frame = ExpectedFrame();
		for (int32 Index = 0; Index < 5; ++Index)
		{
			TestEqual(*FString::Printf(TEXT("sparkle %d visibility"), Index), Exhaust->GetSparkle(Index)->IsVisible(),
				Frame.bSparkleVisible[Index]);
		}
		TestTrue(TEXT("the root glow shows"), Exhaust->GetRootGlow()->IsVisible());
		TestTrue(TEXT("the nozzle glow shows"), Nozzle->IsVisible());
		TestTrue(TEXT("the light is on"), Light->IsVisible());
	});

	It("skips a ship without the thruster", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		UStaticMesh* CubeHull = MakeHullCopy(TEXT("SKKBExhaustNoThruster"), false);
		Ship->ShipModelMesh = CubeHull;
		// Put the cube on the hull component before BeginPlay, so the ship starts without the slot (BeginPlay's own
		// ApplyShipTuning runs after the components' BeginPlay).
		Ship->ApplyShipTuning();
		SKKBExhaustTest::FLogCapture Capture(TEXT("LogSKKBShip"));
		Begin();
		TestFalse(TEXT("an engine-cube hull gets no parts"), Exhaust->HasParts());
		TestNull(TEXT("no bounds parent"), Exhaust->GetBoundsParent());
		Step(MakeInput(1.f, true), 0.1f);
		TestFalse(TEXT("stepping is safe and visible"), Exhaust->HasParts());
		TestEqual(TEXT("nothing is logged about the exhaust"), Capture.LinesContaining(ELogVerbosity::Warning,
			TEXT("exhaust")).Num(), 0);
	});

	It("is safe before BeginPlay", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		SKKBExhaustTest::FLogCapture Capture(TEXT("LogSKKBShip"));
		SetShipTuning(Ship, Numbers);
		Exhaust->ResetExhaust();
		Step(MakeInput(1.f, true), 0.1f);
		Exhaust->RefreshFromShip();
		Ship->ApplyShipTuning();
		TestFalse(TEXT("play has not begun"), Ship->HasActorBegunPlay());
		TestFalse(TEXT("no parts before BeginPlay"), Exhaust->HasParts());
		TestEqual(TEXT("nothing is logged before BeginPlay"),
			Capture.LinesContaining(ELogVerbosity::Warning, TEXT("exhaust")).Num(), 0);
		UMaterialInstanceDynamic* Thruster = ThrusterMid();
		if (TestNotNull(TEXT("the thruster MID"), Thruster))
		{
			TestEqual(TEXT("the glow's own value is untouched"), Scalar(Thruster, SKKBShipGlow::IntensityParam),
				Numbers->GlowThrusterIntensity, 1e-4f);
		}
	});

	It("is dark at rest", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		Step(MakeInput(0.f), 0.1f);
		for (int32 Index = 0; Index < 13; ++Index)
		{
			TestFalse(*FString::Printf(TEXT("piece %d is hidden"), Index), Exhaust->GetPiece(Index)->IsVisible());
		}
		TestFalse(TEXT("the root glow is hidden"), Exhaust->GetRootGlow()->IsVisible());
		TestFalse(TEXT("the nozzle glow is hidden"), Exhaust->GetNozzleGlow()->IsVisible());
		for (int32 Index = 0; Index < 5; ++Index)
		{
			TestFalse(*FString::Printf(TEXT("sparkle %d is hidden"), Index), Exhaust->GetSparkle(Index)->IsVisible());
		}
		TestFalse(TEXT("the light is off"), Exhaust->GetLight()->IsVisible());
		UMaterialInstanceDynamic* Thruster = ThrusterMid();
		if (TestNotNull(TEXT("the thruster MID"), Thruster))
		{
			CheckThrusterPreheat(Thruster, Exhaust->GetLevels().MotionTimeS, TEXT("the thruster preheats at rest"));
		}
	});

	It("grows with the throttle", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		Run(MakeInput(0.5f), 1.f / 30.f, 1.f);
		TestEqual(TEXT("half throttle shows 7 pieces"), VisiblePieceCount(), 7);
		Run(MakeInput(1.f), 1.f / 30.f, 1.f);
		TestEqual(TEXT("full throttle shows 10 pieces"), VisiblePieceCount(), 10);
		Run(MakeInput(1.f, true), 1.f / 30.f, 1.f);
		TestEqual(TEXT("the burner shows all 13 pieces"), VisiblePieceCount(), 13);

		const FSKKBExhaustFrame Frame = ExpectedFrame();
		for (int32 Index = 0; Index < 5; ++Index)
		{
			TestEqual(*FString::Printf(TEXT("sparkle %d follows the roll's visibility"), Index),
				Exhaust->GetSparkle(Index)->IsVisible(), Frame.bSparkleVisible[Index]);
		}

		const float UnitsToCm = Exhaust->GetUnitsToCm();
		const UMaterialBillboardComponent* Nozzle = Exhaust->GetNozzleGlow();
		if (TestNotNull(TEXT("the nozzle glow"), Nozzle) && TestEqual(TEXT("one nozzle element"), Nozzle->Elements.Num(), 1))
		{
			const float Expected = 2.5f * Numbers->ExhaustNozzleGlowRadius
				* SKKBExhaustNozzle::ProtoOuterExitRadius * UnitsToCm;
			TestEqual(TEXT("the nozzle glow's half width"), Nozzle->Elements[0].BaseSizeX, Expected, 0.01f);
			TestEqual(TEXT("the nozzle glow's half height"), Nozzle->Elements[0].BaseSizeY, Expected, 0.01f);
		}
		const float ExpectedSparkleHalf = 0.5f * SKKBExhaustShape::MaxSparkleSizeP(*Numbers) * UnitsToCm;
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const UMaterialBillboardComponent* Sparkle = Exhaust->GetSparkle(Index);
			if (TestNotNull(*FString::Printf(TEXT("sparkle %d"), Index), Sparkle)
				&& TestEqual(*FString::Printf(TEXT("sparkle %d has one element"), Index), Sparkle->Elements.Num(), 1))
			{
				TestEqual(*FString::Printf(TEXT("sparkle %d's fixed half size"), Index),
					Sparkle->Elements[0].BaseSizeX, ExpectedSparkleHalf, 0.01f);
			}
		}
	});

	It("rebuilds on every advanced frame, not on a frozen one", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		Run(MakeInput(0.5f), 1.f / 30.f, 1.f);
		const int32 Before = Exhaust->GetRebuildCountForTest();
		const FVector TipBefore = PieceVertices(0).Last();
		Step(MakeInput(0.5f), 0.04f);
		TestEqual(TEXT("an advanced frame rebuilds the 7 visible pieces and the root glow"),
			Exhaust->GetRebuildCountForTest(), Before + 8);
		TestFalse(TEXT("the central tip moves with the motion time"), TipBefore.Equals(PieceVertices(0).Last()));

		Step(MakeInput(0.5f), 0.01f);
		TestEqual(TEXT("the next advanced frame rebuilds them again"), Exhaust->GetRebuildCountForTest(), Before + 16);

		const FVector TipDrawn = PieceVertices(0).Last();
		const float IntensityDrawn = Scalar(PieceMid(0), SKKBExhaustMaterialParams::Intensity);
		Step(MakeInput(1.f), 0.f);
		TestEqual(TEXT("a zero-delta frame rebuilds nothing"), Exhaust->GetRebuildCountForTest(), Before + 16);
		TestTrue(TEXT("the sections keep their vertices"), TipDrawn.Equals(PieceVertices(0).Last()));
		TestEqual(TEXT("the materials keep their values"),
			Scalar(PieceMid(0), SKKBExhaustMaterialParams::Intensity), IntensityDrawn, 1e-6f);
	});

	It("drives the thruster by the old rule", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		Run(MakeInput(0.5f), 1.f / 30.f, 1.f);
		UMaterialInstanceDynamic* Thruster = ThrusterMid();
		if (!TestNotNull(TEXT("the thruster MID"), Thruster))
		{
			return;
		}
		TestEqual(TEXT("half throttle lerps the glow's full value"), Scalar(Thruster, SKKBShipGlow::IntensityParam),
			1.1f, 1e-4f);
		Run(MakeInput(1.f, true), 1.f / 30.f, 1.f);
		TestEqual(TEXT("the burner uses the burner intensity"), Scalar(Thruster, SKKBShipGlow::IntensityParam),
			2.5f, 1e-4f);
		const FSKKBExhaustLevels& Levels = Exhaust->GetLevels();
		const FSKKBExhaustColours Colours = SKKBExhaustColour::Evaluate(Levels.Throttle, Levels.Burner,
			Levels.AfterburnerMix, Levels.WarpMix, Levels.WarpPhase, *Numbers);
		TestTrue(TEXT("full throttle shows the thruster colour"),
			SKKBExhaustComponentSpecDetail::ColoursNear(Vector(Thruster, SKKBExhaustComponentSpecDetail::ColourParam),
				Colours.Thruster, 1e-4f));
	});

	It("lights the ship only", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		Run(MakeInput(1.f), 1.f / 30.f, 1.f);
		UPointLightComponent* Light = Exhaust->GetLight();
		if (!TestNotNull(TEXT("the light"), Light))
		{
			return;
		}
		TestEqual(TEXT("the light is movable"), Light->Mobility == EComponentMobility::Movable, true);
		TestEqual(TEXT("candelas"), static_cast<int32>(Light->IntensityUnits),
			static_cast<int32>(ELightUnits::Candelas));
		TestFalse(TEXT("channel 0 is off"), Light->LightingChannels.bChannel0);
		TestTrue(TEXT("channel 1 is on"), Light->LightingChannels.bChannel1);
		TestFalse(TEXT("channel 2 is off"), Light->LightingChannels.bChannel2);
		TestFalse(TEXT("no shadows"), Light->CastShadows);
		TestTrue(TEXT("inverse squared falloff"), Light->bUseInverseSquaredFalloff);
		TestEqual(TEXT("no indirect light"), Light->IndirectLightingIntensity, 0.f, 0.f);
		TestEqual(TEXT("no volumetric scattering"), Light->VolumetricScatteringIntensity, 0.f, 0.f);
		TestTrue(TEXT("the light shows"), Light->IsVisible());
		TestEqual(TEXT("intensity is the tuning value times EffLevel"), Light->Intensity,
			0.11f * Exhaust->GetLevels().EffLevel(), 1e-4f);
		TestEqual(TEXT("the radius is the tuning radius times UnitsToCm"), Light->AttenuationRadius,
			9.5f * Exhaust->GetUnitsToCm(), 0.01f);

		// The evaluator returns linear RGB; the light stores sRGB bytes, so the round trip must stay within 8 bits.
		const FSKKBExhaustLevels& LightLevels = Exhaust->GetLevels();
		const FSKKBExhaustColours LightColours = SKKBExhaustColour::Evaluate(LightLevels.Throttle,
			LightLevels.Burner, LightLevels.AfterburnerMix, LightLevels.WarpMix, LightLevels.WarpPhase, *Numbers);
		const FColor ExpectedLight = LightColours.Light.ToFColor(true);
		const FColor ActualLight = Light->GetLightColor().ToFColor(true);
		TestTrue(TEXT("the light colour is the linear colour's sRGB encoding"),
			FMath::Abs(ActualLight.R - ExpectedLight.R) <= 1
			&& FMath::Abs(ActualLight.G - ExpectedLight.G) <= 1
			&& FMath::Abs(ActualLight.B - ExpectedLight.B) <= 1);

		Run(MakeInput(1.f, true), 1.f / 30.f, 1.f);
		TestEqual(TEXT("the burner's EffLevel raises the intensity"), Light->Intensity,
			0.11f * Exhaust->GetLevels().EffLevel(), 1e-4f);

		Numbers->ExhaustLightIntensity = 0.f;
		Numbers->NotifyEdited();
		Step(MakeInput(1.f, true), 1.f / 30.f);
		TestFalse(TEXT("zero intensity hides the light"), Light->IsVisible());
	});

	It("holds every part in the shared bounds", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		USphereComponent* Bounds = Exhaust->GetBoundsParent();
		if (!TestNotNull(TEXT("the bounds parent"), Bounds))
		{
			return;
		}

		const auto CheckBounds = [this, Bounds](const TCHAR* When)
		{
			const FBoxSphereBounds Parent = Bounds->Bounds;
			const FBox Box = Parent.GetBox().ExpandBy(0.1);
			const float Tolerance = 0.1f;
			const auto CheckWorldPoint = [&](const FVector& World, const TCHAR* What)
			{
				TestTrue(*FString::Printf(TEXT("%s: %s is inside the box"), When, What), Box.IsInsideOrOn(World));
				TestTrue(*FString::Printf(TEXT("%s: %s is inside the sphere"), When, What),
					FVector::Dist(World, Parent.Origin) <= Parent.SphereRadius + Tolerance);
			};

			for (int32 Index = 0; Index < 13; ++Index)
			{
				UProceduralMeshComponent* Piece = Exhaust->GetPiece(Index);
				if (!Piece || !Piece->IsVisible())
				{
					continue;
				}
				const FProcMeshSection* Section = Piece->GetProcMeshSection(0);
				if (!Section)
				{
					continue;
				}
				const FTransform Transform = Piece->GetComponentTransform();
				for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
				{
					CheckWorldPoint(Transform.TransformPosition(Vertex.Position),
						*FString::Printf(TEXT("piece %d's vertex"), Index));
				}
			}

			UProceduralMeshComponent* Root = Exhaust->GetRootGlow();
			if (Root && Root->IsVisible() && Root->GetProcMeshSection(0))
			{
				const FTransform Transform = Root->GetComponentTransform();
				double MinX = TNumericLimits<double>::Max();
				double MaxX = -TNumericLimits<double>::Max();
				for (const FProcMeshVertex& Vertex : Root->GetProcMeshSection(0)->ProcVertexBuffer)
				{
					const FVector World = Transform.TransformPosition(Vertex.Position);
					CheckWorldPoint(World, TEXT("a root-glow vertex"));
					MinX = FMath::Min<double>(MinX, World.X);
					MaxX = FMath::Max<double>(MaxX, World.X);
				}
				CheckWorldPoint(FVector(MinX, Parent.Origin.Y, Parent.Origin.Z), TEXT("the root glow's forward extreme"));
				CheckWorldPoint(FVector(MaxX, Parent.Origin.Y, Parent.Origin.Z), TEXT("the root glow's aft extreme"));
			}

			const auto CheckBillboard = [&](UMaterialBillboardComponent* Billboard, const TCHAR* What)
			{
				if (!Billboard || !Billboard->IsVisible() || Billboard->Elements.Num() == 0)
				{
					return;
				}
				const FVector Centre = Billboard->GetComponentTransform().GetLocation();
				const float Reach = FMath::Sqrt(2.f) * FMath::Max(Billboard->Elements[0].BaseSizeX,
					Billboard->Elements[0].BaseSizeY);
				TestTrue(*FString::Printf(TEXT("%s: its reach is inside the sphere"), What),
					FVector::Dist(Centre, Parent.Origin) + Reach <= Parent.SphereRadius + Tolerance);
				TestTrue(*FString::Printf(TEXT("%s: its reach is inside the box"), What),
					FMath::Abs(Centre.X - Parent.Origin.X) + Reach <= Parent.BoxExtent.X + Tolerance
					&& FMath::Abs(Centre.Y - Parent.Origin.Y) + Reach <= Parent.BoxExtent.Y + Tolerance
					&& FMath::Abs(Centre.Z - Parent.Origin.Z) + Reach <= Parent.BoxExtent.Z + Tolerance);
			};
			CheckBillboard(Exhaust->GetNozzleGlow(), TEXT("the nozzle glow"));
			for (int32 Index = 0; Index < 5; ++Index)
			{
				CheckBillboard(Exhaust->GetSparkle(Index), *FString::Printf(TEXT("sparkle %d"), Index));
			}

			TArray<USceneComponent*> Children;
			Children.Add(Exhaust->GetRootGlow());
			Children.Add(Exhaust->GetNozzleGlow());
			for (int32 Index = 0; Index < 13; ++Index)
			{
				Children.Add(Exhaust->GetPiece(Index));
			}
			for (int32 Index = 0; Index < 5; ++Index)
			{
				Children.Add(Exhaust->GetSparkle(Index));
			}
			Children.Add(Exhaust->GetLight());
			for (USceneComponent* Child : Children)
			{
				if (Child)
				{
					TestTrue(*FString::Printf(TEXT("%s: the bounds origin is the parent's"), *Child->GetName()),
						Child->Bounds.Origin.Equals(Parent.Origin, 0.01));
					TestTrue(*FString::Printf(TEXT("%s: the bounds extent is the parent's"), *Child->GetName()),
						Child->Bounds.BoxExtent.Equals(Parent.BoxExtent, 0.01));
					TestTrue(*FString::Printf(TEXT("%s: the bounds radius is the parent's"), *Child->GetName()),
						FMath::IsNearlyEqual(Child->Bounds.SphereRadius, Parent.SphereRadius, 0.01));
				}
			}
		};

		const float Throttles[2] = { 1.f, 0.f };
		for (const float Throttle : Throttles)
		{
			const float Burner = 1.f;
			const uint32 Steps[3] = { 0, 123, 247 };
			for (const uint32 StepIndex : Steps)
			{
				HoldLevels(StepIndex, Throttle, Burner, 0.f, 0.f);
				CheckBounds(*FString::Printf(TEXT("step %u at (%.1f, %.1f)"), StepIndex, Throttle, Burner));
			}
		}

		// Four times the length: the built vertices outgrow 20 prototype units, and every child follows the new bounds.
		const float UnitsToCm = Exhaust->GetUnitsToCm();
		Numbers->ExhaustLengthFull *= 4.f;
		Numbers->NotifyEdited();
		HoldLevels(0, 1.f, 1.f, 0.f, 0.f);
		TestTrue(TEXT("the radius grows past 20 prototype units"),
			Bounds->GetUnscaledSphereRadius() > 20.f * UnitsToCm);
		CheckBounds(TEXT("the longer flame"));

		// A sparkle that turns visible at a later step still holds the grown bounds.
		for (uint32 StepIndex = 1; StepIndex < 60; ++StepIndex)
		{
			const FSKKBExhaustRoll Candidate = SKKBExhaustShape::Roll(StepIndex);
			bool bAnySparkle = false;
			for (const FSKKBExhaustRolledSparkle& Sparkle : Candidate.Sparkles)
			{
				bAnySparkle |= Sparkle.bActive;
			}
			if (bAnySparkle)
			{
				HoldLevels(StepIndex, 1.f, 1.f, 0.f, 0.f);
				CheckBounds(*FString::Printf(TEXT("step %u with sparkles"), StepIndex));
				break;
			}
		}
	});

	It("places the parts from the exit", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		for (int32 Index = 0; Index < 13; ++Index)
		{
			TestTrue(*FString::Printf(TEXT("piece %d sits at the exit"), Index),
				Exhaust->GetPiece(Index)->GetRelativeTransform().Equals(FTransform::Identity, 0.0));
		}
		TestTrue(TEXT("the root glow sits at the exit"),
			Exhaust->GetRootGlow()->GetRelativeTransform().Equals(FTransform::Identity, 0.0));
		const float UnitsToCm = Exhaust->GetUnitsToCm();
		TestTrue(TEXT("the nozzle glow is 10 cm aft"),
			Exhaust->GetNozzleGlow()->GetRelativeLocation().Equals(FVector(-10.0, 0.0, 0.0), 0.01));
		TestTrue(TEXT("the light is 0.65 prototype units aft"),
			Exhaust->GetLight()->GetRelativeLocation().Equals(FVector(-0.65f * UnitsToCm, 0.0, 0.0), 0.01));
	});

	It("orders the parts for drawing", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		struct FSortEntry
		{
			int32 Rank = 0;
			UPrimitiveComponent* Part = nullptr;
		};

		for (const float ModelRadiusM : { 2.6f, 5.2f })
		{
			Numbers->ModelRadiusM = ModelRadiusM;
			Numbers->NotifyEdited();
			ApplyTuning();
			const float UnitsToCm = Exhaust->GetUnitsToCm();

			for (int32 StateIndex = 0; StateIndex < 2; ++StateIndex)
			{
				const float Burner = StateIndex == 0 ? 0.f : 1.f;
				HoldLevels(0, 1.f, Burner, 0.f, 0.f);

				TArray<FSortEntry> Entries;
				const auto AddPart = [this, &Entries](const int32 Rank, UPrimitiveComponent* Part)
				{
					if (Part)
					{
						TestEqual(*FString::Printf(TEXT("rank %d's sort offset"), Rank),
							Part->TranslucencySortDistanceOffset, 9.5f - Rank, 1e-4f);
						TestEqual(*FString::Printf(TEXT("rank %d's sort priority"), Rank), Part->TranslucencySortPriority, 0);
						if (Part->IsVisible())
						{
							Entries.Add({ Rank, Part });
						}
					}
				};
				AddPart(0, Cast<UPrimitiveComponent>(Exhaust->GetNozzleGlow()));
				AddPart(1, Exhaust->GetRootGlow());
				for (int32 Index = 0; Index < 13; ++Index)
				{
					AddPart(SKKBExhaustComponentSpecDetail::PieceRankTable[Index], Exhaust->GetPiece(Index));
				}
				for (int32 Index = 0; Index < 5; ++Index)
				{
					AddPart(15 + Index, Exhaust->GetSparkle(Index));
				}

				// The whole offset span stays within 20 cm.
				float MinOffset = TNumericLimits<float>::Max();
				float MaxOffset = -TNumericLimits<float>::Max();
				for (const FSortEntry& Entry : Entries)
				{
					MinOffset = FMath::Min(MinOffset, Entry.Part->TranslucencySortDistanceOffset);
					MaxOffset = FMath::Max(MaxOffset, Entry.Part->TranslucencySortDistanceOffset);
				}
				TestTrue(TEXT("the offset span is at most 20 cm"), MaxOffset - MinOffset <= 20.f);

				Entries.Sort([](const FSortEntry& A, const FSortEntry& B) { return A.Rank < B.Rank; });
				for (const SKKBExhaustGolden::FCameraRow& Row : SKKBExhaustGolden::CameraRows)
				{
					const FVector EyeLocal = SKKBExhaustShape::ToUe(
						FVector3d(Row.Eye[0], Row.Eye[1], Row.Eye[2]), UnitsToCm);
					const FVector Eye = Exhaust->GetBoundsParent()->GetComponentTransform().TransformPosition(EyeLocal);
					float PreviousKey = TNumericLimits<float>::Max();
					for (int32 EntryIndex = 0; EntryIndex < Entries.Num(); ++EntryIndex)
					{
						const FSortEntry& Entry = Entries[EntryIndex];
						const float Key = FVector::Dist(Eye, Entry.Part->Bounds.Origin)
							+ Entry.Part->TranslucencySortDistanceOffset;
						if (EntryIndex > 0)
						{
							TestTrue(*FString::Printf(TEXT("camera %s: rank %d draws after rank %d"),
								UTF8_TO_TCHAR(Row.Camera), Entry.Rank, Entries[EntryIndex - 1].Rank),
								PreviousKey > Key + 1e-3f);
						}
						PreviousKey = Key;
					}
				}
			}
		}
	});

	It("draws a boost, then goes dark", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		Run(MakeInput(0.f, false, 1.f, 0.6f), 1.f / 60.f, 0.5f);
		TestTrue(TEXT("the boost ramps the burner"), Exhaust->GetLevels().Burner > 0.5f);
		TestEqual(TEXT("the boost shows Scale's count"), VisiblePieceCount(), 13);
		UMaterialInstanceDynamic* Nozzle = NozzleMid();
		if (TestNotNull(TEXT("the nozzle glow MID"), Nozzle))
		{
			TestTrue(TEXT("the nozzle glow's strength is on"), Scalar(Nozzle, SKKBExhaustMaterialParams::Strength) > 0.f);
		}
		TestTrue(TEXT("the light is on"), Exhaust->GetLight()->IsVisible());
		UMaterialInstanceDynamic* Thruster = ThrusterMid();
		if (TestNotNull(TEXT("the thruster MID"), Thruster))
		{
			TestTrue(TEXT("the thruster is above idle"), Scalar(Thruster, SKKBShipGlow::IntensityParam)
				> Numbers->ExhaustThrusterIdleIntensity + 1e-3f);
		}

		// The boost ends; the stale BoostPower must not keep it lit.
		Run(MakeInput(0.f, false, 0.f, 0.6f), 1.f / 60.f, 0.3f);
		TestEqual(TEXT("everything is hidden"), VisiblePieceCount(), 0);
		TestFalse(TEXT("the root glow is hidden"), Exhaust->GetRootGlow()->IsVisible());
		TestFalse(TEXT("the nozzle glow is hidden"), Exhaust->GetNozzleGlow()->IsVisible());
		for (int32 Index = 0; Index < 5; ++Index)
		{
			TestFalse(*FString::Printf(TEXT("sparkle %d is hidden"), Index), Exhaust->GetSparkle(Index)->IsVisible());
		}
		TestFalse(TEXT("the light is off"), Exhaust->GetLight()->IsVisible());
		if (Thruster)
		{
			CheckThrusterPreheat(Thruster, Exhaust->GetLevels().MotionTimeS, TEXT("the thruster is at rest"));
		}
	});

	It("goes dark on a reset", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		FFlightRawInput Raw;
		Raw.Throttle = 1.f;
		Raw.bAfterburner = true;
		Ship->SetDebugInputOverride(true, Raw);
		TickPawn(1.f / 60.f);
		TestEqual(TEXT("the real input reaches the telemetry"), Ship->GetTelemetry().Throttle, 1.f, 1e-4f);
		for (int32 TickIndex = 0; TickIndex < 12; ++TickIndex)
		{
			TickPawn(1.f / 60.f);
			TickComponent(1.f / 60.f);
		}
		TestTrue(TEXT("mid-burn"), Exhaust->GetLevels().Burner > 0.4f);
		// Mid-warp through the real input path: the rider enters the expressway's corridor with its public StepRide
		// (the expressway specs' hand-sample pattern), then the component's own tick reads the ride state and the
		// telemetry. The warp's speed floor is lowered so the test world's idle speed still warps.
		USKKBExpresswayTuning* RideTuning =
			SKKBExpresswayTest::MakeTuning(GetTransientPackage(), ExpresswayTunings);
		RideExpressway = SKKBExpresswayTest::SpawnExpressway(World, FVector::ZeroVector,
			FVector(200000.0, 0.0, 0.0), RideTuning);
		if (!TestNotNull(TEXT("the expressway"), RideExpressway))
		{
			return;
		}
		Numbers->ExhaustWarpMinSpeedMs = 0.f;
		USKKBExpresswayRiderComponent* Rider = Ship->ExpresswayRider;
		if (!TestNotNull(TEXT("the expressway rider"), Rider))
		{
			return;
		}
		Rider->ResetRide();
		Rider->StepRide(SKKBExpresswayTest::MakeSample(SKKBExhaustComponentSpecDetail::BesideTubePointCm(
			RideExpressway, RideExpressway->GetShape().TubeRadiusCm + 1000.0)));
		Rider->StepRide(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		TestEqual(TEXT("the rider is riding"), Rider->GetRide(), ESKKBExpresswayRide::Riding);
		for (int32 WarpTick = 0; WarpTick < 6; ++WarpTick)
		{
			TickComponent(0.1f);
		}
		TestTrue(TEXT("mid-warp"), Exhaust->GetLevels().WarpMix > 0.9f);
		TestTrue(TEXT("the flame is showing"), VisiblePieceCount() > 0);

		Ship->ResetTo(FTransform(FRotator::ZeroRotator, FVector(100000.0, 20000.0, -50000.0)));
		TestEqual(TEXT("the reset zeroes the throttle"), Exhaust->GetLevels().Throttle, 0.f, 0.f);
		TestEqual(TEXT("and the burner"), Exhaust->GetLevels().Burner, 0.f, 0.f);
		TestEqual(TEXT("and the warp"), Exhaust->GetLevels().WarpMix, 0.f, 0.f);
		TestEqual(TEXT("every piece is hidden at once"), VisiblePieceCount(), 0);
		TestFalse(TEXT("the root glow is hidden"), Exhaust->GetRootGlow()->IsVisible());
		TestFalse(TEXT("the nozzle glow is hidden"), Exhaust->GetNozzleGlow()->IsVisible());
		TestFalse(TEXT("the light is off"), Exhaust->GetLight()->IsVisible());
		UMaterialInstanceDynamic* Thruster = ThrusterMid();
		if (TestNotNull(TEXT("the thruster MID"), Thruster))
		{
			CheckThrusterPreheat(Thruster, Exhaust->GetLevels().MotionTimeS, TEXT("the thruster is at rest"));
		}

		// Released: the next real ticks stay dark.
		Ship->SetDebugInputOverride(true, FFlightRawInput());
		TickPawn(1.f / 60.f);
		TickComponent(1.f / 60.f);
		TestEqual(TEXT("the released trigger keeps it dark"), Exhaust->GetLevels().Throttle, 0.f, 1e-4f);
		TestEqual(TEXT("still dark"), VisiblePieceCount(), 0);
	});

	It("preheats the thruster only at exact rest", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		UMaterialInstanceDynamic* Thruster = ThrusterMid();
		if (!TestNotNull(TEXT("the thruster MID"), Thruster))
		{
			return;
		}
		Exhaust->ResetExhaust();
		CheckThrusterPreheat(Thruster, Exhaust->GetLevels().MotionTimeS, TEXT("after a reset"));

		HoldLevels(0, 0.f, 0.f, 0.f, 0.f, 0.75);
		CheckThrusterPreheat(Thruster, 0.75, TEXT("a zero-level hold"));

		HoldLevels(0, FLT_MIN, 0.f, 0.f, 0.f, 0.5);
		CheckThrusterOldRule(Thruster, Exhaust->GetLevels(), TEXT("the smallest throttle"));
		HoldLevels(0, 0.f, FLT_MIN, 0.f, 0.f, 0.5);
		CheckThrusterOldRule(Thruster, Exhaust->GetLevels(), TEXT("the smallest burner"));
		HoldLevels(0, 0.f, 0.f, FLT_MIN, 0.f, 0.5);
		CheckThrusterOldRule(Thruster, Exhaust->GetLevels(), TEXT("the smallest warp mix"));
	});

	It("pulses the preheat on the motion clock", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		UMaterialInstanceDynamic* Thruster = ThrusterMid();
		if (!TestNotNull(TEXT("the thruster MID"), Thruster))
		{
			return;
		}
		const double PeriodS = Numbers->ExhaustThrusterPreheatPeriodS;
		const float Min = Numbers->ExhaustThrusterPreheatIntensityMin;
		const float Max = Numbers->ExhaustThrusterPreheatIntensityMax;
		struct FPulsePoint
		{
			const TCHAR* Label;
			double MotionTimeS;
			float Expected;
		};
		const FPulsePoint Points[] =
		{
			{ TEXT("time 0 is the minimum"), 0.0, Min },
			{ TEXT("a quarter period is the middle"), PeriodS * 0.25, (Min + Max) * 0.5f },
			{ TEXT("half a period is the maximum"), PeriodS * 0.5, Max },
			{ TEXT("a full period is the minimum again"), PeriodS, Min },
		};
		for (const FPulsePoint& Point : Points)
		{
			HoldLevels(0, 0.f, 0.f, 0.f, 0.f, Point.MotionTimeS);
			TestEqual(Point.Label, Scalar(Thruster, SKKBShipGlow::IntensityParam), Point.Expected, 1e-4f);
		}
	});

	It("leaves the preheat until the flame has run down", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		Run(MakeInput(1.f), 1.f / 30.f, 1.f);
		UMaterialInstanceDynamic* Thruster = ThrusterMid();
		if (!TestNotNull(TEXT("the thruster MID"), Thruster))
		{
			return;
		}
		TestEqual(TEXT("the flame is at full throttle"), Exhaust->GetLevels().Throttle, 1.f, 1e-4f);

		int32 RunDownFrames = 0;
		bool bReachedRest = false;
		for (int32 Frame = 0; Frame < 120 && !bReachedRest; ++Frame)
		{
			Step(MakeInput(0.f), 1.f / 30.f);
			const FSKKBExhaustLevels& Levels = Exhaust->GetLevels();
			if (Levels.Throttle > 0.f)
			{
				++RunDownFrames;
				CheckThrusterOldRule(Thruster, Levels, FString::Printf(TEXT("run-down frame %d"), Frame));
			}
			else
			{
				bReachedRest = true;
				CheckThrusterPreheat(Thruster, Levels.MotionTimeS, TEXT("the first frame at level 0"));
			}
		}
		TestTrue(TEXT("the throttle ran down to exactly 0"), bReachedRest);
		TestTrue(TEXT("the run-down took several frames"), RunDownFrames > 1);
	});

	It("resumes a held flame after a reset", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		// Let the drive reach a non-zero step and time, then hold exactly there: a reset keeps both, so the reset
		// draws rest at the same motion time the hold will draw next.
		Run(MakeInput(0.f), 1.f / 30.f, 0.5f);
		const uint32 LiveStep = Exhaust->GetLevels().Step;
		const double LiveTimeS = Exhaust->GetLevels().MotionTimeS;
		HoldLevels(LiveStep, 1.f, 1.f, 0.f, 0.f, LiveTimeS);
		TestEqual(TEXT("the held flame shows before the reset"), VisiblePieceCount(), 13);
		TestTrue(TEXT("the held root glow shows before the reset"), Exhaust->GetRootGlow()->IsVisible());

		Exhaust->ResetExhaust();
		TestEqual(TEXT("the reset is dark at once"), VisiblePieceCount(), 0);
		TestFalse(TEXT("the reset hides the root glow at once"), Exhaust->GetRootGlow()->IsVisible());

		// The next tick restores the hold; its motion time equals the time the reset drew, so the held draw must invalidate.
		Step(MakeInput(0.f), 1.f / 60.f);
		TestEqual(TEXT("the held flame returns on the next tick"), VisiblePieceCount(), 13);
		TestTrue(TEXT("the held root glow returns"), Exhaust->GetRootGlow()->IsVisible());
	});

	It("redraws a repeated hold after a reset", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		Run(MakeInput(0.f), 1.f / 30.f, 0.5f);
		const uint32 LiveStep = Exhaust->GetLevels().Step;
		const double LiveTimeS = Exhaust->GetLevels().MotionTimeS;
		HoldLevels(LiveStep, 1.f, 1.f, 0.f, 0.f, LiveTimeS);
		TestEqual(TEXT("the held flame shows before the reset"), VisiblePieceCount(), 13);

		Exhaust->ResetExhaust();
		TestEqual(TEXT("the reset is dark at once"), VisiblePieceCount(), 0);
		TestFalse(TEXT("the reset hides the root glow at once"), Exhaust->GetRootGlow()->IsVisible());

		// The same hold again, with no tick in between: the setter itself must draw the pending redraw.
		HoldLevels(LiveStep, 1.f, 1.f, 0.f, 0.f, LiveTimeS);
		TestEqual(TEXT("the repeated hold shows the flame at once"), VisiblePieceCount(), 13);
		TestTrue(TEXT("and the root glow"), Exhaust->GetRootGlow()->IsVisible());
		UMaterialInstanceDynamic* Thruster = ThrusterMid();
		if (TestNotNull(TEXT("the thruster MID"), Thruster))
		{
			const FSKKBExhaustLevels& Levels = Exhaust->GetLevels();
			const FSKKBExhaustColours Held = SKKBExhaustColour::Evaluate(Levels.Throttle, Levels.Burner,
				Levels.AfterburnerMix, Levels.WarpMix, Levels.WarpPhase, *Numbers);
			TestTrue(TEXT("the thruster colour matches the held levels"),
				SKKBExhaustComponentSpecDetail::ColoursNear(Vector(Thruster, SKKBExhaustComponentSpecDetail::ColourParam),
					FMath::Lerp(Numbers->ExhaustThrusterIdleColour, Held.Thruster, Levels.OffFade()), 1e-4f));
			TestFalse(TEXT("which is not the rest colour"),
				SKKBExhaustComponentSpecDetail::ColoursNear(Vector(Thruster, SKKBExhaustComponentSpecDetail::ColourParam),
					Numbers->ExhaustThrusterIdleColour, 1e-3f));
		}
	});

	It("picks up a same-version tuning replacement", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		HoldLevels(5, 1.f, 1.f, 0.f, 0.f);
		UProceduralMeshComponent* Piece = Exhaust->GetPiece(0);
		const FProcMeshSection* Before = Piece ? Piece->GetProcMeshSection(0) : nullptr;
		if (!TestNotNull(TEXT("the central piece's section"), Before))
		{
			return;
		}
		const float ExtentBefore = SKKBExhaustComponentSpecDetail::SectionExtentX(*Before);

		// A replacement tuning with the same size and edit version, but a longer flame: only identity can catch it.
		USKKBShipTuning* Replaced = DuplicateObject<USKKBShipTuning>(Numbers, GetTransientPackage());
		if (!TestNotNull(TEXT("the replacement tuning"), Replaced))
		{
			return;
		}
		Replaced->ModelRadiusM = Numbers->ModelRadiusM;
		Replaced->ExhaustLengthFull = Numbers->ExhaustLengthFull * 2.f;
		TestEqual(TEXT("the replacement keeps the edit version"), Replaced->GetEditVersion(),
			Numbers->GetEditVersion());

		SetShipTuning(Ship, Replaced);
		Ship->ApplyShipTuning();

		const FProcMeshSection* After = Piece->GetProcMeshSection(0);
		if (TestNotNull(TEXT("the held section after the swap"), After))
		{
			TestTrue(TEXT("the geometry follows the replacement tuning"),
				SKKBExhaustComponentSpecDetail::SectionExtentX(*After) > ExtentBefore + 1.f);
		}
	});

	It("rebuilds on an edit under the same hold", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		// One hold; nothing advances its motion time afterwards.
		HoldLevels(5, 1.f, 1.f, 0.f, 0.f);
		UProceduralMeshComponent* Piece = Exhaust->GetPiece(0);
		const FProcMeshSection* Before = Piece ? Piece->GetProcMeshSection(0) : nullptr;
		if (!TestNotNull(TEXT("the central piece's section"), Before))
		{
			return;
		}
		const float ExtentBefore = SKKBExhaustComponentSpecDetail::SectionExtentX(*Before);
		const int32 UploadsBefore = Exhaust->GetRebuildCountForTest();

		// The same tuning object records an edit; the hold does not change.
		Numbers->ExhaustLengthFull *= 2.f;
		Numbers->NotifyEdited();
		HoldLevels(5, 1.f, 1.f, 0.f, 0.f);

		// The edit-version trigger alone must submit every visible section again, and the central piece's tail must
		// follow the edited length.
		TestEqual(TEXT("the edit uploads the visible sections under the same hold"),
			Exhaust->GetRebuildCountForTest(), UploadsBefore + 14);
		const FProcMeshSection* After = Piece->GetProcMeshSection(0);
		if (TestNotNull(TEXT("the held section after the edit"), After))
		{
			TestTrue(TEXT("the central tail extent grows with the edited length"),
				SKKBExhaustComponentSpecDetail::SectionExtentX(*After) > ExtentBefore + 1.f);
		}
	});

	It("rebuilds on a units change under the same hold", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		HoldLevels(5, 1.f, 1.f, 0.f, 0.f);
		UProceduralMeshComponent* Piece = Exhaust->GetPiece(0);
		const FProcMeshSection* Before = Piece ? Piece->GetProcMeshSection(0) : nullptr;
		if (!TestNotNull(TEXT("the central piece's section"), Before))
		{
			return;
		}
		const uint32 EditVersion = Numbers->GetEditVersion();
		const float UnitsBefore = Exhaust->GetUnitsToCm();
		const float ExtentBefore = SKKBExhaustComponentSpecDetail::SectionExtentX(*Before);
		const int32 UploadsBefore = Exhaust->GetRebuildCountForTest();

		// Only the units input changes: the same tuning object, no edit notification (so the edit version stays) and the
		// same hold, pumped through the component without a step.
		Numbers->ModelRadiusM = 2.f * Numbers->ModelRadiusM;
		TestTrue(TEXT("the ship still uses the same tuning"), Ship->GetShipNumbers() == Numbers);
		TestEqual(TEXT("the edit version stays put"), Numbers->GetEditVersion(), EditVersion);
		HoldLevels(5, 1.f, 1.f, 0.f, 0.f);

		// The units trigger alone must submit the visible sections at the new scale.
		const float UnitsAfter = Exhaust->GetUnitsToCm();
		TestEqual(TEXT("the units double"), UnitsAfter, 2.f * UnitsBefore, 1e-3f);
		TestEqual(TEXT("the units change uploads the visible sections"),
			Exhaust->GetRebuildCountForTest(), UploadsBefore + 14);
		const FProcMeshSection* After = Piece->GetProcMeshSection(0);
		if (TestNotNull(TEXT("the held section after the resize"), After))
		{
			TestEqual(TEXT("the section vertices scale with the units"),
				SKKBExhaustComponentSpecDetail::SectionExtentX(*After), 2.f * ExtentBefore, 0.01f);
		}
		UMaterialInstanceDynamic* Mid = PieceMid(0);
		if (TestNotNull(TEXT("the flame MID"), Mid))
		{
			TestEqual(TEXT("the flame MID's UnitsToCm is the new value"),
				Scalar(Mid, SKKBExhaustMaterialParams::UnitsToCm), UnitsAfter, 1e-4f);
		}
	});

	It("rebuilds for a tuning that reuses a collected one's address", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		HoldLevels(5, 1.f, 1.f, 0.f, 0.f);
		UProceduralMeshComponent* Piece = Exhaust->GetPiece(0);
		UStaticMesh* CubeHull = MakeHullCopy(TEXT("SKKBExhaustReuseCube"), false);
		if (!TestNotNull(TEXT("the central piece"), Piece) || !TestNotNull(TEXT("the engine-cube hull"), CubeHull))
		{
			return;
		}
		// The collection below frees whatever nothing references: keep the fixture's own objects alive.
		const TStrongObjectPtr<USKKBShipTuning> KeepNumbers(Numbers);
		const TStrongObjectPtr<UStaticMesh> KeepHull(CubeHull);

		const auto CentralExtent = [Piece]()
		{
			const FProcMeshSection* Section = Piece->GetProcMeshSection(0);
			return Section ? SKKBExhaustComponentSpecDetail::SectionExtentX(*Section) : -1.f;
		};

		// Tuning A: the same size and edit version as the fixture's numbers, so only its identity tells them apart.
		USKKBShipTuning* Built = DuplicateObject<USKKBShipTuning>(Numbers, GetTransientPackage());
		if (!TestNotNull(TEXT("the first tuning"), Built))
		{
			return;
		}
		SetShipTuning(Ship, Built);
		Ship->ApplyShipTuning();
		float PreviousExtent = CentralExtent();
		TestTrue(TEXT("the first tuning built the held geometry"), PreviousExtent > 0.f);

		// Each round: the hull goes ineligible with the built tuning still the cache's, that tuning is replaced and
		// collected, a new tuning (sometimes in the freed slot) arrives with the same version and size, the hull returns.
		int32 ReusedRounds = 0;
		constexpr int32 MaxRounds = 8;
		for (int32 Round = 1; Round <= MaxRounds; ++Round)
		{
			SwapHull(CubeHull);
			TestFalse(TEXT("the cube hull is not eligible"), Exhaust->HasParts());
			SetShipTuning(Ship, Numbers);
			Ship->ApplyShipTuning();
			const void* CollectedAddress = Built;
			Built = nullptr;
			CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);

			USKKBShipTuning* Next = DuplicateObject<USKKBShipTuning>(Numbers, GetTransientPackage());
			if (!TestNotNull(TEXT("the next tuning"), Next))
			{
				return;
			}
			Next->ExhaustLengthFull = Numbers->ExhaustLengthFull * (1.f + 0.5f * Round);
			const bool bReused = static_cast<const void*>(Next) == CollectedAddress;
			SetShipTuning(Ship, Next);
			SwapHull(OriginalHullMesh);
			TestTrue(TEXT("the scout is eligible again"), Exhaust->HasParts());
			TestTrue(*FString::Printf(TEXT("round %d: the geometry follows the new tuning (address reused: %s)"), Round,
				bReused ? TEXT("yes") : TEXT("no")), CentralExtent() > PreviousExtent + 0.5f);
			PreviousExtent = CentralExtent();
			Built = Next;
			if (bReused)
			{
				++ReusedRounds;
				break;
			}
		}
		// The allocator decides whether a new object lands in the freed slot; the assertion above holds either way.
		if (ReusedRounds == 0)
		{
			AddInfo(TEXT("No new tuning got a collected one's address, so the address-reuse case was not exercised."));
		}
		else
		{
			AddInfo(TEXT("A new tuning reused a collected one's address."));
		}
	});

	It("regrows after a teleport", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		FFlightRawInput Raw;
		Raw.Throttle = 1.f;
		Ship->SetDebugInputOverride(true, Raw);
		TickPawn(1.f / 60.f);
		for (int32 TickIndex = 0; TickIndex < 12; ++TickIndex)
		{
			TickPawn(1.f / 60.f);
			TickComponent(1.f / 60.f);
		}
		TestTrue(TEXT("the flame is showing"), VisiblePieceCount() > 0);

		Ship->TeleportTo(FTransform(FRotator::ZeroRotator, FVector(100000.0, 20000.0, -50000.0)));
		TestEqual(TEXT("a teleport zeroes the levels at once"), Exhaust->GetLevels().Throttle, 0.f, 0.f);
		TestEqual(TEXT("and hides every piece at once"), VisiblePieceCount(), 0);

		for (int32 TickIndex = 0; TickIndex < 6; ++TickIndex)
		{
			TickPawn(1.f / 60.f);
			TickComponent(1.f / 60.f);
		}
		TestEqual(TEXT("0.1 s of rise after the jump"), Exhaust->GetLevels().Throttle, 0.22f, 1e-3f);
	});

	It("wins over a glow reapply", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		Run(MakeInput(0.5f), 1.f / 30.f, 1.f);
		UMaterialInstanceDynamic* Thruster = ThrusterMid();
		if (!TestNotNull(TEXT("the thruster MID"), Thruster))
		{
			return;
		}
		TestEqual(TEXT("the exhaust rule's value at half throttle"), Scalar(Thruster, SKKBShipGlow::IntensityParam),
			1.1f, 1e-4f);

		Numbers->GlowThrusterIntensity = 3.f;
		Numbers->NotifyEdited();
		ApplyTuning();
		TestEqual(TEXT("the same call shows the new value"), Scalar(Thruster, SKKBShipGlow::IntensityParam), 1.6f, 1e-4f);
		const FSKKBExhaustLevels& Levels = Exhaust->GetLevels();
		const FSKKBExhaustColours Colours = SKKBExhaustColour::Evaluate(Levels.Throttle, Levels.Burner,
			Levels.AfterburnerMix, Levels.WarpMix, Levels.WarpPhase, *Numbers);
		TestTrue(TEXT("and the exhaust rule's colour"),
			SKKBExhaustComponentSpecDetail::ColoursNear(Vector(Thruster, SKKBExhaustComponentSpecDetail::ColourParam),
				Colours.Thruster, 1e-4f));

		// Swap the hull mesh: the glow rebuilds its MIDs, and the next step writes to the new one.
		UStaticMesh* Swapped = MakeHullCopy(TEXT("SKKBExhaustGlowSwap"), true);
		if (!TestNotNull(TEXT("the swapped hull"), Swapped))
		{
			return;
		}
		SwapHull(Swapped);
		UMaterialInstanceDynamic* NewThruster = ThrusterMid();
		if (!TestNotNull(TEXT("the rebuilt thruster MID"), NewThruster))
		{
			return;
		}
		TestTrue(TEXT("the glow rebuilt the MID"), NewThruster != Thruster);
		// Move the input after the synchronous refresh: only the ticks after the swap can write the new value.
		Run(MakeInput(1.f), 1.f / 30.f, 1.f);
		TestEqual(TEXT("the ramp reached full throttle"), Exhaust->GetLevels().Throttle, 1.f, 1e-4f);
		TestEqual(TEXT("the next steps write the new MID"), Scalar(NewThruster, SKKBShipGlow::IntensityParam),
			Numbers->GlowThrusterIntensity, 1e-4f);
		const FSKKBExhaustLevels& NewLevels = Exhaust->GetLevels();
		const FSKKBExhaustColours NewColours = SKKBExhaustColour::Evaluate(NewLevels.Throttle, NewLevels.Burner,
			NewLevels.AfterburnerMix, NewLevels.WarpMix, NewLevels.WarpPhase, *Numbers);
		TestTrue(TEXT("and the new MID gets the colour"),
			SKKBExhaustComponentSpecDetail::ColoursNear(Vector(NewThruster, SKKBExhaustComponentSpecDetail::ColourParam),
				NewColours.Thruster, 1e-4f));
	});

	It("warns once", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Exhaust->FlameMaterial = nullptr;
		SKKBExhaustTest::FLogCapture Capture(TEXT("LogSKKBShip"));
		// The warning is the subject here: record it as expected so the automation report does not flag the test.
		AddExpectedMessage(TEXT("the exhaust materials"), ELogVerbosity::Warning,
			EAutomationExpectedMessageFlags::Contains, 1, /*IsRegex*/ false);
		Begin();
		for (int32 StepIndex = 0; StepIndex < 10; ++StepIndex)
		{
			Step(MakeInput(0.5f), 1.f / 30.f);
		}
		// An expected message is logged at Verbose, so count by text, not by the warning verbosity.
		int32 MissingWarningCount = 0;
		for (const SKKBExhaustTest::FLogCapture::FLine& Line : Capture.Lines())
		{
			MissingWarningCount += Line.Text.Contains(TEXT("FlameMaterial")) ? 1 : 0;
		}
		TestEqual(TEXT("exactly one warning for the missing material"), MissingWarningCount, 1);
		TestNull(TEXT("the flame pieces are skipped"), Exhaust->GetPiece(0));
		TestNotNull(TEXT("the root glow still works"), Exhaust->GetRootGlow());
		TestTrue(TEXT("the root glow shows"), Exhaust->GetRootGlow()->IsVisible());
		TestTrue(TEXT("the nozzle glow still works"), Exhaust->GetNozzleGlow()->IsVisible());
		TestTrue(TEXT("the light still works"), Exhaust->GetLight()->IsVisible());
	});

	It("holds for captures", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		HoldLevels(5, 1.f, 1.f, 0.5f, 0.25f);
		const auto CheckHold = [this]()
		{
			const FSKKBExhaustLevels& Levels = Exhaust->GetLevels();
			TestEqual(TEXT("the held step"), static_cast<int32>(Levels.Step), 5);
			TestEqual(TEXT("the held throttle"), Levels.Throttle, 1.f, 0.f);
			TestEqual(TEXT("the held burner"), Levels.Burner, 1.f, 0.f);
			TestEqual(TEXT("the held warp mix"), Levels.WarpMix, 0.5f, 0.f);
			TestEqual(TEXT("the held warp phase"), Levels.WarpPhase, 0.25f, 0.f);
		};
		CheckHold();
		Step(MakeInput(0.f, false), 0.1f);
		CheckHold();
		TestEqual(TEXT("the held roll shows all 13 pieces"), VisiblePieceCount(), 13);

		// Re-applying the same hold is not a redraw: the cache inputs did not change.
		const int32 HeldRebuilds = Exhaust->GetRebuildCountForTest();
		HoldLevels(5, 1.f, 1.f, 0.5f, 0.25f);
		TestEqual(TEXT("an identical hold does not redraw"), Exhaust->GetRebuildCountForTest(), HeldRebuilds);

		const float IntensityBefore = Scalar(ThrusterMid(), SKKBShipGlow::IntensityParam);
		const FLinearColor ColourBefore = Vector(ThrusterMid(), SKKBExhaustComponentSpecDetail::ColourParam);
		Exhaust->SetCaptureParts(8);
		TestEqual(TEXT("only the light is left"), VisiblePieceCount(), 0);
		TestFalse(TEXT("the root glow is masked out"), Exhaust->GetRootGlow()->IsVisible());
		TestFalse(TEXT("the nozzle glow is masked out"), Exhaust->GetNozzleGlow()->IsVisible());
		for (int32 Index = 0; Index < 5; ++Index)
		{
			TestFalse(*FString::Printf(TEXT("sparkle %d is masked out"), Index), Exhaust->GetSparkle(Index)->IsVisible());
		}
		TestTrue(TEXT("the light is not masked out"), Exhaust->GetLight()->IsVisible());
		TestEqual(TEXT("the thruster is unchanged"), Scalar(ThrusterMid(), SKKBShipGlow::IntensityParam),
			IntensityBefore, 1e-6f);
		TestTrue(TEXT("its colour is unchanged"),
			SKKBExhaustComponentSpecDetail::ColoursNear(Vector(ThrusterMid(), SKKBExhaustComponentSpecDetail::ColourParam),
				ColourBefore, 1e-6f));

		Exhaust->SetDebugCoverage(true);
		for (int32 Index = 0; Index < 13; ++Index)
		{
			TestEqual(*FString::Printf(TEXT("piece %d's coverage flag"), Index),
				Scalar(PieceMid(Index), SKKBExhaustMaterialParams::DebugCoverage), 1.f, 0.f);
		}
		TestEqual(TEXT("the root glow's coverage flag"),
			Scalar(RootMid(), SKKBExhaustMaterialParams::DebugCoverage), 1.f, 0.f);

		Exhaust->SetHold(TOptional<FSKKBExhaustLevels>());
		Step(MakeInput(1.f), 0.1f);
		TestEqual(TEXT("the live input is back"), Exhaust->GetLevels().Throttle, 0.22f, 1e-3f);
	});

	It("writes the burner mix and each piece's packet span to the piece materials", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		FSKKBExhaustLevels Held;
		Held.Throttle = 1.f;
		Held.Burner = 1.f;
		Held.AfterburnerMix = 0.6f;
		Held.MotionTimeS = 1.0;
		Exhaust->SetHold(Held);

		const FSKKBExhaustFrame Expected = ExpectedFrame();
		int32 PiecesWithPacket = 0;
		for (int32 Index = 0; Index < SKKBExhaustShape::PieceCount; ++Index)
		{
			const FSKKBExhaustPiece& Piece = Expected.Pieces[Index];
			const FString Label = FString::Printf(TEXT("piece %d"), Index);
			TestEqual(Label + TEXT(": the burner mix"),
				Scalar(PieceMid(Index), SKKBExhaustMaterialParams::AfterburnerMix), 0.6f, 1e-6f);
			TestEqual(Label + TEXT(": the packet start"), Scalar(PieceMid(Index), SKKBExhaustMaterialParams::PacketStart),
				Piece.Packet.IsSet() ? static_cast<float>(Piece.Packet->Start) : 0.f, 1e-6f);
			TestEqual(Label + TEXT(": the packet end"), Scalar(PieceMid(Index), SKKBExhaustMaterialParams::PacketEnd),
				Piece.Packet.IsSet() ? static_cast<float>(Piece.Packet->End) : 1.f, 1e-6f);
			PiecesWithPacket += Piece.Packet.IsSet() ? 1 : 0;
		}
		TestTrue(TEXT("the held frame has detached packets, so the check is not trivial"), PiecesWithPacket > 0);
		TestTrue(TEXT("the central piece has no packet, so it keeps the whole span"),
			!Expected.Pieces[0].Packet.IsSet());
	});

	It("draws the held motion time", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		const double TimesS[2] = { 11.0 / 60.0, 12.0 / 60.0 };
		const int32 SampledPieces[2] = { 0, 1 };
		TArray<FVector> Drawn[2][2];
		for (int32 TimeIndex = 0; TimeIndex < 2; ++TimeIndex)
		{
			HoldLevels(0, 1.f, 0.f, 0.f, 0.f, TimesS[TimeIndex]);
			FSKKBExhaustFrame Expected = SKKBExhaustShape::Scale(
				SKKBExhaustShape::LifecycleRoll(TimesS[TimeIndex]), 1.f, 0.f, *Numbers);
			SKKBExhaustShape::FocusFlare(Expected, 0.f, 0.f, *Numbers);
			for (int32 SampleIndex = 0; SampleIndex < 2; ++SampleIndex)
			{
				const int32 PieceIndex = SampledPieces[SampleIndex];
				const FString Label = FString::Printf(TEXT("piece %d at %.4f s"), PieceIndex, TimesS[TimeIndex]);
				const TArray<FVector> Vertices = PieceVertices(PieceIndex);
				Drawn[TimeIndex][SampleIndex] = Vertices;
				FSKKBExhaustMeshData Mesh;
				SKKBExhaustShape::BuildPiece(Expected.Pieces[PieceIndex], Exhaust->GetUnitsToCm(), Mesh);
				if (!TestEqual(Label + TEXT(" vertex count"), Vertices.Num(), Mesh.Positions.Num()))
				{
					continue;
				}
				const int32 Last = Vertices.Num() - 1;
				for (const int32 VertexIndex : { 0, Last / 4, Last / 2, 3 * Last / 4, Last })
				{
					TestTrue(FString::Printf(TEXT("%s vertex %d is the lifecycle's"), *Label, VertexIndex),
						Vertices[VertexIndex].Equals(Mesh.Positions[VertexIndex], 1e-4));
				}
			}
		}
		for (int32 SampleIndex = 0; SampleIndex < 2; ++SampleIndex)
		{
			TestTrue(*FString::Printf(TEXT("piece %d differs between the two motion times"), SampledPieces[SampleIndex]),
				Drawn[0][SampleIndex] != Drawn[1][SampleIndex]);
		}
	});

	It("draws the same mesh for the same hold", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		HoldLevels(3, 1.f, 0.f, 0.f, 0.f, 0.25);
		const TArray<FVector> First = PieceVertices(1);
		HoldLevels(7, 1.f, 0.f, 0.f, 0.f, 0.5);
		const TArray<FVector> Other = PieceVertices(1);
		HoldLevels(3, 1.f, 0.f, 0.f, 0.f, 0.25);
		TestTrue(TEXT("the other hold drew another mesh"), Other != First);
		TestTrue(TEXT("the same hold draws the same vertices"), PieceVertices(1) == First);
	});

	It("keeps re-rolling the sparkles on the step", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Numbers->bExhaustBurnerSparkles = true;
		Begin();
		const uint32 Steps[2] = { 3, 4 };
		TArray<FVector> Vertices[2];
		FVector Locations[2][SKKBExhaustShape::SparkleCount];
		for (int32 StepIndex = 0; StepIndex < 2; ++StepIndex)
		{
			HoldLevels(Steps[StepIndex], 1.f, 1.f, 0.f, 0.f, 0.25);
			Vertices[StepIndex] = PieceVertices(1);
			const FSKKBExhaustRoll Stepped = SKKBExhaustShape::Roll(Steps[StepIndex]);
			for (int32 Index = 0; Index < SKKBExhaustShape::SparkleCount; ++Index)
			{
				const FString Label = FString::Printf(TEXT("step %u sparkle %d"), Steps[StepIndex], Index);
				const UMaterialBillboardComponent* Sparkle = Exhaust->GetSparkle(Index);
				if (!TestNotNull(*Label, Sparkle))
				{
					continue;
				}
				Locations[StepIndex][Index] = Sparkle->GetRelativeLocation();
				const FSKKBExhaustRolledSparkle& Rolled = Stepped.Sparkles[Index];
				TestEqual(Label + TEXT(" location follows the step's roll"), Locations[StepIndex][Index],
					SKKBExhaustShape::ToUe(FVector3d(Rolled.X, Rolled.Y, Rolled.Z), Exhaust->GetUnitsToCm()), 1e-3f);
				TestEqual(Label + TEXT(" visibility follows the step's roll"), Sparkle->IsVisible(), Rolled.bActive);
			}
		}
		bool bAnySparkleMoved = false;
		for (int32 Index = 0; Index < SKKBExhaustShape::SparkleCount; ++Index)
		{
			bAnySparkleMoved |= !Locations[0][Index].Equals(Locations[1][Index], 1e-3);
		}
		TestTrue(TEXT("the sparkles change with the step"), bAnySparkleMoved);
		TestTrue(TEXT("the piece keeps its vertices at the same motion time"), Vertices[0] == Vertices[1]);
	});

	It("ticks from the ship", [this]()
	{
		if (!Ship || !Exhaust || !Numbers || !Ship->ModelMotion)
		{
			return;
		}
		Begin();
		FFlightRawInput Raw;
		Raw.Throttle = 1.f;
		Ship->SetDebugInputOverride(true, Raw);
		TickPawn(1.f / 60.f);
		TestEqual(TEXT("the trigger reaches the telemetry"), Ship->GetTelemetry().Throttle, 1.f, 1e-4f);
		TickComponent(0.25f);
		TestEqual(TEXT("the component ramps on its own tick"), Exhaust->GetLevels().Throttle, 0.55f, 1e-3f);

		TestEqual(TEXT("post physics"), static_cast<int32>(Exhaust->PrimaryComponentTick.TickGroup),
			static_cast<int32>(TG_PostPhysics));
		TestTrue(TEXT("after the ship"), SKKBExhaustComponentSpecDetail::HasPrerequisite(
			Exhaust->PrimaryComponentTick, Ship->PrimaryActorTick));
		TestTrue(TEXT("after the model motion"), SKKBExhaustComponentSpecDetail::HasPrerequisite(
			Exhaust->PrimaryComponentTick, Ship->ModelMotion->PrimaryComponentTick));
	});

	It("scales with the model", [this]()
	{
		if (!Ship || !Exhaust || !Numbers)
		{
			return;
		}
		Begin();
		const float UnitsToCm1 = Exhaust->GetUnitsToCm();
		USphereComponent* Bounds = Exhaust->GetBoundsParent();
		if (!TestNotNull(TEXT("the bounds parent"), Bounds))
		{
			return;
		}
		TestEqual(TEXT("the measured units at 2.6 m"), UnitsToCm1, SKKBExhaustNozzle::UnitsToCm(2.6f), 1e-4f);
		const float NozzleHalf1 = Exhaust->GetNozzleGlow()->Elements[0].BaseSizeX;
		const float SparkleHalf1 = Exhaust->GetSparkle(0)->Elements[0].BaseSizeX;
		const float LightRadius1 = Exhaust->GetLight()->AttenuationRadius;

		Numbers->ModelRadiusM = 5.2f;
		Numbers->NotifyEdited();
		ApplyTuning();
		const float UnitsToCm2 = Exhaust->GetUnitsToCm();
		TestEqual(TEXT("the units double"), UnitsToCm2, 2.f * UnitsToCm1, 1e-3f);
		TestEqual(TEXT("the nozzle glow doubles"), Exhaust->GetNozzleGlow()->Elements[0].BaseSizeX, 2.f * NozzleHalf1, 0.01f);
		TestEqual(TEXT("the sparkles double"), Exhaust->GetSparkle(0)->Elements[0].BaseSizeX, 2.f * SparkleHalf1, 0.01f);
		TestEqual(TEXT("the light's radius doubles"), Exhaust->GetLight()->AttenuationRadius, 2.f * LightRadius1, 0.01f);
		TestEqual(TEXT("the light's offset doubles with the units"),
			static_cast<float>(Exhaust->GetLight()->GetRelativeLocation().X), -0.65f * UnitsToCm2, 0.01f);
		TestTrue(TEXT("the bounds base radius follows the units"),
			Bounds->GetUnscaledSphereRadius() >= 20.f * UnitsToCm2 - 0.01f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

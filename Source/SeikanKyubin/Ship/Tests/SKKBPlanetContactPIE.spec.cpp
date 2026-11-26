#include "Misc/AutomationTest.h"

// The planet and star contact in real Chaos physics: the ship flies PIE sessions on /Game/World/L_PlanetCollisionTest
// (built by make_test_level.py: one star, a static planet, an orbiting planet, a planet 1.5 m from the world boundary and
// one BlockAll cube) and the checks read the physics-thread trace (skkb.PlanetContact.Trace), not the game-thread samples.
// PIE exists only in an editor build.
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/ScopeLock.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "Score/SKKBScoreComponent.h"
#include "Score/ScoreComboParams.h"
#include "Ship/SKKBPlanetContact.h"
#include "Ship/SKKBShipContactCallback.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/Tests/SKKBPlanetContactTestListener.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarCollision.h"
#include "Stellar/StellarSystemActor.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UObject/Package.h"
#include "World/WorldBoundaryActor.h"

namespace SKKBPlanetContactPIE
{
	const TCHAR* const TestMapPath = TEXT("/Game/World/L_PlanetCollisionTest");
	const TCHAR* const MainMapPath = TEXT("/Game/World/L_SolarSystem");
	const TCHAR* const BlockReason = TEXT("PlanetContactPIE");

	/** The ids make_test_level.py gave the bodies of DA_StellarSystem_CollisionTest. */
	const FName StarId(TEXT("star-0"));
	const FName StaticPlanetId(TEXT("planet-0"));
	const FName OrbitingPlanetId(TEXT("planet-1"));
	const FName SqueezePlanetId(TEXT("planet-2"));
	/** The tag make_test_level.py gave the BlockAll cube: the level also holds the main map's sky mesh, a static mesh actor too. */
	const FName CubeTag(TEXT("PlanetContactCube"));

	/** Wall-clock bounds of the waits, in seconds. */
	constexpr double PieStartTimeoutS = 90.0;
	constexpr double ShipTimeoutS = 30.0;
	constexpr double PieEndTimeoutS = 30.0;
	constexpr double TouchTimeoutS = 8.0;

	/** The solver's step, not 1/120: AsyncFixedTimeStepSize. */
	double AsyncStepS() { return UPhysicsSettings::Get()->AsyncFixedTimeStepSize; }

	using FResolve = PlanetContactMath::FResolveTrace;
	using FStepTrace = SKKBShipContact::FStepTrace;

	/**
	 * Set SKKB_PLANET_CONTACT_PIE_BODY_STAGE_OFF=1 to run every case with skkb.PlanetContact.Enable 0: the ship then
	 * passes into the planets and the cases fail (the RED run). Unset, the cases run with the contact on.
	 */
	bool IsBodyStageSwitchedOff()
	{
		return FPlatformMisc::GetEnvironmentVariable(TEXT("SKKB_PLANET_CONTACT_PIE_BODY_STAGE_OFF")) == TEXT("1");
	}

	/** The first PIE world, or null while PIE has not created one. */
	UWorld* FindPieWorld()
	{
		if (!GEngine)
		{
			return nullptr;
		}
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	/** Collects the alignment lines skkb.PlanetContact.LogAlignment logs: "... worst 0.123 cm (token 3, ...". */
	class FAlignmentCapture : public FOutputDevice
	{
	public:
		virtual void Serialize(const TCHAR* Message, ELogVerbosity::Type, const FName& Category) override
		{
			static const FName ShipLog(TEXT("LogSKKBShip"));
			static const FString Key(TEXT("planet contact alignment: worst "));
			if (Category != ShipLog)
			{
				return;
			}
			const FString Text(Message);
			const int32 At = Text.Find(Key);
			if (At == INDEX_NONE)
			{
				return;
			}
			FScopeLock Lock(&Mutex);
			Lines.Add(Text);
			WorstCm.Add(FCString::Atod(*Text + At + Key.Len()));
		}

		TArray<double> GetWorstCm() const
		{
			FScopeLock Lock(&Mutex);
			return WorstCm;
		}
		TArray<FString> GetLines() const
		{
			FScopeLock Lock(&Mutex);
			return Lines;
		}

	private:
		mutable FCriticalSection Mutex;
		TArray<double> WorstCm;
		TArray<FString> Lines;
	};

	/** The state one case shares between its steps. Weak, because PIE tears its objects down. */
	struct FCase
	{
		FAutomationTestBase* Test = nullptr;
		FString Name;
		double TargetHz = 60.0;
		TWeakObjectPtr<ASKKBShipPawn> Ship;
		bool bSetUp = false;
		bool bAborted = false;
		bool bFinished = false;

		double AsyncDtS = 1.0 / 120.0;

		/** Every physics step since set-up, by StepStart; deduplicated. */
		TArray<FStepTrace> Steps;
		double LastStepStart = -1.0e30;
		/** The game-thread delta of every frame since set-up. */
		TArray<double> FrameDts;
		int32 FramesSincePlace = 0;
		double GenerationMatchedAtStep = -1.0e30;
		bool bGenerationMatched = false;
		/** Index into Steps from which the measurements count: set when the ship is ready at its start pose. */
		int32 MeasureFrom = 0;
		int32 MeasureFromFrame = 0;
		/** Index into FrameDts from which the alignment log counts: set when LogAlignment is switched on. */
		int32 AlignmentFromFrame = 0;

		/** Every OnContact the ship sent since set-up, with the world time it arrived. */
		TArray<FFlightContactEvent> Events;
		TArray<double> EventTimes;

		USKKBPlanetContactTestListener* Listener = nullptr;
		TArray<TPair<FString, FString>> SavedCVars;
		/** UPhysicsSettings::MaxPhysicsDeltaTime as the case found it; set while the case has raised it. */
		TOptional<float> SavedMaxPhysicsDeltaTime;
		/** Restores the setting when PIE ends, whether or not the case got to its Cleanup (a stopped run, a killed worker). */
		FDelegateHandle EndPieHandle;
		bool bBlockedAutoLevel = false;
		bool bOverrodeInput = false;
		/** The case is about the engine's clamp on the physics delta: SetUp leaves it alone. */
		bool bKeepPhysicsClamp = false;
		TUniquePtr<FAlignmentCapture> Alignment;

		/** Scratch some cases share. */
		double MarkS = 0.0;
		int32 MarkFrame = 0;

		void Fail(const FString& Message)
		{
			Test->AddError(FString::Printf(TEXT("%s: %s"), *Name, *Message));
			bAborted = true;
		}

		void Info(const FString& Message) const
		{
			UE_LOG(LogTemp, Display, TEXT("PlanetContactPIE[%s]: %s"), *Name, *Message);
			Test->AddInfo(FString::Printf(TEXT("%s: %s"), *Name, *Message));
		}

		void SetCVar(const TCHAR* VariableName, const FString& Value)
		{
			IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(VariableName);
			if (!Variable)
			{
				Fail(FString::Printf(TEXT("console variable %s does not exist"), VariableName));
				return;
			}
			SavedCVars.Add({VariableName, Variable->GetString()});
			Variable->Set(*Value, ECVF_SetByCode);
		}

		~FCase()
		{
			RestoreMaxPhysicsDeltaTime();
		}

		/**
		 * Raises the engine's clamp on the physics delta (UWorld::SetupPhysicsTickFunctions) until the case ends: it is 1/30 s,
		 * and a frame longer than that moves the planets by the full game dt while physics advances 1/30 s, so a game-time
		 * expectation (the orbital speed, the alignment bound) fails at random. There is no p.MaxPhysicsDeltaTime
		 * variable to set (the engine only looks it up); the setting itself is the knob. UPhysicsSettings is a
		 * default-config object, so a value left behind in the editor would reach Config/DefaultEngine.ini with the next
		 * save from Project Settings: the old value is logged, and restored by Cleanup or, if PIE is stopped first, by EndPIE.
		 */
		void RaiseMaxPhysicsDeltaTime(float NewMaxS)
		{
			UPhysicsSettings* Settings = UPhysicsSettings::Get();
			if (!SavedMaxPhysicsDeltaTime.IsSet())
			{
				SavedMaxPhysicsDeltaTime = Settings->MaxPhysicsDeltaTime;
				Info(FString::Printf(TEXT("UPhysicsSettings::MaxPhysicsDeltaTime was %.5f s; raised to %.5f s until the case ends or PIE stops"),
					Settings->MaxPhysicsDeltaTime, NewMaxS));
				EndPieHandle = FEditorDelegates::EndPIE.AddLambda([this](const bool) { RestoreMaxPhysicsDeltaTime(); });
			}
			Settings->MaxPhysicsDeltaTime = NewMaxS;
		}

		/** Puts the physics clamp back and unbinds EndPIE. Safe to call twice. */
		void RestoreMaxPhysicsDeltaTime()
		{
			if (SavedMaxPhysicsDeltaTime.IsSet())
			{
				UPhysicsSettings::Get()->MaxPhysicsDeltaTime = SavedMaxPhysicsDeltaTime.GetValue();
				SavedMaxPhysicsDeltaTime.Reset();
			}
			if (EndPieHandle.IsValid())
			{
				FEditorDelegates::EndPIE.Remove(EndPieHandle);
				EndPieHandle.Reset();
			}
		}

		UWorld* GetWorld() const { return Ship.IsValid() ? Ship->GetWorld() : nullptr; }
		double TimeS() const { return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0; }

		/** Called once per frame before the steps: copies the new physics steps into Steps. */
		void Poll()
		{
			ASKKBShipPawn* Pawn = Ship.Get();
			if (!Pawn)
			{
				return;
			}
			FrameDts.Add(GetWorld()->GetDeltaSeconds());
			++FramesSincePlace;
			for (const FStepTrace& Step : Pawn->GetPlanetContactTraceForTest())
			{
				if (Step.StepStart > LastStepStart + 1.0e-9)
				{
					Steps.Add(Step);
					LastStepStart = Step.StepStart;
				}
			}
		}

		void Cleanup()
		{
			if (ASKKBShipPawn* Pawn = Ship.Get())
			{
				if (Listener)
				{
					Pawn->OnContact.RemoveAll(Listener);
				}
				if (bBlockedAutoLevel)
				{
					Pawn->UnblockInput(BlockReason);
				}
				if (bOverrodeInput)
				{
					Pawn->SetDebugInputOverride(false, FFlightRawInput());
				}
			}
			if (Listener)
			{
				Listener->OnContactHook = nullptr;
				Listener->RemoveFromRoot();
				Listener = nullptr;
			}
			for (int32 Index = SavedCVars.Num() - 1; Index >= 0; --Index)
			{
				if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*SavedCVars[Index].Key))
				{
					Variable->Set(*SavedCVars[Index].Value, ECVF_SetByCode);
				}
			}
			SavedCVars.Reset();
			RestoreMaxPhysicsDeltaTime();
			if (Alignment)
			{
				GLog->RemoveOutputDevice(Alignment.Get());
				Alignment.Reset();
			}
			bBlockedAutoLevel = false;
			bOverrodeInput = false;
		}
	};

	struct FStep
	{
		const TCHAR* Name = TEXT("");
		double TimeoutS = 20.0;
		TFunction<bool(FCase&)> Run;
		double StartWall = -1.0;
	};

	/** The player's ship, once the PIE world has one, within wall-clock bounds. */
	class FWaitForShipCommand : public IAutomationLatentCommand
	{
	public:
		explicit FWaitForShipCommand(TSharedRef<FCase> InCase)
			: Case(InCase)
		{
		}

		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (StartSeconds < 0.0)
			{
				StartSeconds = Now;
			}
			if (UWorld* World = FindPieWorld())
			{
				if (PieSeenSeconds < 0.0)
				{
					PieSeenSeconds = Now;
				}
				APlayerController* Controller = World->GetFirstPlayerController();
				if (Controller && Controller->GetPawn())
				{
					Case->Ship = Cast<ASKKBShipPawn>(Controller->GetPawn());
					if (!Case->Ship.IsValid())
					{
						Case->Fail(TEXT("the player's pawn is not an ASKKBShipPawn"));
					}
					return true;
				}
				if (Now - PieSeenSeconds > ShipTimeoutS)
				{
					Case->Fail(FString::Printf(TEXT("the PIE world's first player controller had no pawn after %.0f s"), ShipTimeoutS));
					return true;
				}
			}
			else if (Now - StartSeconds > PieStartTimeoutS)
			{
				Case->Fail(FString::Printf(TEXT("no PIE world after %.0f s"), PieStartTimeoutS));
				return true;
			}
			return false;
		}

	private:
		TSharedRef<FCase> Case;
		double StartSeconds = -1.0;
		double PieSeenSeconds = -1.0;
	};

	/** Runs the case's steps in order, one frame at a time, each within its wall-clock bound; cleans up at the end. */
	class FRunStepsCommand : public IAutomationLatentCommand
	{
	public:
		FRunStepsCommand(TSharedRef<FCase> InCase, TArray<FStep> InSteps)
			: Case(InCase)
			, Steps(MoveTemp(InSteps))
		{
		}

		virtual bool Update() override
		{
			FCase& C = *Case;
			if (C.bFinished)
			{
				return true;
			}
			if (!C.bAborted && C.bSetUp && !C.Ship.IsValid())
			{
				C.Fail(TEXT("the ship is gone: PIE ended before the case did"));
			}
			if (!C.bAborted && !C.Ship.IsValid() && !C.bSetUp)
			{
				C.bAborted = true; // the wait for the ship already said why
			}
			if (!C.bAborted)
			{
				if (C.bSetUp)
				{
					C.Poll();
				}
				while (!C.bAborted && Index < Steps.Num())
				{
					FStep& Step = Steps[Index];
					const double Now = FPlatformTime::Seconds();
					if (Step.StartWall < 0.0)
					{
						Step.StartWall = Now;
					}
					if (Step.Run(C))
					{
						++Index;
						continue;
					}
					if (Now - Step.StartWall > Step.TimeoutS)
					{
						C.Fail(FString::Printf(TEXT("step '%s' did not finish within %.0f s"), Step.Name, Step.TimeoutS));
					}
					break;
				}
			}
			if (C.bAborted || Index >= Steps.Num())
			{
				C.Cleanup();
				C.bFinished = true;
				return true;
			}
			return false;
		}

	private:
		TSharedRef<FCase> Case;
		TArray<FStep> Steps;
		int32 Index = 0;
	};

	/** Waits until the PIE session has ended, so the next test does not start inside it. */
	class FWaitForPieEndCommand : public IAutomationLatentCommand
	{
	public:
		explicit FWaitForPieEndCommand(FAutomationTestBase* InTest)
			: Test(InTest)
		{
		}

		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (StartSeconds < 0.0)
			{
				StartSeconds = Now;
			}
			if (!FindPieWorld())
			{
				return true;
			}
			if (Now - StartSeconds > PieEndTimeoutS)
			{
				Test->AddError(FString::Printf(TEXT("the PIE session had not ended after %.0f s"), PieEndTimeoutS));
				return true;
			}
			return false;
		}

	private:
		FAutomationTestBase* Test;
		double StartSeconds = -1.0;
	};

	// ---- set-up and driving ------------------------------------------------------------------------------------------

	/** The common set-up: the trace on, the frame rate, auto-level off, the real input silenced, a listener on OnContact. */
	bool SetUp(FCase& C, bool bGameTimeSpeeds)
	{
		ASKKBShipPawn* Ship = C.Ship.Get();
		if (!Ship->GetContactCallbackForTest() || Ship->GetContactCallbackForTest()->GetShipSphere().RadiusCm <= 0.0)
		{
			return false; // the callback has the ship's sphere from the first Tick on
		}
		C.AsyncDtS = AsyncStepS();
		C.SetCVar(TEXT("skkb.PlanetContact.Trace"), TEXT("1"));
		C.SetCVar(TEXT("t.MaxFPS"), FString::SanitizeFloat(C.TargetHz));
		if (!C.bKeepPhysicsClamp && (bGameTimeSpeeds || C.TargetHz <= 30.0))
		{
			// Do not clamp a frame the case compares against game-time speeds, at any frame rate: a frame past 1/30 s (a 30 Hz
			// frame that jitters, a 60 Hz frame that stalls) would make the planets' speed in physics time differ from the
			// orbital speed the case expects. 0.1 s covers a 30 Hz frame three times over.
			C.RaiseMaxPhysicsDeltaTime(0.1f);
		}
		if (IsBodyStageSwitchedOff())
		{
			C.SetCVar(TEXT("skkb.PlanetContact.Enable"), TEXT("0"));
		}
		// Turn auto-level off for the case (the block is what sets FFlightRawInput::bAllowAutoLevel false), and fly on a
		// raw input of our own instead of the player's.
		Ship->BlockInput(BlockReason, static_cast<int32>(EFlightInputMask::AutoLevel));
		C.bBlockedAutoLevel = true;
		Ship->SetDebugInputOverride(true, FFlightRawInput());
		C.bOverrodeInput = true;

		C.Listener = NewObject<USKKBPlanetContactTestListener>(GetTransientPackage());
		C.Listener->AddToRoot();
		FCase* CasePtr = &C;
		C.Listener->OnContactHook = [CasePtr](const FFlightContactEvent& Contact)
		{
			CasePtr->Events.Add(Contact);
			CasePtr->EventTimes.Add(CasePtr->TimeS());
		};
		Ship->OnContact.AddDynamic(C.Listener, &USKKBPlanetContactTestListener::HandleContact);
		C.bSetUp = !C.bAborted;
		return true;
	}

	double ShipRadiusCm(const FCase& C) { return C.Ship->GetContactCallbackForTest()->GetShipSphere().RadiusCm; }

	PlanetContactMath::FParams GetParams(const FCase& C) { return C.Ship->GetShipNumbers()->GetPlanetContactParams(); }

	/**
	 * Puts the ship's collision sphere at SphereCentre with its nose along Nose, at rest, and gives it Spin (deg/s, world).
	 * The ship is ready when ReadyAtStart says so.
	 */
	void Place(FCase& C, const FVector& SphereCentre, const FVector& Nose, const FVector& SpinDegS = FVector::ZeroVector)
	{
		ASKKBShipPawn* Ship = C.Ship.Get();
		const FVector Offset = Ship->GetContactCallbackForTest()->GetShipSphere().Offset;
		const FQuat First = FRotationMatrix::MakeFromX(Nose).ToQuat();
		Ship->ResetTo(FTransform(First, SphereCentre - First.RotateVector(Offset)));
		// The flight's nose is the body yawed by the mesh offset: turn the body until the nose, not the body, is Nose.
		const FQuat Second = FQuat::FindBetweenNormals(Ship->GetFlightForward(), Nose.GetSafeNormal()) * First;
		Ship->ResetTo(FTransform(Second, SphereCentre - Second.RotateVector(Offset)));
		if (!SpinDegS.IsNearlyZero())
		{
			Ship->GetBody()->SetPhysicsAngularVelocityInDegrees(SpinDegS);
		}
		C.FramesSincePlace = 0;
		C.bGenerationMatched = false;
	}

	/**
	 * After Place: three frames have passed, the physics side applied the new generation, and a few physics steps have run
	 * in the new state. The measurements start from here.
	 */
	bool PlacementReady(FCase& C)
	{
		ASKKBShipPawn* Ship = C.Ship.Get();
		if (C.FramesSincePlace < 3 || Ship->GetPhysicsGenerationForTest() != Ship->GetContactGenerationForTest())
		{
			return false;
		}
		if (!C.bGenerationMatched)
		{
			C.bGenerationMatched = true;
			C.GenerationMatchedAtStep = C.LastStepStart;
		}
		if (C.LastStepStart < C.GenerationMatchedAtStep + 3.0 * C.AsyncDtS)
		{
			return false;
		}
		C.MeasureFrom = C.Steps.Num();
		C.MeasureFromFrame = C.FrameDts.Num();
		return true;
	}

	void FlyAt(FCase& C, const FVector& Direction, double SpeedMs)
	{
		C.Ship->AddVelocityImpulse(Direction.GetSafeNormal() * SpeedMs);
	}

	void SetInput(FCase& C, float Throttle, bool bAfterburner)
	{
		FFlightRawInput Raw;
		Raw.Throttle = Throttle;
		Raw.bAfterburner = bAfterburner;
		C.Ship->SetDebugInputOverride(true, Raw);
	}

	/** The ship sphere's world centre on the game thread. */
	FVector SphereCentre(const FCase& C)
	{
		const UStaticMeshComponent* Body = C.Ship->GetBody();
		return Body->GetComponentLocation() + Body->GetComponentQuat().RotateVector(C.Ship->GetContactCallbackForTest()->GetShipSphere().Offset);
	}

	/** The ship sphere's velocity on the game thread: the body's linear velocity plus omega x lever. */
	FVector SphereVelocity(const FCase& C)
	{
		UStaticMeshComponent* Body = C.Ship->GetBody();
		const FVector Lever = SphereCentre(C) - Body->GetCenterOfMass();
		return Body->GetPhysicsLinearVelocity() + FVector::CrossProduct(Body->GetPhysicsAngularVelocityInRadians(), Lever);
	}

	/** The approach to a body: where the ship starts, its direction, and the contact normal where it should first touch. */
	struct FApproach
	{
		FVector Start = FVector::ZeroVector;
		FVector Direction = FVector::ForwardVector;
		FVector Normal = FVector::UpVector;
	};

	/**
	 * A straight approach that first touches the body's sphere (grown by the ship's radius) at the point whose normal is
	 * Normal, with AngleDeg between the approach direction and -Normal, RunUpCm of path before the touch.
	 */
	FApproach MakeApproach(const FVector& BodyCentre, double BodyRadiusCm, double ShipRadiusCm, const FVector& Normal,
		const FVector& Tangent, double AngleDeg, double RunUpCm)
	{
		FApproach Approach;
		Approach.Normal = Normal.GetSafeNormal();
		const FVector TangentDirection = (Tangent - Approach.Normal * FVector::DotProduct(Tangent, Approach.Normal)).GetSafeNormal();
		const double Radians = FMath::DegreesToRadians(AngleDeg);
		Approach.Direction = (-Approach.Normal * FMath::Cos(Radians) + TangentDirection * FMath::Sin(Radians)).GetSafeNormal();
		const FVector TouchCentre = BodyCentre + Approach.Normal * (BodyRadiusCm + ShipRadiusCm);
		Approach.Start = TouchCentre - Approach.Direction * RunUpCm;
		return Approach;
	}

	// ---- reading the trace ---------------------------------------------------------------------------------------------

	struct FTouch
	{
		int32 StepIndex = INDEX_NONE;
		int32 ResolveIndex = INDEX_NONE;
		bool IsValid() const { return StepIndex != INDEX_NONE; }
	};

	/** The first resolve record of Token, from step From on, that Predicate accepts. */
	FTouch FindResolve(const FCase& C, uint32 Token, int32 From, TFunctionRef<bool(const FResolve&)> Predicate)
	{
		for (int32 StepIndex = From; StepIndex < C.Steps.Num(); ++StepIndex)
		{
			const TArray<FResolve>& Resolves = C.Steps[StepIndex].Result.Resolves;
			for (int32 ResolveIndex = 0; ResolveIndex < Resolves.Num(); ++ResolveIndex)
			{
				if (Resolves[ResolveIndex].Token == Token && Predicate(Resolves[ResolveIndex]))
				{
					return {StepIndex, ResolveIndex};
				}
			}
		}
		return {};
	}

	const FResolve& ResolveOf(const FCase& C, const FTouch& Touch) { return C.Steps[Touch.StepIndex].Result.Resolves[Touch.ResolveIndex]; }

	/**
	 * The relative velocity the ship sphere arrived with, in the body's frame: what the contact acted on. The approach is
	 * measured against the sweep velocity (BodyVelocity), and the ship leaves at the relative velocity plus the carry
	 * velocity (BodyCarryVelocity), so Outgoing is relative to that one. They are the same on an unclamped frame.
	 */
	FVector Incoming(const FResolve& Resolve) { return Resolve.SphereVelocityBefore - Resolve.BodyVelocity; }
	FVector Outgoing(const FResolve& Resolve) { return Resolve.SphereVelocityAfter - Resolve.BodyCarryVelocity; }

	double IncidenceDeg(const FResolve& Resolve)
	{
		const FVector Relative = Incoming(Resolve);
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(-Relative.GetSafeNormal(), Resolve.Normal), -1.0, 1.0)));
	}

	/** One resolve record, as the trace holds it (velocities in cm/s, the gap in cm). */
	FString Describe(const FCase& C, const FTouch& Touch)
	{
		const FStepTrace& Step = C.Steps[Touch.StepIndex];
		const FResolve& Resolve = Step.Result.Resolves[Touch.ResolveIndex];
		return FString::Printf(TEXT("record at step %.6f (SampleAge %.5f): token %u, before %s, after %s, body sweep %s, body carry %s, normal %s, gap after %.3f cm, new impact %d, bounced %d"),
			Step.StepStart, Step.SampleAge, Resolve.Token, *Resolve.SphereVelocityBefore.ToString(), *Resolve.SphereVelocityAfter.ToString(),
			*Resolve.BodyVelocity.ToString(), *Resolve.BodyCarryVelocity.ToString(), *Resolve.Normal.ToString(), Resolve.GapAfter,
			Resolve.bNewImpact ? 1 : 0, Resolve.bBounced ? 1 : 0);
	}

	FVector AngularVelocityDegS(const FCase& C, int32 StepIndex)
	{
		return FMath::RadiansToDegrees(C.Steps[StepIndex].Result.AngularVelocity);
	}

	/** The number of OnContact events from Actor whose bNewImpact is NewImpact. */
	int32 CountEvents(const FCase& C, const AActor* Actor, bool bNewImpact)
	{
		int32 Count = 0;
		for (const FFlightContactEvent& Event : C.Events)
		{
			Count += (Event.OtherActor == Actor && Event.bNewImpact == bNewImpact) ? 1 : 0;
		}
		return Count;
	}

	/** SampleAge min and max over the steps from MeasureFrom, and the largest frame delta over the same time. */
	struct FClock
	{
		double MinAge = TNumericLimits<double>::Max();
		double MaxAge = -TNumericLimits<double>::Max();
		double MaxFrameDtS = 0.0;
		double MeanFrameDtS = 0.0;
		int32 NumSteps = 0;
	};

	FClock MeasureClock(const FCase& C)
	{
		FClock Clock;
		for (int32 Index = C.MeasureFrom; Index < C.Steps.Num(); ++Index)
		{
			Clock.MinAge = FMath::Min(Clock.MinAge, C.Steps[Index].SampleAge);
			Clock.MaxAge = FMath::Max(Clock.MaxAge, C.Steps[Index].SampleAge);
			++Clock.NumSteps;
		}
		double Sum = 0.0;
		int32 Frames = 0;
		for (int32 Index = C.MeasureFromFrame; Index < C.FrameDts.Num(); ++Index)
		{
			Clock.MaxFrameDtS = FMath::Max(Clock.MaxFrameDtS, C.FrameDts[Index]);
			Sum += C.FrameDts[Index];
			++Frames;
		}
		Clock.MeanFrameDtS = Frames > 0 ? Sum / Frames : 0.0;
		return Clock;
	}

	/**
	 * The sample is stamped at the end of the game frame and the frame's steps lie before it: every age is negative, within
	 * [-(frame dt + one async step), -(one async step)]. Reports the measured range.
	 */
	void CheckClock(FCase& C)
	{
		const FClock Clock = MeasureClock(C);
		C.Info(FString::Printf(TEXT("SampleAge over %d steps at %.0f Hz: min %.5f s, max %.5f s (step %.5f s, frame dt mean %.5f s, max %.5f s)"),
			Clock.NumSteps, C.TargetHz, Clock.MinAge, Clock.MaxAge, C.AsyncDtS, Clock.MeanFrameDtS, Clock.MaxFrameDtS));
		if (!C.Test->TestTrue(*FString::Printf(TEXT("%s: the clock check has steps to look at"), *C.Name), Clock.NumSteps >= 10))
		{
			return;
		}
		C.Test->TestTrue(*FString::Printf(TEXT("%s: every SampleAge is at most -(one async step): max %.5f"), *C.Name, Clock.MaxAge),
			Clock.MaxAge <= -C.AsyncDtS + 1.0e-6);
		C.Test->TestTrue(*FString::Printf(TEXT("%s: every SampleAge is at least -(frame dt + one async step): min %.5f, bound %.5f"), *C.Name,
			Clock.MinAge, -(Clock.MaxFrameDtS + C.AsyncDtS)),
			Clock.MinAge >= -(Clock.MaxFrameDtS + C.AsyncDtS) - 1.0e-6);
	}

	/** A record whose gap is below -0.5 cm is a ship inside the planet. */
	void CheckNoDeepOverlap(FCase& C, uint32 Token)
	{
		double Worst = TNumericLimits<double>::Max();
		for (int32 Index = C.MeasureFrom; Index < C.Steps.Num(); ++Index)
		{
			for (const FResolve& Resolve : C.Steps[Index].Result.Resolves)
			{
				if (Resolve.Token == Token)
				{
					Worst = FMath::Min(Worst, Resolve.GapAfter);
				}
			}
		}
		C.Test->TestTrue(*FString::Printf(TEXT("%s: no record has a gap below -0.5 cm (lowest %.3f cm)"), *C.Name, Worst), Worst >= -0.5);
	}

	/**
	 * The angular velocity is read, never written: it is as smooth across the bounce step as the flight law's own change
	 * makes it, and the spin the case started with is still there.
	 */
	void CheckSpinKept(FCase& C, int32 BounceStep, const FVector& StartSpinDegS)
	{
		if (!C.Test->TestTrue(*FString::Printf(TEXT("%s: the bounce step has neighbours to compare"), *C.Name), BounceStep >= 1 && BounceStep + 1 < C.Steps.Num()))
		{
			return;
		}
		const FVector Before = AngularVelocityDegS(C, BounceStep - 1);
		const FVector At = AngularVelocityDegS(C, BounceStep);
		const FVector After = AngularVelocityDegS(C, BounceStep + 1);
		const FVector Jump = (After - At) - (At - Before);
		C.Info(FString::Printf(TEXT("omega around the bounce step (deg/s): before %s, at %s, after %s; start spin %s; second difference %.3f"),
			*Before.ToString(), *At.ToString(), *After.ToString(), *StartSpinDegS.ToString(), Jump.Size()));
		// The flight law damps a spin by about 1 deg/s per step, so the spin is not the one the case started with: it is
		// only required to be clearly there, and as smooth across the bounce step as the steps around it.
		C.Test->TestTrue(*FString::Printf(TEXT("%s: the spin is still there at the bounce (|omega| %.2f deg/s, started at %.2f)"), *C.Name, At.Size(), StartSpinDegS.Size()),
			At.Size() >= 10.0);
		C.Test->TestTrue(*FString::Printf(TEXT("%s: the bounce step does not change omega (second difference %.3f deg/s)"), *C.Name, Jump.Size()),
			Jump.Size() <= 0.5);
	}

	// ---- the cases ---------------------------------------------------------------------------------------------------

	AStellarSystemActor* FindSystem(const UWorld* World)
	{
		for (TActorIterator<AStellarSystemActor> It(const_cast<UWorld*>(World)); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	AWorldBoundaryActor* FindBoundary(const UWorld* World)
	{
		for (TActorIterator<AWorldBoundaryActor> It(const_cast<UWorld*>(World)); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	FStep MakeStep(const TCHAR* Name, double TimeoutS, TFunction<bool(FCase&)> Run)
	{
		FStep Step;
		Step.Name = Name;
		Step.TimeoutS = TimeoutS;
		Step.Run = MoveTemp(Run);
		return Step;
	}

	/** bGameTimeSpeeds: the case compares against speeds in game time (an orbiting planet's), so it must not run on a clamped frame. */
	FStep SetUpStep(bool bGameTimeSpeeds = false)
	{
		return MakeStep(TEXT("set up"), 10.0, [bGameTimeSpeeds](FCase& C) { return SetUp(C, bGameTimeSpeeds); });
	}

	/** The first frames of a case: waits until the ship has been placed. */
	FStep PlacedStep()
	{
		return MakeStep(TEXT("the ship is at its start pose in the physics state"), 10.0, [](FCase& C) { return PlacementReady(C); });
	}

	/** One frame read after a bounce: how the game thread's sphere velocity differs from the record's. */
	struct FChaosFrame
	{
		double DiffCmS = 0.0; // |game - record|
		double LagCmS = 0.0;  // how much slower than the record, along the record's own velocity
		double PerpCmS = 0.0; // the part of the difference across that velocity
	};

	/**
	 * The ship body's real velocity on the game thread, against the record of the bounce step. The game thread reads the
	 * physics state interpolated p.AsyncInterpolationMultiplier steps behind the newest result, so the first frame that
	 * shows the write-back is that many steps late, plus up to one more, and the flight law brakes the ship along its
	 * velocity one step at a time meanwhile. So at the frame closest to the record:
	 *  - the difference across the record's velocity is read-back noise, a few cm/s: a lever or a frame error shows here;
	 *  - the difference along it is a lag of 0 to (multiplier + 1) steps of braking.
	 * Before the write-back the difference is the 110 m/s jump, so a missing write-back fails both.
	 */
	void CheckChaosSide(FCase& C, const TArray<FChaosFrame>& Frames)
	{
		IConsoleVariable* Multiplier = IConsoleManager::Get().FindConsoleVariable(TEXT("p.AsyncInterpolationMultiplier"));
		if (!C.Test->TestNotNull(*FString::Printf(TEXT("%s: p.AsyncInterpolationMultiplier exists"), *C.Name), Multiplier)
			|| !C.Test->TestTrue(*FString::Printf(TEXT("%s: the Chaos-side velocity was read"), *C.Name), !Frames.IsEmpty()))
		{
			return;
		}
		const double BrakeCmSPerStep = C.Ship->GetControlParams().Deceleration * 100.0 * C.AsyncDtS;
		const double MaxLagCmS = (Multiplier->GetFloat() + 1.0) * BrakeCmSPerStep;
		int32 Best = 0;
		for (int32 Index = 1; Index < Frames.Num(); ++Index)
		{
			Best = Frames[Index].DiffCmS < Frames[Best].DiffCmS ? Index : Best;
		}
		constexpr double NoiseCmS = 5.0;
		C.Info(FString::Printf(TEXT("Chaos-side velocity: closest frame is +%d: %.2f cm/s slower along the record, %.2f across (allowed: %.1f to %.1f along = (multiplier %.1f + 1) x %.2f, %.1f across)"),
			Best + 1, Frames[Best].LagCmS, Frames[Best].PerpCmS, -NoiseCmS, MaxLagCmS, Multiplier->GetFloat(), BrakeCmSPerStep, NoiseCmS));
		C.Test->TestTrue(*FString::Printf(TEXT("%s: the Chaos-side velocity differs from the record by at most %.0f cm/s across its direction (%.2f)"), *C.Name, NoiseCmS, Frames[Best].PerpCmS),
			Frames[Best].PerpCmS <= NoiseCmS);
		C.Test->TestTrue(*FString::Printf(TEXT("%s: the Chaos-side velocity lags the record by 0 to %.1f cm/s of braking along its direction (%.2f)"), *C.Name, MaxLagCmS, Frames[Best].LagCmS),
			Frames[Best].LagCmS >= -NoiseCmS && Frames[Best].LagCmS <= MaxLagCmS);
	}

	/** What a body impact case reads. */
	struct FImpactCase
	{
		FName BodyId;
		bool bStar = false;
		double AngleDeg = 0.0;
		bool bCheckChaosSide = false;
		bool bCheckClock = false;
		/** The approach is slow enough that min(Bounce x incoming, Max) is the share, not the cap: asserted. */
		bool bShareNotCap = false;
		/**
		 * The ship's spin at the start, deg/s, about its flight direction (a roll): a yaw would turn the nose, and the flight
		 * law's grip would follow it, so the ship would arrive with a sideways velocity that the grip then damps.
		 */
		double SpinDegS = 60.0;
		double ImpulseMs = 100.0;
		double RunUpCm = 200.0;

		// Filled in as the case runs.
		AActor* Body = nullptr;
		uint32 Token = 0;
		FApproach Approach;
		FVector Spin = FVector::ZeroVector; // SpinDegS along the approach, set when the ship is placed
		FTouch Touch;
		int32 BounceFramesLeft = 0;
		double BounceTimeS = 0.0;
		TArray<FChaosFrame> ChaosFrames;
	};

	AActor* FindBody(const FCase& C, FName Id, bool bStar)
	{
		AStellarSystemActor* System = FindSystem(C.GetWorld());
		if (!System)
		{
			return nullptr;
		}
		return bStar ? static_cast<AActor*>(System->FindStar(Id)) : static_cast<AActor*>(System->FindPlanet(Id));
	}

	USphereComponent* SphereOf(AActor* Body)
	{
		if (APlanet* Planet = Cast<APlanet>(Body))
		{
			return Planet->GetCollisionSphere();
		}
		if (AStar* Star = Cast<AStar>(Body))
		{
			return Star->GetCollisionSphere();
		}
		return nullptr;
	}

	/** Places the ship 2 m off the body's surface, on the line of the approach: the first step of every impact case. */
	FStep MakePlaceApproachStep(TSharedRef<FImpactCase> Case)
	{
		return MakeStep(TEXT("place the ship 2 m off the surface"), 10.0, [Case](FCase& C)
		{
			Case->Body = FindBody(C, Case->BodyId, Case->bStar);
			USphereComponent* Sphere = SphereOf(Case->Body);
			if (!Sphere)
			{
				C.Fail(FString::Printf(TEXT("the level has no body %s"), *Case->BodyId.ToString()));
				return false;
			}
			Case->Token = C.Ship->GetPlanetContactTokenForTest(Case->Body);
			if (Case->Token == 0)
			{
				return false; // the pre-tick has not sampled the bodies yet
			}
			// The surface point faces -Y, and the angled approach arrives along +X as it goes +Y.
			Case->Approach = MakeApproach(Sphere->GetComponentLocation(), Sphere->GetScaledSphereRadius(), ShipRadiusCm(C),
				FVector(0.0, -1.0, 0.0), FVector(1.0, 0.0, 0.0), Case->AngleDeg, Case->RunUpCm);
			Case->Spin = Case->Approach.Direction * Case->SpinDegS;
			Place(C, Case->Approach.Start, Case->Approach.Direction, Case->Spin);
			return true;
		});
	}

	/** A head-on or angled 100 m/s run into a static body: place, fly, wait for the bounce, then check the physics record. */
	TArray<FStep> MakeImpactSteps(TSharedRef<FImpactCase> Case)
	{
		TArray<FStep> Steps;
		Steps.Add(SetUpStep());
		Steps.Add(MakePlaceApproachStep(Case));
		Steps.Add(PlacedStep());
		Steps.Add(MakeStep(TEXT("fly into the body and wait for the touch"), TouchTimeoutS, [Case](FCase& C)
		{
			if (C.MarkFrame == 0)
			{
				C.MarkFrame = 1;
				FlyAt(C, Case->Approach.Direction, Case->ImpulseMs);
			}
			Case->Touch = FindResolve(C, Case->Token, C.MeasureFrom, [](const FResolve& Resolve) { return Resolve.bBounced; });
			if (!Case->Touch.IsValid())
			{
				return false;
			}
			Case->BounceTimeS = C.TimeS();
			Case->BounceFramesLeft = 6;
			return true;
		}));
		// The write-back reaches the game thread a frame or two after the step: read the body for six frames.
		Steps.Add(MakeStep(TEXT("read the Chaos-side velocity after the bounce"), 5.0, [Case](FCase& C)
		{
			if (Case->bCheckChaosSide)
			{
				const FResolve& Resolve = ResolveOf(C, Case->Touch);
				const FVector Difference = SphereVelocity(C) - Resolve.SphereVelocityAfter;
				const FVector Along = Resolve.SphereVelocityAfter.GetSafeNormal();
				FChaosFrame Frame;
				Frame.DiffCmS = Difference.Size();
				Frame.LagCmS = -FVector::DotProduct(Difference, Along);
				Frame.PerpCmS = (Difference - Along * FVector::DotProduct(Difference, Along)).Size();
				Case->ChaosFrames.Add(Frame);
				C.Info(FString::Printf(TEXT("frame +%d after the bounce was seen: game-thread sphere velocity - SphereVelocityAfter = %.2f cm/s (%.2f cm/s slower along the record's velocity, %.2f across)"),
					Case->ChaosFrames.Num(), Frame.DiffCmS, Frame.LagCmS, Frame.PerpCmS));
			}
			return --Case->BounceFramesLeft <= 0;
		}));
		// Let the ship fly away, the contact reach OnContact and the trace fill.
		Steps.Add(MakeStep(TEXT("let the bounce play out"), 5.0, [Case](FCase& C) { return C.TimeS() - Case->BounceTimeS >= 0.6; }));
		Steps.Add(MakeStep(TEXT("check the record"), 5.0, [Case](FCase& C)
		{
			const PlanetContactMath::FParams Params = GetParams(C);
			const FResolve& Resolve = ResolveOf(C, Case->Touch);
			const FVector Relative = Incoming(Resolve);
			const double ApproachCmS = -FVector::DotProduct(Relative, Resolve.Normal);
			const FVector Out = Outgoing(Resolve);
			const double OutNormalCmS = FVector::DotProduct(Out, Resolve.Normal);
			const double ExpectedOutCmS = FMath::Min(Params.Bounce * ApproachCmS, Params.MaxBounceSpeedCmS);
			const double Incidence = IncidenceDeg(Resolve);
			C.Info(FString::Printf(TEXT("first bouncing record: incoming %.2f m/s at %.2f deg to the normal, normal %s; out normal %.3f m/s (expected %.3f); SampleAge %.5f s; step %.6f"),
				ApproachCmS / 100.0, Incidence, *Resolve.Normal.ToString(), OutNormalCmS / 100.0, ExpectedOutCmS / 100.0,
				C.Steps[Case->Touch.StepIndex].SampleAge, C.Steps[Case->Touch.StepIndex].StepStart));
			C.Info(Describe(C, Case->Touch));
			UE_LOG(LogTemp, Display, TEXT("PlanetContactPIE[%s]: tuning Bounce %.3f SlideKeep %.3f Min %.1f Max %.1f Cooldown %.2f"),
				*C.Name, Params.Bounce, Params.SlideKeep, Params.MinBounceSpeedCmS, Params.MaxBounceSpeedCmS, Params.BounceCooldownS);

			C.Test->TestTrue(*FString::Printf(TEXT("%s: the first bouncing record is a new impact"), *C.Name), Resolve.bNewImpact && Resolve.bBounced);
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the speed at the first touch is at least 95 m/s (%.2f)"), *C.Name, ApproachCmS / 100.0),
				Relative.Size() >= 9500.0 || Case->ImpulseMs < 95.0);
			C.Test->TestNearlyEqual(*FString::Printf(TEXT("%s: the incidence angle is as built"), *C.Name), Incidence, Case->AngleDeg, 2.0);
			C.Test->TestNearlyEqual(*FString::Printf(TEXT("%s: the outgoing normal speed is min(Bounce x incoming, Max)"), *C.Name), OutNormalCmS, ExpectedOutCmS, 5.0);
			if (Case->AngleDeg > 0.0)
			{
				const FVector TangentIn = Relative - Resolve.Normal * FVector::DotProduct(Relative, Resolve.Normal);
				const FVector TangentOut = Out - Resolve.Normal * FVector::DotProduct(Out, Resolve.Normal);
				C.Test->TestNearlyEqual(*FString::Printf(TEXT("%s: the tangential speed out is SlideKeep x the tangential speed in"), *C.Name),
					TangentOut.Size(), Params.SlideKeep * TangentIn.Size(), 10.0);
			}
			C.Test->TestEqual(*FString::Printf(TEXT("%s: exactly one OnContact with bNewImpact from the body"), *C.Name), CountEvents(C, Case->Body, true), 1);
			CheckNoDeepOverlap(C, Case->Token);
			if (!Case->Spin.IsNearlyZero())
			{
				CheckSpinKept(C, Case->Touch.StepIndex, Case->Spin);
			}
			if (Case->bShareNotCap)
			{
				// min(Bounce x incoming, Max) must be the share here: otherwise the case would pass for any Bounce above the cap's.
				C.Test->TestTrue(*FString::Printf(TEXT("%s: the expected out speed %.3f m/s is the share, below the cap (%.3f m/s)"), *C.Name, ExpectedOutCmS / 100.0, Params.MaxBounceSpeedCmS / 100.0),
					ExpectedOutCmS < Params.MaxBounceSpeedCmS - 100.0 && ExpectedOutCmS > 0.0);
			}
			if (Case->bCheckChaosSide)
			{
				CheckChaosSide(C, Case->ChaosFrames);
			}
			if (Case->bCheckClock)
			{
				CheckClock(C);
			}
			return true;
		}));
		return Steps;
	}

	TArray<FStep> MakeHeadOnSteps(FName BodyId, bool bStar, bool bClock)
	{
		TSharedRef<FImpactCase> Case = MakeShared<FImpactCase>();
		Case->BodyId = BodyId;
		Case->bStar = bStar;
		Case->AngleDeg = 0.0;
		Case->bCheckChaosSide = true;
		Case->bCheckClock = bClock;
		return MakeImpactSteps(Case);
	}

	/**
	 * A head-on slow enough that the out speed is the share of the incoming speed, not the 10 m/s cap: entered at 10 m/s
	 * from 1 m of run-up, the flight law's braking leaves about 7.7 m/s at the touch (0.55 x that is about 4.3 m/s).
	 * Spin zero: at this speed the grip would turn a spinning ship's velocity visibly in the short run.
	 */
	TArray<FStep> MakeShareSteps()
	{
		TSharedRef<FImpactCase> Case = MakeShared<FImpactCase>();
		Case->BodyId = StaticPlanetId;
		Case->AngleDeg = 0.0;
		Case->ImpulseMs = 10.0;
		Case->RunUpCm = 100.0;
		Case->SpinDegS = 0.0;
		Case->bShareNotCap = true;
		return MakeImpactSteps(Case);
	}

	TArray<FStep> MakeAngledSteps()
	{
		TSharedRef<FImpactCase> Case = MakeShared<FImpactCase>();
		Case->BodyId = StaticPlanetId;
		Case->AngleDeg = 45.0;
		return MakeImpactSteps(Case);
	}

	// ---- holding thrust into the planet ----------------------------------------------------------------------------------

	/** After a 100 m/s hit with throttle and afterburner held: one bounce, back on the surface within the cooldown, then only continuing touches. */
	TArray<FStep> MakeSlideSteps()
	{
		TSharedRef<FImpactCase> Case = MakeShared<FImpactCase>();
		Case->BodyId = StaticPlanetId;
		Case->SpinDegS = 0.0;
		TArray<FStep> Steps;
		Steps.Add(SetUpStep());
		Steps.Add(MakePlaceApproachStep(Case));
		Steps.Add(PlacedStep());
		Steps.Add(MakeStep(TEXT("enter at 100 m/s and hold throttle and afterburner for 6 s"), 40.0, [Case](FCase& C)
		{
			if (C.MarkFrame == 0)
			{
				C.MarkFrame = 1;
				C.MarkS = C.TimeS();
				SetInput(C, 1.f, true);
				FlyAt(C, Case->Approach.Direction, Case->ImpulseMs);
			}
			return C.TimeS() - C.MarkS >= 6.0;
		}));
		Steps.Add(MakeStep(TEXT("check the slide"), 5.0, [Case](FCase& C)
		{
			const PlanetContactMath::FParams Params = GetParams(C);
			int32 Bounces = 0;
			int32 FirstBounceStep = INDEX_NONE;
			for (int32 StepIndex = C.MeasureFrom; StepIndex < C.Steps.Num(); ++StepIndex)
			{
				for (const FResolve& Resolve : C.Steps[StepIndex].Result.Resolves)
				{
					if (Resolve.Token == Case->Token && Resolve.bBounced)
					{
						++Bounces;
						FirstBounceStep = FirstBounceStep == INDEX_NONE ? StepIndex : FirstBounceStep;
					}
				}
			}
			C.Test->TestEqual(*FString::Printf(TEXT("%s: exactly one bouncing record"), *C.Name), Bounces, 1);
			if (FirstBounceStep == INDEX_NONE)
			{
				return true;
			}
			FTouch Bounce;
			Bounce.StepIndex = FirstBounceStep;
			for (int32 ResolveIndex = 0; ResolveIndex < C.Steps[FirstBounceStep].Result.Resolves.Num(); ++ResolveIndex)
			{
				if (C.Steps[FirstBounceStep].Result.Resolves[ResolveIndex].Token == Case->Token)
				{
					Bounce.ResolveIndex = ResolveIndex;
				}
			}
			const FResolve& Hit = ResolveOf(C, Bounce);
			const double OutNormalCmS = FVector::DotProduct(Outgoing(Hit), Hit.Normal);
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the outgoing normal speed is at most the cap plus 0.05 m/s (%.3f m/s)"), *C.Name, OutNormalCmS / 100.0),
				OutNormalCmS <= Params.MaxBounceSpeedCmS + 5.0);

			// Back on the surface: the first record of the body after the bounce.
			const FTouch Return = FindResolve(C, Case->Token, FirstBounceStep + 1, [](const FResolve&) { return true; });
			if (C.Test->TestTrue(*FString::Printf(TEXT("%s: the ship came back to the surface"), *C.Name), Return.IsValid()))
			{
				const double ReturnS = C.Steps[Return.StepIndex].StepStart - C.Steps[FirstBounceStep].StepStart;
				const FResolve& Back = ResolveOf(C, Return);
				C.Info(Describe(C, Bounce));
				C.Info(Describe(C, Return));
				C.Info(FString::Printf(TEXT("bounce at step %.6f, out normal %.3f m/s; back on the surface %.4f s later at %.3f m/s (new impact %d, bounced %d); cooldown %.2f s"),
					C.Steps[FirstBounceStep].StepStart, OutNormalCmS / 100.0, ReturnS, -FVector::DotProduct(Incoming(Back), Back.Normal) / 100.0,
					Back.bNewImpact ? 1 : 0, Back.bBounced ? 1 : 0, Params.BounceCooldownS));
				// A new impact that did not bounce: the ship left beyond the re-arm gap and came back inside the cooldown, which (not
				// the speed: it arrives at about 10 m/s) held the second bounce back.
				C.Test->TestTrue(*FString::Printf(TEXT("%s: the return is a new impact that did not bounce (new %d, bounced %d)"), *C.Name, Back.bNewImpact ? 1 : 0, Back.bBounced ? 1 : 0),
					Back.bNewImpact && !Back.bBounced);
				C.Test->TestTrue(*FString::Printf(TEXT("%s: the return (%.3f s) is inside the cooldown (%.2f s)"), *C.Name, ReturnS, Params.BounceCooldownS),
					ReturnS < Params.BounceCooldownS);
			}
			CheckNoDeepOverlap(C, Case->Token);

			// The last 3 s: a touch on every step, none of them new or bouncing.
			const double WindowStart = C.Steps.Last().StepStart - 3.0;
			int32 InWindow = 0;
			int32 WithContact = 0;
			int32 NewOrBounced = 0;
			int32 WithResolve = 0;
			for (int32 StepIndex = C.MeasureFrom; StepIndex < C.Steps.Num(); ++StepIndex)
			{
				if (C.Steps[StepIndex].StepStart < WindowStart)
				{
					continue;
				}
				++InWindow;
				bool bTouch = false;
				for (const PlanetContactMath::FContact& Contact : C.Steps[StepIndex].Result.Contacts)
				{
					if (Contact.Token == Case->Token)
					{
						bTouch = true;
						NewOrBounced += (Contact.bNewImpact || Contact.bBounced) ? 1 : 0;
					}
				}
				WithContact += bTouch ? 1 : 0;
				for (const FResolve& Resolve : C.Steps[StepIndex].Result.Resolves)
				{
					WithResolve += Resolve.Token == Case->Token ? 1 : 0;
				}
			}
			C.Info(FString::Printf(TEXT("last 3 s: %d steps, %d with a contact of the planet (%d of them resolved), %d new impacts or bounces"), InWindow, WithContact, WithResolve, NewOrBounced));
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the last 3 s hold about 360 steps (%d)"), *C.Name, InWindow), InWindow >= 300);
			C.Test->TestEqual(*FString::Printf(TEXT("%s: no new impact or bounce in the last 3 s"), *C.Name), NewOrBounced, 0);
			C.Test->TestEqual(*FString::Printf(TEXT("%s: a continuing touch on every step of the last 3 s"), *C.Name), WithContact, InWindow);
			return true;
		}));
		return Steps;
	}

	// ---- the orbiting planet -----------------------------------------------------------------------------------------

	struct FOrbitCase
	{
		APlanet* Planet = nullptr;
		uint32 Token = 0;
		double SpeedCmS = 0.0;
		FTouch Touch;
		double TouchTimeS = 0.0;
	};

	/**
	 * The engine clamped every frame of the case (a 15 Hz cap against the 1/30 s clamp): the planet moved by the whole game
	 * frame while physics advanced by the clamp, so the record holds two velocities. The sweep is about twice the planet's real
	 * speed, and the ship, which the planet runs into at rest, must be left at the real one plus the capped bounce, not at the
	 * sweep plus the bounce (the old behaviour: about 80 m/s for a 35 m/s planet, a ship flung off).
	 * Oblique (the ship waits off the path, so the contact normal is not along the planet's motion): the carry velocity has a
	 * surface-parallel part, and that must not reach the ship either. Relative to the planet's real velocity the ship keeps
	 * SlideKeep of its surface-parallel velocity, as on an unclamped frame.
	 */
	void CheckClampedOrbit(FCase& C, const FOrbitCase& Case, bool bOblique)
	{
		const FResolve& Resolve = ResolveOf(C, Case.Touch);
		C.Info(Describe(C, Case.Touch));
		const double ClampS = UPhysicsSettings::Get()->MaxPhysicsDeltaTime;
		const FClock Clock = MeasureClock(C);
		const double SweepCmS = Resolve.BodyVelocity.Size();
		const double CarryCmS = Resolve.BodyCarryVelocity.Size();
		const double IncomingCmS = -FVector::DotProduct(Incoming(Resolve), Resolve.Normal);
		const double OutRelativeNormal = FVector::DotProduct(Outgoing(Resolve), Resolve.Normal);
		C.Info(FString::Printf(TEXT("clamped frames: mean frame %.1f ms against the %.1f ms clamp; sweep speed %.2f m/s, carry speed %.2f m/s (orbit %.2f m/s); incoming normal %.2f m/s; outgoing relative normal %.3f m/s; ship out %.2f m/s along the normal"),
			Clock.MeanFrameDtS * 1000.0, ClampS * 1000.0, SweepCmS / 100.0, CarryCmS / 100.0, Case.SpeedCmS / 100.0, IncomingCmS / 100.0,
			OutRelativeNormal / 100.0, FVector::DotProduct(Resolve.SphereVelocityAfter, Resolve.Normal) / 100.0));
		const PlanetContactMath::FParams Params = GetParams(C);
		C.Test->TestTrue(*FString::Printf(TEXT("%s: the frames were clamped (mean frame %.1f ms, clamp %.1f ms)"), *C.Name, Clock.MeanFrameDtS * 1000.0, ClampS * 1000.0),
			Clock.MeanFrameDtS > 1.5 * ClampS);
		C.Test->TestNearlyEqual(*FString::Printf(TEXT("%s: the carry velocity of the record is the orbital speed"), *C.Name), CarryCmS, Case.SpeedCmS, 0.02 * Case.SpeedCmS);
		C.Test->TestTrue(*FString::Printf(TEXT("%s: the sweep velocity is faster than the real one (%.2f against %.2f m/s)"), *C.Name, SweepCmS / 100.0, CarryCmS / 100.0),
			SweepCmS >= 1.5 * CarryCmS);
		C.Test->TestTrue(*FString::Printf(TEXT("%s: the touch record is a new impact and a bounce"), *C.Name), Resolve.bNewImpact && Resolve.bBounced);
		// The approach is read against the sweep (about 70 m/s: at the cap), so the bounce is Max relative to the carried planet.
		// Left at the sweep velocity plus the bounce, the ship would be 35 m/s too fast along the normal and this would fail.
		C.Test->TestNearlyEqual(*FString::Printf(TEXT("%s: the outgoing velocity relative to the planet's real velocity is min(Bounce x incoming, Max)"), *C.Name),
			OutRelativeNormal, FMath::Min(Params.Bounce * IncomingCmS, Params.MaxBounceSpeedCmS), 5.0);
		if (bOblique)
		{
			const FVector Normal = Resolve.Normal;
			const auto Tangent = [&Normal](const FVector& X) { return X - FVector::DotProduct(X, Normal) * Normal; };
			const FVector BeforeRelative = Resolve.SphereVelocityBefore - Resolve.BodyCarryVelocity;
			const FVector AfterRelative = Outgoing(Resolve);
			const double Incidence = IncidenceDeg(Resolve);
			C.Info(FString::Printf(TEXT("oblique: incidence %.1f deg; surface-parallel velocity relative to the planet %.2f m/s before, %.2f m/s after (SlideKeep %.2f)"),
				Incidence, Tangent(BeforeRelative).Size() / 100.0, Tangent(AfterRelative).Size() / 100.0, Params.SlideKeep));
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the contact is oblique (incidence %.1f deg)"), *C.Name, Incidence), Incidence >= 25.0 && Incidence <= 65.0);
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the ship has a surface-parallel velocity relative to the planet to keep (%.2f m/s)"), *C.Name, Tangent(BeforeRelative).Size() / 100.0),
				Tangent(BeforeRelative).Size() > 1000.0);
			C.Test->TestTrue(*FString::Printf(TEXT("%s: SlideKeep of the surface-parallel velocity, relative to the planet's real velocity, is kept"), *C.Name),
				Tangent(AfterRelative).Equals(Tangent(BeforeRelative) * Params.SlideKeep, 5.0));
		}
	}

	/**
	 * The ship waits at rest on the path of the orbiting planet, which runs into it. With bTurn it turns on the spot while it
	 * waits, so that omega is not zero and the contact's leaving it alone shows; without, nothing moves the ship at all.
	 * With bClamped the case runs on clamped frames (see CheckClampedOrbit) and checks nothing else. ObliqueSin above zero
	 * moves the ship off the path by that fraction of the planet's and the ship's radii together, so the planet strikes its
	 * shoulder: 0.7071 for a contact normal at about 45 degrees to the planet's motion.
	 */
	TArray<FStep> MakeOrbitingSteps(bool bTurn, bool bClamped = false, double ObliqueSin = 0.0)
	{
		TSharedRef<FOrbitCase> Case = MakeShared<FOrbitCase>();
		TArray<FStep> Steps;
		// The orbital speed is a game-time speed: no clamped frames at 60 Hz either, unless the case is about the clamp.
		Steps.Add(MakeStep(TEXT("set up"), 10.0, [bClamped](FCase& C)
		{
			C.bKeepPhysicsClamp = bClamped;
			return SetUp(C, true);
		}));
		if (!bClamped)
		{
			Steps.Add(MakeStep(TEXT("log the alignment"), 5.0, [](FCase& C)
			{
				C.AlignmentFromFrame = C.FrameDts.Num();
				C.SetCVar(TEXT("skkb.PlanetContact.LogAlignment"), TEXT("1"));
				C.Alignment = MakeUnique<FAlignmentCapture>();
				GLog->AddOutputDevice(C.Alignment.Get());
				return true;
			}));
		}
		Steps.Add(MakeStep(TEXT("place the ship at rest on the planet's path"), 10.0, [Case, ObliqueSin](FCase& C)
		{
			AStellarSystemActor* System = FindSystem(C.GetWorld());
			Case->Planet = System ? System->FindPlanet(OrbitingPlanetId) : nullptr;
			if (!Case->Planet)
			{
				C.Fail(TEXT("the level has no orbiting planet"));
				return false;
			}
			Case->Token = C.Ship->GetPlanetContactTokenForTest(Case->Planet);
			if (Case->Token == 0)
			{
				return false;
			}
			// The orbit is flat around the system's origin. The ship waits where the planet will be in 2.5 s.
			const FVector Origin = System->GetActorLocation();
			FVector Radial = Case->Planet->GetActorLocation() - Origin;
			Radial.Z = 0.0;
			const double Radius = Radial.Size();
			const double RateDegS = Case->Planet->OrbitalSpeedDegS * Case->Planet->TimeScale;
			Case->SpeedCmS = FMath::DegreesToRadians(FMath::Abs(RateDegS)) * Radius;
			const double Phase = FMath::Atan2(Radial.Y, Radial.X) + FMath::DegreesToRadians(RateDegS * 2.5);
			// Off the path by OffsetCm, outward from the system's origin: 0 is head-on.
			const double OffsetCm = ObliqueSin * (Case->Planet->GetCollisionSphere()->GetScaledSphereRadius() + ShipRadiusCm(C));
			Place(C, Origin + FVector(FMath::Cos(Phase), FMath::Sin(Phase), 0.0) * (Radius + OffsetCm), FVector(-FMath::Sin(Phase), FMath::Cos(Phase), 0.0));
			return true;
		}));
		Steps.Add(PlacedStep());
		Steps.Add(MakeStep(TEXT("wait for the planet to run into the ship"), 30.0, [Case, bTurn](FCase& C)
		{
			if (C.MarkFrame == 0)
			{
				C.MarkFrame = 1;
				if (bTurn)
				{
					FFlightRawInput Raw;
					Raw.Turn = 1.f; // a steady yaw turn on the spot: omega is not zero, and the contact must leave it alone
					C.Ship->SetDebugInputOverride(true, Raw);
				}
			}
			Case->Touch = FindResolve(C, Case->Token, C.MeasureFrom, [](const FResolve&) { return true; });
			if (!Case->Touch.IsValid())
			{
				return false;
			}
			Case->TouchTimeS = C.TimeS();
			return true;
		}));
		Steps.Add(MakeStep(TEXT("let the contact play out"), 5.0, [Case](FCase& C) { return C.TimeS() - Case->TouchTimeS >= 1.0; }));
		Steps.Add(MakeStep(TEXT("check the record, the clock and the alignment"), 5.0, [Case, bTurn, bClamped, ObliqueSin](FCase& C)
		{
			if (bClamped)
			{
				CheckClampedOrbit(C, *Case, ObliqueSin > 0.0);
				return true;
			}
			const FResolve& Resolve = ResolveOf(C, Case->Touch);
			C.Info(Describe(C, Case->Touch));
			const double IncomingCmS = -FVector::DotProduct(Incoming(Resolve), Resolve.Normal);
			const double OutRelativeNormal = FVector::DotProduct(Outgoing(Resolve), Resolve.Normal);
			C.Info(FString::Printf(TEXT("touch record: new impact %d, bounced %d; body sweep speed %.2f m/s, carry speed %.2f m/s (orbit %.2f m/s); incoming normal %.2f m/s; outgoing relative normal %.3f m/s; ship out %.2f m/s along the normal, body carry %.2f"),
				Resolve.bNewImpact ? 1 : 0, Resolve.bBounced ? 1 : 0, Resolve.BodyVelocity.Size() / 100.0, Resolve.BodyCarryVelocity.Size() / 100.0, Case->SpeedCmS / 100.0, IncomingCmS / 100.0,
				OutRelativeNormal / 100.0, FVector::DotProduct(Resolve.SphereVelocityAfter, Resolve.Normal) / 100.0, FVector::DotProduct(Resolve.BodyCarryVelocity, Resolve.Normal) / 100.0));
			// The bounce is computed in the body's frame: out = min(Bounce x incoming, Max) relative to the planet. A bounce
			// computed from the ship's absolute velocity (zero here) and then shifted by the planet's would give 0.
			const PlanetContactMath::FParams Params = GetParams(C);
			const double ExpectedOutCmS = FMath::Min(Params.Bounce * IncomingCmS, Params.MaxBounceSpeedCmS);
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the touch record is a new impact and a bounce"), *C.Name), Resolve.bNewImpact && Resolve.bBounced);
			C.Test->TestNearlyEqual(*FString::Printf(TEXT("%s: the outgoing relative normal velocity is min(Bounce x incoming, Max)"), *C.Name), OutRelativeNormal, ExpectedOutCmS, 5.0);
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the outgoing relative normal velocity is not into the planet (%.3f m/s)"), *C.Name, OutRelativeNormal / 100.0), OutRelativeNormal >= -0.001);
			// The ship is left at its relative velocity plus the body's carry velocity, the planet's real (game-time) velocity:
			// that is the one to compare against, and the orbital speed is a game-time speed too. The sweep velocity, which
			// measured the approach, is the same on an unclamped frame; the clamp is raised for this case so it is.
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the ship leaves no slower along the normal than the planet moves"), *C.Name),
				FVector::DotProduct(Resolve.SphereVelocityAfter, Resolve.Normal) >= FVector::DotProduct(Resolve.BodyCarryVelocity, Resolve.Normal) - 0.001);
			C.Test->TestNearlyEqual(*FString::Printf(TEXT("%s: the carry velocity of the record is the orbital speed"), *C.Name), Resolve.BodyCarryVelocity.Size(), Case->SpeedCmS, 0.02 * Case->SpeedCmS);
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the ship was at rest: the planet ran into it, the ship did not fly into the planet (incoming %.2f of %.2f m/s)"), *C.Name, IncomingCmS / 100.0, Case->SpeedCmS / 100.0),
				IncomingCmS <= Case->SpeedCmS * 1.05 && IncomingCmS >= Case->SpeedCmS * 0.8);
			if (bTurn)
			{
				CheckSpinKept(C, Case->Touch.StepIndex, AngularVelocityDegS(C, FMath::Max(Case->Touch.StepIndex - 5, 0)));
			}
			else if (Case->Touch.StepIndex >= 1 && Case->Touch.StepIndex + 1 < C.Steps.Num())
			{
				// Nothing turns the ship, and the contact never writes omega: it is zero before, at and after the touch.
				const double Before = AngularVelocityDegS(C, Case->Touch.StepIndex - 1).Size();
				const double At = AngularVelocityDegS(C, Case->Touch.StepIndex).Size();
				const double After = AngularVelocityDegS(C, Case->Touch.StepIndex + 1).Size();
				C.Info(FString::Printf(TEXT("|omega| around the touch (deg/s): %.4f, %.4f, %.4f"), Before, At, After));
				C.Test->TestTrue(*FString::Printf(TEXT("%s: omega stays zero through the touch (%.4f, %.4f, %.4f deg/s)"), *C.Name, Before, At, After),
					FMath::Max3(Before, At, After) <= 0.5);
			}
			CheckClock(C);

			const TArray<double> Worst = C.Alignment->GetWorstCm();
			for (const FString& Line : C.Alignment->GetLines())
			{
				C.Info(Line);
			}
			if (C.Test->TestTrue(*FString::Printf(TEXT("%s: LogAlignment reported at least once"), *C.Name), Worst.Num() >= 1))
			{
				double Max = 0.0;
				for (const double Value : Worst)
				{
					Max = FMath::Max(Max, Value);
				}
				C.Info(FString::Printf(TEXT("LogAlignment worst over %d reports at %.0f Hz: %.4f cm"), Worst.Num(), C.TargetHz, Max));
				// The error of extrapolating one frame grows with the square of the frame: a stalled frame (a garbage
				// collection, another editor's work) breaks the 2 cm bound without any fault in the sampling. A window that
				// held such a frame is not measured.
				double LongestFrameS = 0.0;
				for (int32 Index = C.AlignmentFromFrame; Index < C.FrameDts.Num(); ++Index)
				{
					LongestFrameS = FMath::Max(LongestFrameS, C.FrameDts[Index]);
				}
				const double TargetFrameS = 1.0 / C.TargetHz;
				if (LongestFrameS > 1.5 * TargetFrameS)
				{
					C.Info(FString::Printf(TEXT("the 2 cm bound is not checked: the alignment window held a %.1f ms frame (target %.1f ms, limit %.1f ms)"),
						LongestFrameS * 1000.0, TargetFrameS * 1000.0, 1.5 * TargetFrameS * 1000.0));
				}
				else
				{
					C.Test->TestTrue(*FString::Printf(TEXT("%s: the worst one-frame extrapolation error is at most 2 cm (%.4f; longest frame %.1f ms)"), *C.Name, Max, LongestFrameS * 1000.0), Max <= 2.0);
				}
			}
			return true;
		}));
		return Steps;
	}

	// ---- squeezed between a planet and the boundary ------------------------------------------------------------------

	struct FSqueezeCase
	{
		APlanet* Planet = nullptr;
		uint32 Token = 0;
		FVector BoundaryCentre = FVector::ZeroVector;
		double LimitCm = 0.0;
		FVector Direction = FVector::ForwardVector;
		double WorstExcessCm = -TNumericLimits<double>::Max();
		int32 Frames = 0;
		bool bNonFinite = false;
		double FoundS = 0.0;
	};

	void CheckInside(FCase& C, FSqueezeCase& Case)
	{
		const FVector Centre = SphereCentre(C);
		const FVector Velocity = C.Ship->GetFlightVelocity();
		++Case.Frames;
		if (Centre.ContainsNaN() || Velocity.ContainsNaN())
		{
			Case.bNonFinite = true;
			return;
		}
		Case.WorstExcessCm = FMath::Max(Case.WorstExcessCm, (Centre - Case.BoundaryCentre).Size() - Case.LimitCm);
	}

	/** True when a step has a resolve of the planet and a boundary stage that changed the ship: both stages ran in it. */
	bool FindSqueezeStep(const FCase& C, uint32 Token, int32& OutCount)
	{
		OutCount = 0;
		for (int32 StepIndex = C.MeasureFrom; StepIndex < C.Steps.Num(); ++StepIndex)
		{
			const SKKBShipContact::FStepResult& Result = C.Steps[StepIndex].Result;
			bool bResolved = false;
			for (const FResolve& Resolve : Result.Resolves)
			{
				bResolved |= Resolve.Token == Token;
			}
			OutCount += (bResolved && Result.bBoundaryModified) ? 1 : 0;
		}
		return OutCount > 0;
	}

	TArray<FStep> MakeSqueezeSteps()
	{
		TSharedRef<FSqueezeCase> Case = MakeShared<FSqueezeCase>();
		TArray<FStep> Steps;
		Steps.Add(SetUpStep());
		Steps.Add(MakeStep(TEXT("place the ship against the boundary, 30 m from the gap"), 10.0, [Case](FCase& C)
		{
			AStellarSystemActor* System = FindSystem(C.GetWorld());
			AWorldBoundaryActor* Boundary = FindBoundary(C.GetWorld());
			Case->Planet = System ? System->FindPlanet(SqueezePlanetId) : nullptr;
			if (!Case->Planet || !Boundary)
			{
				C.Fail(TEXT("the level has no squeeze planet or no world boundary"));
				return false;
			}
			Case->Token = C.Ship->GetPlanetContactTokenForTest(Case->Planet);
			if (Case->Token == 0)
			{
				return false;
			}
			if (Boundary->Shape != EWorldBoundaryShape::Sphere)
			{
				C.Fail(TEXT("the level's boundary is not a sphere: Extent - r is only the limit of a sphere"));
				return false;
			}
			Case->BoundaryCentre = Boundary->GetActorLocation();
			Case->LimitCm = Boundary->ExtentCm - ShipRadiusCm(C);
			// The gap is where the planet's far side is: on the line from the boundary's centre through the planet. The ship
			// starts 20 cm inside the limit, 30 m along the boundary from that line, and flies at the line's inner end.
			const FVector Radial = (Case->Planet->GetActorLocation() - Case->BoundaryCentre).GetSafeNormal();
			const FVector Along = FVector::CrossProduct(FVector::UpVector, Radial).GetSafeNormal();
			const double Reach = Case->LimitCm - 20.0;
			const double Angle = 3000.0 / Reach;
			const FVector Start = Case->BoundaryCentre + (Radial * FMath::Cos(Angle) - Along * FMath::Sin(Angle)) * Reach;
			Case->Direction = (Case->BoundaryCentre + Radial * Reach - Start).GetSafeNormal();
			Place(C, Start, Case->Direction);
			return true;
		}));
		Steps.Add(PlacedStep());
		Steps.Add(MakeStep(TEXT("fly at 50 m/s into the gap until a step ran both stages"), TouchTimeoutS, [Case](FCase& C)
		{
			if (C.MarkFrame == 0)
			{
				C.MarkFrame = 1;
				FlyAt(C, Case->Direction, 50.0);
			}
			CheckInside(C, *Case);
			int32 Count = 0;
			if (!FindSqueezeStep(C, Case->Token, Count))
			{
				return false;
			}
			Case->FoundS = C.TimeS();
			return true;
		}));
		Steps.Add(MakeStep(TEXT("stay in the squeeze for 1.5 s"), 10.0, [Case](FCase& C)
		{
			CheckInside(C, *Case);
			return C.TimeS() - Case->FoundS >= 1.5;
		}));
		Steps.Add(MakeStep(TEXT("check the squeeze"), 5.0, [Case](FCase& C)
		{
			int32 Count = 0;
			FindSqueezeStep(C, Case->Token, Count);
			C.Info(FString::Printf(TEXT("%d steps ran a planet resolve and a boundary change; %d frames checked; worst centre excess over Extent - r: %.4f cm"), Count, Case->Frames, Case->WorstExcessCm));
			C.Test->TestTrue(*FString::Printf(TEXT("%s: a step has both a body resolve and bBoundaryModified (%d)"), *C.Name, Count), Count > 0);
			C.Test->TestFalse(*FString::Printf(TEXT("%s: the ship is finite on every frame"), *C.Name), Case->bNonFinite);
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the ship's sphere centre is inside Extent - r on every frame (worst excess %.4f cm)"), *C.Name, Case->WorstExcessCm), Case->WorstExcessCm <= 0.1);
			// bBoundaryModified can be round-off noise: the ship was also really pressed against the limit by the planet.
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the ship reached the limit: its centre came within 1 cm of Extent - r (%.4f)"), *C.Name, Case->WorstExcessCm), Case->WorstExcessCm >= -1.0);
			return true;
		}));
		return Steps;
	}

	// ---- other colliders and queries -------------------------------------------------------------------------------------

	struct FCubeCase
	{
		AStaticMeshActor* Cube = nullptr;
	};

	TArray<FStep> MakeOthersUnchangedSteps()
	{
		TSharedRef<FCubeCase> Case = MakeShared<FCubeCase>();
		TArray<FStep> Steps;
		Steps.Add(SetUpStep());
		Steps.Add(MakeStep(TEXT("place the ship 3 m from the BlockAll cube"), 10.0, [Case](FCase& C)
		{
			for (TActorIterator<AStaticMeshActor> It(C.GetWorld()); It; ++It)
			{
				if (It->ActorHasTag(CubeTag))
				{
					Case->Cube = *It;
					break;
				}
			}
			if (!Case->Cube)
			{
				C.Fail(FString::Printf(TEXT("the level has no static mesh actor tagged %s (the BlockAll cube)"), *CubeTag.ToString()));
				return false;
			}
			const FBox Box = Case->Cube->GetComponentsBoundingBox();
			Place(C, FVector(Box.Max.X + ShipRadiusCm(C) + 300.0, Box.GetCenter().Y, Box.GetCenter().Z), FVector(-1.0, 0.0, 0.0));
			return true;
		}));
		Steps.Add(PlacedStep());
		Steps.Add(MakeStep(TEXT("fly into the cube at 20 m/s"), TouchTimeoutS, [Case](FCase& C)
		{
			if (C.MarkFrame == 0)
			{
				C.MarkFrame = 1;
				FlyAt(C, FVector(-1.0, 0.0, 0.0), 20.0);
			}
			return CountEvents(C, Case->Cube, true) >= 1;
		}));
		Steps.Add(MakeStep(TEXT("check the cube and the traces"), 5.0, [Case](FCase& C)
		{
			C.Info(FString::Printf(TEXT("cube contacts: %d new, %d continuing"), CountEvents(C, Case->Cube, true), CountEvents(C, Case->Cube, false)));
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the cube gives a Chaos OnContact with bNewImpact"), *C.Name), CountEvents(C, Case->Cube, true) >= 1);
			UWorld* World = C.GetWorld();
			AStellarSystemActor* System = FindSystem(World);
			if (!C.Test->TestNotNull(*FString::Printf(TEXT("%s: the stellar system"), *C.Name), System))
			{
				return true;
			}
			TArray<AActor*> Bodies;
			Bodies.Add(System->FindStar(StarId));
			Bodies.Add(System->FindPlanet(StaticPlanetId));
			Bodies.Add(System->FindPlanet(OrbitingPlanetId));
			Bodies.Add(System->FindPlanet(SqueezePlanetId));
			const TPair<ECollisionChannel, const TCHAR*> Channels[] = {{ECC_Visibility, TEXT("Visibility")}, {ECC_Camera, TEXT("Camera")}};
			for (AActor* Body : Bodies)
			{
				USphereComponent* Sphere = SphereOf(Body);
				if (!C.Test->TestNotNull(*FString::Printf(TEXT("%s: a body with a collision sphere"), *C.Name), Sphere))
				{
					continue;
				}
				const FVector Centre = Sphere->GetComponentLocation();
				const FVector Start = Centre + FVector(0.0, 0.0, Sphere->GetScaledSphereRadius() + 500.0);
				for (const TPair<ECollisionChannel, const TCHAR*>& Channel : Channels)
				{
					FHitResult Hit;
					const FCollisionQueryParams Query(SCENE_QUERY_STAT(PlanetContactPIE), false, C.Ship.Get());
					const bool bHit = World->LineTraceSingleByChannel(Hit, Start, Centre, Channel.Key, Query);
					C.Test->TestTrue(*FString::Printf(TEXT("%s: a %s line trace toward %s hits its collision sphere (hit %s)"), *C.Name, Channel.Value, *Body->GetName(),
						*GetNameSafe(Hit.GetComponent())), bHit && Hit.GetComponent() == Sphere);
				}
			}
			return true;
		}));
		return Steps;
	}

	// ---- the main map -----------------------------------------------------------------------------------------------

	TArray<FStep> MakeMainMapSteps()
	{
		TArray<FStep> Steps;
		Steps.Add(MakeStep(TEXT("let play begin"), 10.0, [](FCase& C) { return ++C.MarkFrame >= 10; }));
		Steps.Add(MakeStep(TEXT("check the bodies' profile and the ship's response"), 30.0, [](FCase& C)
		{
			UWorld* World = C.GetWorld();
			int32 Planets = 0;
			int32 Stars = 0;
			int32 Wrong = 0;
			const auto CheckSphere = [&](const AActor* Body, const USphereComponent* Sphere)
			{
				const bool bRight = Sphere && Sphere->GetCollisionProfileName() == StellarCollision::ProfileName
					&& Sphere->GetCollisionObjectType() == StellarCollision::Channel;
				if (!bRight)
				{
					++Wrong;
					C.Info(FString::Printf(TEXT("%s has profile %s"), *GetNameSafe(Body), Sphere ? *Sphere->GetCollisionProfileName().ToString() : TEXT("(no sphere)")));
				}
			};
			for (TActorIterator<APlanet> It(World); It; ++It)
			{
				++Planets;
				CheckSphere(*It, It->GetCollisionSphere());
			}
			for (TActorIterator<AStar> It(World); It; ++It)
			{
				++Stars;
				CheckSphere(*It, It->GetCollisionSphere());
			}
			C.Info(FString::Printf(TEXT("L_SolarSystem has %d planets and %d stars (%d actors)"), Planets, Stars, World->GetActorCount()));
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the main map has planets and stars (%d, %d)"), *C.Name, Planets, Stars), Planets > 0 && Stars > 0);
			C.Test->TestEqual(*FString::Printf(TEXT("%s: every planet and star sphere has the SKKBStellarBody profile"), *C.Name), Wrong, 0);
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the ship's body ignores the StellarBody channel"), *C.Name),
				C.Ship->GetBody()->GetCollisionResponseToChannel(StellarCollision::Channel) == ECR_Ignore);

			// Informational, no assertion: what the per-frame body collection costs here, the same call the ship's pre-tick
			// makes, on this world. The number goes to the log and the report.
			SKKBPlanetContact::FTracker Tracker;
			SKKBShipContact::FSnapshot Snapshot;
			constexpr double DtS = 1.0 / 60.0;
			constexpr int32 Iterations = 2000;
			SKKBPlanetContact::Collect(*World, DtS, DtS, DtS, Tracker, Snapshot);
			const double Start = FPlatformTime::Seconds();
			for (int32 Index = 0; Index < Iterations; ++Index)
			{
				SKKBPlanetContact::Collect(*World, DtS, DtS, DtS * (Index + 2), Tracker, Snapshot);
			}
			const double PerCallUs = (FPlatformTime::Seconds() - Start) * 1.0e6 / Iterations;
			C.Info(FString::Printf(TEXT("informational: SKKBPlanetContact::Collect on L_SolarSystem in PIE: %.2f us per call (%d calls, %d bodies, %d actors in the world)"),
				PerCallUs, Iterations, Snapshot.Bodies.Num(), World->GetActorCount()));
			return true;
		}));
		return Steps;
	}

	// ---- the score ---------------------------------------------------------------------------------------------------

	struct FScoreCase
	{
		int32 InterruptsBefore = 0; // before the hit
		double ReturnS = 0.0;		// when the return touch was seen
		int32 InterruptsReopened = 0; // when the second combo was opened: the count the slide must not move
		double ReopenS = 0.0;
		int32 Frames = 0;
		int32 WrongFrames = 0;
	};

	TArray<FStep> MakeScoreSteps()
	{
		TSharedRef<FImpactCase> Case = MakeShared<FImpactCase>();
		Case->BodyId = StaticPlanetId;
		Case->SpinDegS = 0.0;
		TSharedRef<FScoreCase> Score = MakeShared<FScoreCase>();
		TArray<FStep> Steps;
		Steps.Add(SetUpStep());
		Steps.Add(MakePlaceApproachStep(Case));
		Steps.Add(PlacedStep());
		Steps.Add(MakeStep(TEXT("open a combo"), 5.0, [Score](FCase& C)
		{
			USKKBScoreComponent* Component = C.Ship->GetScoreComponent();
			if (!Component)
			{
				C.Fail(TEXT("the ship has no score component"));
				return false;
			}
			Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
			const FSKKBScoreSnapshot Snapshot = Component->GetSnapshot();
			Score->InterruptsBefore = Snapshot.InterruptCount;
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the combo is open before the hit"), *C.Name), Snapshot.bComboActive);
			return true;
		}));
		Steps.Add(MakeStep(TEXT("hit the planet at 100 m/s"), TouchTimeoutS, [Case](FCase& C)
		{
			if (C.MarkFrame == 0)
			{
				C.MarkFrame = 1;
				SetInput(C, 1.f, true);
				FlyAt(C, Case->Approach.Direction, Case->ImpulseMs);
			}
			return CountEvents(C, Case->Body, true) >= 1;
		}));
		Steps.Add(MakeStep(TEXT("the interrupt arrives"), 5.0, [Score](FCase& C)
		{
			return C.Ship->GetScoreComponent()->GetSnapshot().InterruptCount >= Score->InterruptsBefore + 1;
		}));
		// The hit closed the combo, so a slide cannot interrupt anything now. The ship leaves, is pressed back (the return is
		// a re-armed new impact, about 1 s later) and slides on: wait for that return and half a second of continuing touches.
		Steps.Add(MakeStep(TEXT("the ship comes back to the surface"), 5.0, [Case, Score](FCase& C)
		{
			const FTouch Bounce = FindResolve(C, Case->Token, C.MeasureFrom, [](const FResolve& Resolve) { return Resolve.bBounced; });
			if (!Bounce.IsValid())
			{
				return false;
			}
			if (!FindResolve(C, Case->Token, Bounce.StepIndex + 1, [](const FResolve& Resolve) { return Resolve.bNewImpact; }).IsValid())
			{
				return false;
			}
			Score->ReturnS = C.TimeS();
			return true;
		}));
		Steps.Add(MakeStep(TEXT("half a second of continuing touches"), 5.0, [Score](FCase& C) { return C.TimeS() - Score->ReturnS >= 0.5; }));
		// Open a combo again. Now an interrupt would count, so the slide can fail: if the continuing contacts did not hold the
		// score's re-arm timer (PlanetContactRearmSeconds, 0.35 s) down, the next pending planet hit would settle this combo.
		Steps.Add(MakeStep(TEXT("open a second combo"), 5.0, [Score](FCase& C)
		{
			USKKBScoreComponent* Component = C.Ship->GetScoreComponent();
			Component->EmitEventForDebug(ESKKBScoreEventKind::NearMiss);
			const FSKKBScoreSnapshot Snapshot = Component->GetSnapshot();
			Score->InterruptsReopened = Snapshot.InterruptCount;
			Score->ReopenS = C.TimeS();
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the second combo is open"), *C.Name), Snapshot.bComboActive);
			C.Test->TestEqual(*FString::Printf(TEXT("%s: the count is still the hit's alone"), *C.Name), Snapshot.InterruptCount, Score->InterruptsBefore + 1);
			return true;
		}));
		Steps.Add(MakeStep(TEXT("keep the thrust on for 1.8 s"), 10.0, [Score](FCase& C)
		{
			const FSKKBScoreSnapshot Snapshot = C.Ship->GetScoreComponent()->GetSnapshot();
			++Score->Frames;
			Score->WrongFrames += (Snapshot.InterruptCount != Score->InterruptsReopened || !Snapshot.bComboActive) ? 1 : 0;
			return C.TimeS() - Score->ReopenS >= 1.8;
		}));
		Steps.Add(MakeStep(TEXT("check the score"), 5.0, [Case, Score](FCase& C)
		{
			const USKKBScoreComponent* Component = C.Ship->GetScoreComponent();
			const FSKKBScoreSnapshot Snapshot = Component->GetSnapshot();
			C.Info(FString::Printf(TEXT("interrupts %d after the hit, %d when the second combo opened, %d at the end (combo open: %d); %d frames of thrust, %d with another count or a closed combo; latched %d ids; planet events %d new, %d continuing"),
				Score->InterruptsBefore + 1, Score->InterruptsReopened, Snapshot.InterruptCount, Snapshot.bComboActive ? 1 : 0, Score->Frames, Score->WrongFrames,
				Component->GetLatchedBodyIdsForTest().Num(), CountEvents(C, Case->Body, true), CountEvents(C, Case->Body, false)));
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the latch holds the planet"), *C.Name), Component->GetLatchedBodyIdsForTest().Contains(Case->Body->GetUniqueID()));
			C.Test->TestEqual(*FString::Printf(TEXT("%s: the interrupt count rose by exactly 1 on the hit"), *C.Name), Score->InterruptsReopened, Score->InterruptsBefore + 1);
			C.Test->TestEqual(*FString::Printf(TEXT("%s: the slide did not interrupt the second combo: the count did not move"), *C.Name), Snapshot.InterruptCount, Score->InterruptsReopened);
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the second combo is still open"), *C.Name), Snapshot.bComboActive);
			C.Test->TestEqual(*FString::Printf(TEXT("%s: no frame of the slide saw another count or a closed combo"), *C.Name), Score->WrongFrames, 0);
			C.Test->TestTrue(*FString::Printf(TEXT("%s: the slide was a run of continuing touches (%d)"), *C.Name, CountEvents(C, Case->Body, false)), CountEvents(C, Case->Body, false) > 10);
			CheckNoDeepOverlap(C, Case->Token);
			return true;
		}));
		return Steps;
	}

	// ---- queueing --------------------------------------------------------------------------------------------------

	/** Opens MapPath in PIE and runs Steps in it. */
	bool QueueCase(FAutomationTestBase* Test, const TCHAR* MapPath, double TargetHz, const FString& Name, TArray<FStep> Steps)
	{
		// The editor's analytics upload fails without a network and logs a LogHttp warning at whatever moment its timer fires.
		// A PIE case runs for seconds, so it is the likely victim: the warning is not the case's, and must not turn it into
		// a test that passes with warnings. The expected-message rule is by severity at least Warning, so it also hides a LogHttp
		// error. It belongs in the runner (analytics off on the command line), which would cover the other PIE specs too.
		Test->AddExpectedMessagePlain(TEXT("LogHttp:"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1);
		if (!AutomationOpenMap(MapPath))
		{
			Test->AddError(FString::Printf(TEXT("could not open %s"), MapPath));
			return false;
		}
		const TSharedRef<FCase> Case = MakeShared<FCase>();
		Case->Test = Test;
		Case->Name = Name;
		Case->TargetHz = TargetHz;
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForShipCommand(Case));
		ADD_LATENT_AUTOMATION_COMMAND(FRunStepsCommand(Case, MoveTemp(Steps)));
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForPieEndCommand(Test));
		return true;
	}

	/**
	 * A run stopped mid-case (Stop in the Session Frontend, a killed worker) never reaches FCase::Cleanup. The physics clamp
	 * the case raised must still come back, through EndPIE: UPhysicsSettings is a default-config object, and a value left in
	 * the editor would go into Config/DefaultEngine.ini with the next save from Project Settings.
	 */
	bool QueueStoppedRunCase(FAutomationTestBase* Test)
	{
		Test->AddExpectedMessagePlain(TEXT("LogHttp:"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1);
		if (!AutomationOpenMap(TestMapPath))
		{
			Test->AddError(FString::Printf(TEXT("could not open %s"), TestMapPath));
			return false;
		}
		const TSharedRef<FCase> Case = MakeShared<FCase>();
		Case->Test = Test;
		Case->Name = TEXT("a run stopped mid-case");
		const TSharedRef<float> ClampBefore = MakeShared<float>(0.f);
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForShipCommand(Case));
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Case, ClampBefore]()
		{
			*ClampBefore = UPhysicsSettings::Get()->MaxPhysicsDeltaTime;
			Case->RaiseMaxPhysicsDeltaTime(*ClampBefore + 0.1f);
			Case->Test->TestTrue(TEXT("the case raised the clamp"), UPhysicsSettings::Get()->MaxPhysicsDeltaTime > *ClampBefore);
			return true;
		}));
		// The stop: PIE ends, and the case's steps never run again, so Cleanup never does.
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForPieEndCommand(Test));
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Case, ClampBefore]()
		{
			Case->Test->TestEqual(TEXT("PIE ending put the physics clamp back"), UPhysicsSettings::Get()->MaxPhysicsDeltaTime, *ClampBefore);
			Case->Test->TestFalse(TEXT("and the EndPIE binding is gone"), Case->EndPieHandle.IsValid());
			Case->RestoreMaxPhysicsDeltaTime(); // whatever the checks found, leave the editor as it was
			return true;
		}));
		return true;
	}
}

#define SKKB_PLANET_PIE_TEST(ClassName, PrettyName, MapPath, Hz, StepsExpression) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(ClassName, "SKKB.Ship.PlanetContactPIE." PrettyName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter) \
	bool ClassName::RunTest(const FString& Parameters) \
	{ \
		using namespace SKKBPlanetContactPIE; \
		return QueueCase(this, MapPath, Hz, TEXT(PrettyName), StepsExpression); \
	}

SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEHeadOnStatic60, "100 m per s head-on into the static planet", TestMapPath, 60.0,
	MakeHeadOnSteps(StaticPlanetId, false, true))
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEHeadOnStatic30, "100 m per s head-on into the static planet at 30 Hz", TestMapPath, 30.0,
	MakeHeadOnSteps(StaticPlanetId, false, true))
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEShare, "8 m per s head-on into the static planet bounces at the share of the speed", TestMapPath, 60.0,
	MakeShareSteps())
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEAngledStatic, "45 degrees 100 m per s into the static planet", TestMapPath, 60.0,
	MakeAngledSteps())
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEHeadOnStar, "100 m per s head-on into the star", TestMapPath, 60.0,
	MakeHeadOnSteps(StarId, true, false))

SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIESlide, "holding thrust into the planet settles into a slide", TestMapPath, 60.0,
	MakeSlideSteps())
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEOrbiting60, "the orbiting planet runs into a ship at rest", TestMapPath, 60.0,
	MakeOrbitingSteps(false))
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEOrbiting30, "the orbiting planet runs into a ship at rest at 30 Hz", TestMapPath, 30.0,
	MakeOrbitingSteps(false))
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEOrbitingTurning, "the orbiting planet runs into a ship turning on the spot", TestMapPath, 60.0,
	MakeOrbitingSteps(true))
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEOrbitingClamped, "the orbiting planet on clamped frames leaves the ship at its real speed", TestMapPath, 15.0,
	MakeOrbitingSteps(false, true))
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEOrbitingClampedOblique, "the orbiting planet strikes a ship obliquely on clamped frames", TestMapPath, 15.0,
	MakeOrbitingSteps(false, true, 0.7071))

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSKKBPlanetContactPIEStoppedRun, "SKKB.Ship.PlanetContactPIE.a run stopped mid-case puts the physics clamp back",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSKKBPlanetContactPIEStoppedRun::RunTest(const FString& Parameters)
{
	return SKKBPlanetContactPIE::QueueStoppedRunCase(this);
}
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIESqueeze, "squeezed between a planet and the boundary", TestMapPath, 60.0,
	MakeSqueezeSteps())
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEOthersUnchanged, "other colliders and queries are unchanged", TestMapPath, 60.0,
	MakeOthersUnchangedSteps())
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEMainMap, "the main map's bodies use the new profile", MainMapPath, 60.0,
	MakeMainMapSteps())
SKKB_PLANET_PIE_TEST(FSKKBPlanetContactPIEScore, "a planet hit reaches the score once", TestMapPath, 60.0,
	MakeScoreSteps())

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

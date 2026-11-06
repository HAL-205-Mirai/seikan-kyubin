#include "Ship/SeikanShipPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputMappingContext.h"
#include "PhysicsEngine/BodySetup.h"
#include "Score/SeikanScoreComponent.h"
#include "Ship/SeikanShipLog.h"
#include "World/SolarSystemActor.h"

namespace
{
	UEnhancedInputLocalPlayerSubsystem* GetInputSubsystemForController(const AController* Controller)
	{
		const APlayerController* PC = Cast<APlayerController>(Controller);
		return PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	}
}

#if ENABLE_DRAW_DEBUG
namespace SeikanShipConsole
{
	TAutoConsoleVariable<int32> CVarShowAttachPoints(
		TEXT("seikan.ShowAttachPoints"), 0,
		TEXT("1: draws every Seikan ship's attach points (axes and names) each frame."));
}
#endif

ASeikanShipPawn::ASeikanShipPawn()
{
	ShipModel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShipModel"));
	ShipModel->SetupAttachment(GetVisualRoot());
	// The game ship hangs its own model on the visual root, so the body's 1 m sphere is not drawn over it: the
	// plugin's VisualMesh copy stays empty (bVisualCopiesBody) and new Blueprints of this pawn start without it.
	bVisualCopiesBody = false;
	// Visual only, like the plugin's VisualMesh: the body carries the collision and the mass.
	ShipModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShipModel->SetGenerateOverlapEvents(false);

	// The game's numbers live in the ship's own default subobject, so the plugin's Tuning has the prototype's values
	// without an asset. A Blueprint that points Tuning at another asset overrides them.
	ShipTuning = CreateDefaultSubobject<USeikanShipTuning>(TEXT("ShipTuning"));
	Tuning = ShipTuning;

	// The score and combo system rides on every Seikan ship; it finds its tuning through the game config.
	ScoreComponent = CreateDefaultSubobject<USeikanScoreComponent>(TEXT("ScoreComponent"));

	// One scene component per attach point, named after it, on its row's parent; GetAttachPoint finds it by that
	// name. Construction places them.
	for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
	{
		const ESeikanAttachPoint Point = static_cast<ESeikanAttachPoint>(Index);
		const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point);
		if (!Spec)
		{
			continue; // SeikanKyubin.Ship.AttachPoints reports a point without a row
		}
		USceneComponent* Component = CreateDefaultSubobject<USceneComponent>(SeikanAttachPoints::GetPointName(Point));
		Component->SetupAttachment(Spec->Parent == ESeikanAttachParent::Body ? GetBody() : GetVisualRoot());
	}
}

void ASeikanShipPawn::PostInitProperties()
{
	Super::PostInitProperties();
	// A Blueprint CDO and its instances copy plain object pointers from the archetype after the constructor ran,
	// so the pointers must be straightened again once the copy is done.
	NormalizeTuningReferences();
}

void ASeikanShipPawn::PostLoad()
{
	Super::PostLoad();
	// A level instance saved before this code existed may carry the archetype's tuning subobject in its saved
	// properties (the delta serialisation omits values equal to the archetype).
	NormalizeTuningReferences();
}

void ASeikanShipPawn::NormalizeTuningReferences()
{
	// Only instanced references are remapped from a template's subobject to the new object's own. ShipTuning and
	// Tuning are plain pointers, so they can point at another ship's ShipTuning (the C++ CDO's, the Blueprint
	// CDO's, or a ship used as a spawn template); the ship must fly its own. An asset Tuning (a teammate's
	// override) is a real choice and stays.
	USeikanShipTuning* Own = Cast<USeikanShipTuning>(GetDefaultSubobjectByName(TEXT("ShipTuning")));
	if (!Own)
	{
		return;
	}
	ShipTuning = Own;

	const bool bAnotherShipsTuning = Tuning && Tuning.Get() != Own
		&& Tuning->GetFName() == Own->GetFName()
		&& Tuning->HasAnyFlags(RF_DefaultSubObject)
		&& Tuning->GetOuter() != this
		&& Tuning->GetOuter()->IsA<ASeikanShipPawn>();
	if (!Tuning || bAnotherShipsTuning)
	{
		Tuning = Own;
	}
}

void ASeikanShipPawn::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// The model, the collision scale and the attach points all come from the numbers, so a Blueprint only sets the
	// model mesh; its Tuning keeps the ship's own ShipTuning unless it points at another asset.
	ApplyShipTuning();
}

const USeikanShipTuning* ASeikanShipPawn::GetShipNumbers() const
{
	// A plain UFlightControlTuning (another team's tuning asset) has none of the size numbers; the game's defaults
	// are what the ship falls back to until the asset is migrated to a USeikanShipTuning.
	if (const USeikanShipTuning* Numbers = Cast<USeikanShipTuning>(Tuning))
	{
		return Numbers;
	}
	return GetDefault<USeikanShipTuning>();
}

bool ASeikanShipPawn::IsTuningOwnedByShip() const
{
	return ShipTuning && Tuning.Get() == ShipTuning.Get();
}

FTransform ASeikanShipPawn::ComputeModelTransform() const
{
	const USeikanShipTuning* Numbers = GetShipNumbers();
	if (!ShipModelMesh || !Numbers)
	{
		return FTransform::Identity;
	}

	const FBoxSphereBounds Bounds = ShipModelMesh->GetBounds();
	const double Scale = Bounds.SphereRadius > 0.0 && Numbers->ModelRadiusM > 0.f
		? static_cast<double>(Numbers->ModelRadiusM) * 100.0 / Bounds.SphereRadius // m to the bounds' cm
		: 1.0;
	const FRotator Rotation(0.f, Numbers->ModelYawDeg, 0.f);
	// Turn and scale the bounds' centre onto the pivot, as the setup script did, so the anchors measure the model
	// where it actually is.
	const FVector Translation = -Rotation.RotateVector(Bounds.Origin * Scale);
	return FTransform(Rotation, Translation, FVector(Scale));
}

float ASeikanShipPawn::ComputeBodyScale() const
{
	const USeikanShipTuning* Numbers = GetShipNumbers();
	const UStaticMesh* Mesh = Body ? Body->GetStaticMesh() : nullptr;
	if (!Mesh)
	{
		// A CDO has not run construction, so its Body component has no mesh yet; measure the authored body mesh.
		Mesh = BodyMesh.Get();
	}
	if (!Numbers || !Mesh)
	{
		return 1.f;
	}

	double Radius = 0.0;
	if (const UBodySetup* BodySetup = Mesh->GetBodySetup())
	{
		if (BodySetup->AggGeom.SphereElems.Num() > 0)
		{
			Radius = BodySetup->AggGeom.SphereElems[0].Radius;
		}
	}
	if (Radius <= 0.0)
	{
		// No simple sphere to measure: the whole mesh's bounds are the collision's size. The bounds sphere encloses the
		// whole mesh, not the collision shape, so CollisionRadiusM and the derived GroundClearance do not match the
		// hull; say so once per ship (ApplyShipTuning reads the scale twice per construction, so unguarded this would
		// warn on every call).
		if (!bWarnedNoCollisionSphere)
		{
			bWarnedNoCollisionSphere = true;
			UE_LOG(LogSeikanShip, Warning,
				TEXT("%s: no collision sphere on the body mesh; the body is scaled by the mesh bounds, so CollisionRadiusM and GroundClearance do not match the hull"),
				*GetName());
		}
		Radius = Mesh->GetBounds().SphereRadius;
	}
	if (Radius <= 0.0 || Numbers->CollisionRadiusM <= 0.f)
	{
		return 1.f;
	}
	return static_cast<float>(static_cast<double>(Numbers->CollisionRadiusM) * 100.0 / Radius);
}

void ASeikanShipPawn::ApplyShipTuning()
{
	ShipModel->SetStaticMesh(ShipModelMesh);

	const float Scale = ComputeBodyScale();
	// The body is the physics root: scaling it scales the collision sphere. The visual root, the camera and the
	// body-parented attach points divide the scale back out, so only the collision grows. The plugin's camera arm
	// computes the camera in world centimetres (the spring arm's UpdateDesiredArmLocation, and the chase camera's
	// override of it), so the arm length and height do not scale with the body; the camera's own relative scale
	// keeps its world scale at 1.
	// The body is the root, so this scale is the actor's: a spawn or level scale is replaced.
	Body->SetRelativeScale3D(FVector(Scale));
	VisualRoot->SetRelativeScale3D(FVector(1.0 / Scale));
	Camera->SetRelativeScale3D(FVector(1.0 / Scale));
	ShipModel->SetRelativeTransform(ComputeModelTransform());

	if (IsTuningOwnedByShip())
	{
		// Derived, never authored: the collision sphere's centre is its radius above the hull's bottom.
		ShipTuning->Body.GroundClearance = ShipTuning->CollisionRadiusM;
	}

	ApplyAttachPoints();
}

void ASeikanShipPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if ENABLE_DRAW_DEBUG
	if (SeikanShipConsole::CVarShowAttachPoints.GetValueOnGameThread() != 0)
	{
		DrawAttachPoints();
	}
#endif
}

USceneComponent* ASeikanShipPawn::GetAttachPoint(const ESeikanAttachPoint Point) const
{
	if (Point >= ESeikanAttachPoint::Count)
	{
		return nullptr;
	}
	// A hash lookup by the point's name: the components are default subobjects, so the name is their identity in the
	// Blueprint's data and on every spawned ship.
	return Cast<USceneComponent>(
		const_cast<ASeikanShipPawn*>(this)->GetDefaultSubobjectByName(SeikanAttachPoints::GetPointName(Point)));
}

FTransform ASeikanShipPawn::GetAttachPointTransform(const ESeikanAttachPoint Point) const
{
	const USceneComponent* Component = GetAttachPoint(Point);
	return Component ? Component->GetComponentTransform() : FTransform::Identity;
}

FBox ASeikanShipPawn::GetModelBox() const
{
	return ShipModelMesh ? ShipModelMesh->GetBounds().GetBox().TransformBy(ComputeModelTransform()) : FBox(ForceInit);
}

FVector ASeikanShipPawn::ComputeAttachPointLocation(const ESeikanAttachPoint Point) const
{
	bool bMirrored = false;
	const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point, &bMirrored);
	if (!Spec)
	{
		return FVector::ZeroVector;
	}
	const FVector* Nudge = AttachPointNudgesM.Find(Spec->Point);
	const FVector OffsetM = Spec->OffsetM + (Nudge ? *Nudge : FVector::ZeroVector);
	// The table is in metres; the world is in centimetres.
	FVector Location = SeikanAttachPoints::GetAnchorLocation(Spec->Anchor, GetModelBox()) + OffsetM * 100.0;
	if (bMirrored)
	{
		Location.Y = -Location.Y;
	}
	return Location;
}

bool ASeikanShipPawn::NudgeAttachPoint(const ESeikanAttachPoint Point, const FVector& DeltaM)
{
	bool bMirrored = false;
	const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point, &bMirrored);
	if (!Spec || !GetAttachPoint(Point))
	{
		return false;
	}
	AttachPointNudgesM.FindOrAdd(Spec->Point) += bMirrored ? FVector(DeltaM.X, -DeltaM.Y, DeltaM.Z) : DeltaM;
	ApplyAttachPoints();
	return true;
}

FString ASeikanShipPawn::DescribeAttachPointRow(const ESeikanAttachPoint Point) const
{
	const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point);
	if (!Spec)
	{
		return FString();
	}
	const FVector* Nudge = AttachPointNudgesM.Find(Spec->Point);
	return SeikanAttachPoints::FormatRow(*Spec, Spec->OffsetM + (Nudge ? *Nudge : FVector::ZeroVector));
}

void ASeikanShipPawn::ApplyAttachPoints()
{
	const float Scale = ComputeBodyScale();
	for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
	{
		const ESeikanAttachPoint Point = static_cast<ESeikanAttachPoint>(Index);
		USceneComponent* Component = GetAttachPoint(Point);
		if (!Component)
		{
			continue;
		}
		// ComputeAttachPointLocation measures the ship in its own cm. A point on the scaled body divides that scale
		// out again (so the point keeps its position and its scale of 1); one on the visual root sits there already.
		const bool bOnBody = Component->GetAttachParent() == GetBody();
		const FVector Location = ComputeAttachPointLocation(Point);
		Component->SetRelativeLocation(bOnBody ? Location / Scale : Location);
		Component->SetRelativeScale3D(bOnBody ? FVector(1.0 / Scale) : FVector::OneVector);
	}
}

void ASeikanShipPawn::DrawAttachPoints() const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
	{
		if (const USceneComponent* Component = GetAttachPoint(static_cast<ESeikanAttachPoint>(Index)))
		{
			const FVector Location = Component->GetComponentLocation();
			// Red X forward, green Y right, blue Z up, 40 cm long, over the model. Drawn for this frame only: the
			// viewport clears them after drawing, so a HighResShot (a second draw) misses them; Shot keeps them.
			// Drawn from Tick, before physics moves the body, so on a moving ship they trail by speed / frame rate.
			DrawDebugCoordinateSystem(World, Location, Component->GetComponentRotation(), 40.0f, false, -1.0f,
				SDPG_Foreground, 2.0f);
			// The name goes through the player's HUD. Duration 0 shows it for one frame; -1 would keep every frame's
			// copy forever (AHUD only expires text whose time is not -1).
			DrawDebugString(World, Location + FVector(0.0, 0.0, 15.0),
				SeikanAttachPoints::GetPointName(static_cast<ESeikanAttachPoint>(Index)).ToString(), nullptr,
				FColor::Yellow, 0.0f, true, 1.0f);
		}
	}
#endif
}

ASeikanShipPawn* ASeikanShipPawn::GetPlayerShip(const UObject* WorldContextObject)
{
	if (!WorldContextObject || !GEngine)
	{
		return nullptr;
	}

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	return PlayerController ? Cast<ASeikanShipPawn>(PlayerController->GetPawn()) : nullptr;
}

float ASeikanShipPawn::GetDistanceToSystemCentreM() const
{
	ASolarSystemActor* SolarSystem = CachedSolarSystem.Get();
	if (!IsValid(SolarSystem))
	{
		SolarSystem = nullptr;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ASolarSystemActor> It(World); It; ++It)
			{
				SolarSystem = *It;
				break;
			}
		}
		CachedSolarSystem = SolarSystem;
	}

	// The HUD reads metres, like the rest of the gameplay-facing values; the world is in centimetres.
	const FVector Centre = SolarSystem ? SolarSystem->GetActorLocation() : FVector::ZeroVector;
	return static_cast<float>(FVector::Dist(GetActorLocation(), Centre) / 100.0);
}

void ASeikanShipPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// The plugin binds the flight on this component first; the modules go on top, so their contexts can take
	// keys the flight does not use or take keys from it.
	BindModuleInput(Cast<UEnhancedInputComponent>(PlayerInputComponent));
}

void ASeikanShipPawn::NotifyControllerChanged()
{
	// APawn::NotifyControllerChanged ends by storing the new controller in PreviousController, so keep the old one
	// before Super updates it. Super also adds the plugin's flight context to the new controller.
	AController* const OldController = PreviousController;

	Super::NotifyControllerChanged();

	UEnhancedInputLocalPlayerSubsystem* const OldSubsystem = GetInputSubsystemForController(OldController);
	UEnhancedInputLocalPlayerSubsystem* const NewSubsystem = GetLocalPlayerInputSubsystem();
	for (const FSeikanShipInputContext& InputContext : GetModuleInputContexts())
	{
		if (!InputContext.Context)
		{
			continue;
		}
		if (OldSubsystem && OldSubsystem->HasMappingContext(InputContext.Context))
		{
			OldSubsystem->RemoveMappingContext(InputContext.Context);
		}
		if (NewSubsystem && !NewSubsystem->HasMappingContext(InputContext.Context))
		{
			NewSubsystem->AddMappingContext(InputContext.Context, InputContext.Priority);
		}
	}
}

void ASeikanShipPawn::RegisterModule(USeikanShipModuleComponent* Module)
{
	if (!Module || Modules.Contains(Module))
	{
		return;
	}
	Modules.Add(Module);

	// A module that joins a ship that is already possessed takes effect at once; on a later possession the input
	// component is bound in SetupPlayerInputComponent and the contexts are added in NotifyControllerChanged.
	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		Module->BindForShip(EnhancedInput);
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = GetLocalPlayerInputSubsystem())
	{
		for (const FSeikanShipInputContext& InputContext : Module->InputContexts)
		{
			if (InputContext.Context && !Subsystem->HasMappingContext(InputContext.Context))
			{
				Subsystem->AddMappingContext(InputContext.Context, InputContext.Priority);
			}
		}
	}
}

void ASeikanShipPawn::UnregisterModule(USeikanShipModuleComponent* Module)
{
	if (!Module)
	{
		return;
	}
	Modules.Remove(Module);

	// A module that leaves keeps no action bindings, so unregistering and registering again does not double them.
	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		EnhancedInput->ClearBindingsForObject(Module);
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = GetLocalPlayerInputSubsystem())
	{
		for (const FSeikanShipInputContext& InputContext : Module->InputContexts)
		{
			if (InputContext.Context && Subsystem->HasMappingContext(InputContext.Context))
			{
				Subsystem->RemoveMappingContext(InputContext.Context);
			}
		}
	}
}

void ASeikanShipPawn::BindModuleInput(UEnhancedInputComponent* Input)
{
	if (!Input)
	{
		return;
	}
	// BindForShip is a BlueprintNativeEvent: a module's binding can register or unregister modules and reallocate
	// Modules, so bind from a copy, the way NotifyControllerChanged's loop reads GetModuleInputContexts(). A module
	// bound earlier may have unregistered one of the copy's entries; binding it would keep it bound after it left
	// the ship.
	const TArray<TObjectPtr<USeikanShipModuleComponent>> Binding = Modules;
	for (const TObjectPtr<USeikanShipModuleComponent>& Module : Binding)
	{
		if (Module && Modules.Contains(Module))
		{
			Module->BindForShip(Input);
		}
	}
}

TArray<FSeikanShipInputContext> ASeikanShipPawn::GetModuleInputContexts() const
{
	TArray<FSeikanShipInputContext> Contexts;
	for (const TObjectPtr<USeikanShipModuleComponent>& Module : Modules)
	{
		if (Module)
		{
			Contexts.Append(Module->InputContexts);
		}
	}
	return Contexts;
}

bool ASeikanShipPawn::IsInputContextActive(const UInputMappingContext* Context) const
{
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = GetLocalPlayerInputSubsystem();
	return Context && Subsystem && Subsystem->HasMappingContext(Context);
}

UEnhancedInputLocalPlayerSubsystem* ASeikanShipPawn::GetLocalPlayerInputSubsystem() const
{
	return GetInputSubsystemForController(Controller);
}

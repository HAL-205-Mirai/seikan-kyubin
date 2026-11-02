#include "Ship/SeikanShipPawn.h"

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

#if !UE_BUILD_SHIPPING
namespace SeikanShipConsole
{
	void NudgeAttachPoint(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		ESeikanAttachPoint Point = ESeikanAttachPoint::Count;
		FVector DeltaM = FVector::ZeroVector;
		const bool bParsed = Args.Num() == 4 && SeikanAttachPoints::FindPointByName(Args[0], Point)
			&& LexTryParseString(DeltaM.X, *Args[1]) && LexTryParseString(DeltaM.Y, *Args[2])
			&& LexTryParseString(DeltaM.Z, *Args[3])
			// Atod takes "inf" and overflows to it, and a row with inf or nan would not compile when pasted.
			&& FMath::IsFinite(DeltaM.X) && FMath::IsFinite(DeltaM.Y) && FMath::IsFinite(DeltaM.Z);
		if (!bParsed)
		{
			FString Names;
			for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
			{
				Names += (Names.IsEmpty() ? TEXT("") : TEXT(", "))
					+ SeikanAttachPoints::GetPointName(static_cast<ESeikanAttachPoint>(Index)).ToString();
			}
			Out.Logf(TEXT("Usage: seikan.NudgeAttachPoint <Point> <dX> <dY> <dZ> (metres: X forward, Y right, Z up). Points: %s"),
				*Names);
			return;
		}

		int32 Ships = 0;
		for (TActorIterator<ASeikanShipPawn> It(World); It; ++It)
		{
			if (It->NudgeAttachPoint(Point, DeltaM))
			{
				++Ships;
				Out.Logf(TEXT("%s %s: %s"), *It->GetName(), *SeikanAttachPoints::GetPointName(Point).ToString(),
					*It->DescribeAttachPointRow(Point));
			}
		}
		if (Ships == 0)
		{
			Out.Logf(TEXT("seikan.NudgeAttachPoint: no Seikan ship with %s in this world"),
				*SeikanAttachPoints::GetPointName(Point).ToString());
		}
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice NudgeAttachPointCommand(
		TEXT("seikan.NudgeAttachPoint"),
		TEXT("seikan.NudgeAttachPoint <Point> <dX> <dY> <dZ>: moves an attach point of every Seikan ship by metres ")
		TEXT("(X forward, Y right, Z up) until play ends, and prints its table row to paste into SeikanShipAttachPoints.cpp."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&NudgeAttachPoint));
}
#endif

ASeikanShipPawn::ASeikanShipPawn()
{
	ShipModel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShipModel"));
	ShipModel->SetupAttachment(GetVisualRoot());
	// Visual only, like the plugin's VisualMesh: the body carries the collision and the mass.
	ShipModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShipModel->SetGenerateOverlapEvents(false);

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

void ASeikanShipPawn::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Construction writes the authored model onto ShipModel and places the attach points on it, so a Blueprint only
	// sets the mesh and its transform.
	ShipModel->SetStaticMesh(ShipModelMesh);
	ShipModel->SetRelativeTransform(ShipModelTransform);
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
	return ShipModelMesh ? ShipModelMesh->GetBounds().GetBox().TransformBy(ShipModelTransform) : FBox(ForceInit);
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
	for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
	{
		const ESeikanAttachPoint Point = static_cast<ESeikanAttachPoint>(Index);
		if (USceneComponent* Component = GetAttachPoint(Point))
		{
			Component->SetRelativeLocation(ComputeAttachPointLocation(Point));
		}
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

float ASeikanShipPawn::GetSystemRadiusM() const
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
	for (const TObjectPtr<USeikanShipModuleComponent>& Module : Modules)
	{
		if (Module)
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

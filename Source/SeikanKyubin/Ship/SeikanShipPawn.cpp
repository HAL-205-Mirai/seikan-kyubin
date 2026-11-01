#include "Ship/SeikanShipPawn.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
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

ASeikanShipPawn::ASeikanShipPawn()
{
	ShipModel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShipModel"));
	ShipModel->SetupAttachment(GetVisualRoot());
	// Visual only, like the plugin's VisualMesh: the body carries the collision and the mass.
	ShipModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShipModel->SetGenerateOverlapEvents(false);

	CargoMuzzle = CreateDefaultSubobject<USceneComponent>(TEXT("CargoMuzzle"));
	CargoMuzzle->SetupAttachment(GetBody());

	WingTipLeft = CreateDefaultSubobject<USceneComponent>(TEXT("WingTipLeft"));
	WingTipLeft->SetupAttachment(GetVisualRoot());

	WingTipRight = CreateDefaultSubobject<USceneComponent>(TEXT("WingTipRight"));
	WingTipRight->SetupAttachment(GetVisualRoot());
}

void ASeikanShipPawn::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Construction writes the authored values onto the components, so a Blueprint only tunes the four properties.
	ShipModel->SetStaticMesh(ShipModelMesh);
	ShipModel->SetRelativeTransform(ShipModelTransform);
	CargoMuzzle->SetRelativeLocation(CargoMuzzleOffset);
	WingTipRight->SetRelativeLocation(WingTipRightOffset);
	// The left wing tip is the right one mirrored across the model's centre plane.
	WingTipLeft->SetRelativeLocation(FVector(WingTipRightOffset.X, -WingTipRightOffset.Y, WingTipRightOffset.Z));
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

FTransform ASeikanShipPawn::GetCargoMuzzleTransform() const
{
	return CargoMuzzle ? CargoMuzzle->GetComponentTransform() : FTransform::Identity;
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

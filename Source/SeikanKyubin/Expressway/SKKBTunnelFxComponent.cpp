#include "Expressway/SKKBTunnelFxComponent.h"

#include "Camera/CameraComponent.h"
#include "Expressway/ExpresswayLook.h"
#include "Expressway/ExpresswayMath.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Ship/SKKBShipPawn.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** The engine's own post-process defaults: the base when the camera had no override of its own (Scene.cpp). */
	constexpr float EngineDefaultVignette = 0.4f;
	constexpr float EngineDefaultFringe = 0.f;
}

USKKBTunnelFxComponent::USKKBTunnelFxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the camera's arm, which flies in its own post-physics tick (BeginPlay makes that the order).
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> StreaksAsset(
		TEXT("/Game/Expressway/Tunnel/NS_SKKBTunnelStreaks.NS_SKKBTunnelStreaks"));
	StreaksSystem = StreaksAsset.Object;
}

void USKKBTunnelFxComponent::BeginPlay()
{
	Super::BeginPlay();

	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	if (!Ship)
	{
		return;
	}
	Camera = Ship->FindComponentByClass<UCameraComponent>();
	if (!IsValid(Camera))
	{
		// Without a camera the streaks have nowhere to hang and the post-process nothing to take over: build nothing.
		return;
	}
	Rider = Ship->FindComponentByClass<USKKBExpresswayRiderComponent>();
	if (StreaksSystem)
	{
		Streaks = NewObject<UNiagaraComponent>(GetOwner(), TEXT("TunnelFxStreaks"));
		Streaks->SetAutoActivate(false);
		// Niagara schedules from its attach parent, before this component's PostPhysics write: run last to read this
		// frame's numbers. The component hangs on the camera, so the spawn box turns with the view.
		Streaks->SetTickBehavior(ENiagaraTickBehavior::ForceTickLast);
		Streaks->SetAsset(StreaksSystem);
		Streaks->SetupAttachment(Camera);
		Streaks->RegisterComponent();
	}

	// The system's preview defaults would spawn before the first tick: hand it a dark frame, then start it.
	ApplyFrame(0.f, nullptr, FVector::ZeroVector);
	if (Streaks)
	{
		Streaks->Activate();
	}
	if (USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>())
	{
		AddTickPrerequisiteComponent(Arm);
	}
}

void USKKBTunnelFxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GiveBackPostProcess();
	Super::EndPlay(EndPlayReason);
}

void USKKBTunnelFxComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	// The camera can be destroyed after BeginPlay; its pointer stays until GC, so validity is the check, not null.
	if (!Ship || !IsValid(Camera))
	{
		// Niagara re-parents the streaks when their camera dies, so they would keep spawning at their last rate: hand
		// them a dark frame first. Amount 0 gives the post-process back through the validity check, never the dead
		// camera, so nothing here dereferences it.
		ApplyFrame(0.f, nullptr, FVector::ZeroVector);
		return;
	}
	// The camera layer belongs to the locally controlled ship, as the speed effects' lines and ribbons do: a ship no
	// player flies spawns no streaks and gives the camera back its own post-process (no AI ships today, but a second
	// ship must not put its layer on this machine's view).
	if (!Ship->IsLocallyControlled())
	{
		ApplyFrame(0.f, nullptr, FVector::ZeroVector);
		return;
	}
	// The expressway the ride holds, not the ship's state: a captured or cooling-down ship may still carry the camera
	// into the tunnel, and a free one has no tunnel at all.
	const ASKKBExpressway* Expressway = Rider ? Rider->GetExpressway() : nullptr;
	float NewAmount = 0.f;
	if (Expressway)
	{
		NewAmount = static_cast<float>(SKKBExpresswayLook::TunnelInsideAmount(
			Expressway->GetShape(), Camera->GetComponentLocation(),
			static_cast<double>(Expressway->TunnelGateFadeM) * 100.0,
			static_cast<double>(Expressway->TunnelWallFadeM) * 100.0,
			static_cast<double>(Expressway->TunnelFunnelFlare)));
	}
	ApplyFrame(NewAmount, Expressway, Ship->GetFlightVelocity());
}

void USKKBTunnelFxComponent::ApplyFrame(float NewAmount, const ASKKBExpressway* Expressway,
	const FVector& ShipVelocityCmS)
{
	Amount = NewAmount;

	if (Streaks)
	{
		Streaks->SetVariableFloat(SKKBTunnelFxParams::SpawnRate,
			Expressway ? Amount * Expressway->TunnelStreaksPerSecond : 0.f);
	}
	if (Streaks && Expressway)
	{
		Streaks->SetVariableLinearColor(SKKBTunnelFxParams::ColorA, Expressway->TunnelColorA);
		Streaks->SetVariableLinearColor(SKKBTunnelFxParams::ColorB, Expressway->TunnelColorB);

		// The way the ship travels along the axis; at a standstill (under 1 m/s along it) the nose decides.
		const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
		const FVector Axis = (Shape.GateBCm - Shape.GateACm).GetSafeNormal();
		if (!Axis.IsNearlyZero())
		{
			const AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner());
			const FVector Nose = Ship ? Ship->GetFlightForward() : FVector::ForwardVector;
			const int32 Sign = SKKBExpresswayMath::RideSign(Axis, ShipVelocityCmS, Nose);
			Streaks->SetVariableVec3(SKKBTunnelFxParams::FlowDirection, Axis * static_cast<double>(Sign));
		}
	}

	// Post-process take-over: save what the camera had on the first frame with Amount > 0 - the camera's own values,
	// never the layer's - and from then on lerp from the saved base (or the engine's default when its flag was off).
	if (IsValid(Camera) && Expressway && Amount > 0.f)
	{
		if (!SavedPostProcess.bSaved)
		{
			SavedPostProcess.bSaved = true;
			SavedPostProcess.bVignetteOverride = Camera->PostProcessSettings.bOverride_VignetteIntensity;
			SavedPostProcess.VignetteIntensity = Camera->PostProcessSettings.VignetteIntensity;
			SavedPostProcess.bFringeOverride = Camera->PostProcessSettings.bOverride_SceneFringeIntensity;
			SavedPostProcess.FringeIntensity = Camera->PostProcessSettings.SceneFringeIntensity;
		}
		const float VignetteBase =
			SavedPostProcess.bVignetteOverride ? SavedPostProcess.VignetteIntensity : EngineDefaultVignette;
		const float FringeBase =
			SavedPostProcess.bFringeOverride ? SavedPostProcess.FringeIntensity : EngineDefaultFringe;
		Camera->PostProcessSettings.bOverride_VignetteIntensity = true;
		Camera->PostProcessSettings.VignetteIntensity = FMath::Lerp(VignetteBase, Expressway->TunnelVignette, Amount);
		Camera->PostProcessSettings.bOverride_SceneFringeIntensity = true;
		Camera->PostProcessSettings.SceneFringeIntensity = FMath::Lerp(FringeBase, Expressway->TunnelFringe, Amount);
	}
	else
	{
		GiveBackPostProcess();
	}
}

void USKKBTunnelFxComponent::GiveBackPostProcess()
{
	if (!SavedPostProcess.bSaved)
	{
		return;
	}
	if (IsValid(Camera))
	{
		Camera->PostProcessSettings.bOverride_VignetteIntensity = SavedPostProcess.bVignetteOverride;
		Camera->PostProcessSettings.VignetteIntensity = SavedPostProcess.VignetteIntensity;
		Camera->PostProcessSettings.bOverride_SceneFringeIntensity = SavedPostProcess.bFringeOverride;
		Camera->PostProcessSettings.SceneFringeIntensity = SavedPostProcess.FringeIntensity;
	}
	SavedPostProcess = FSavedPostProcess();
}

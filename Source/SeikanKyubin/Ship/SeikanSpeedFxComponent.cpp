#include "Ship/SeikanSpeedFxComponent.h"

#include "Camera/CameraComponent.h"
#include "FlightControlMath.h"
#include "FlightCoreMath.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Ship/SeikanShipPawn.h"
#include "Ship/SeikanShipTuning.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** The trail's points a second while it lays trail: the prototype's trail.sampleHz. */
	constexpr float TrailPointsPerSecond = 60.f;

	/** The speed lines' colour at DustWhiteness 0: the prototype's speedDust.ts. */
	const FLinearColor DustBlueWhite(0.78f, 0.88f, 1.f);

	/**
	 * The box the lines start in is as wide and high as the view at this share of DustFarM. The lines fade out toward
	 * DustFarM, so a box as wide as the view out there would put most of them outside the view where they show.
	 */
	constexpr double DustBoxViewShare = 0.6;

	float CmFromM(const float Metres)
	{
		return Metres * static_cast<float>(FlightCoreMath::CmPerMeter);
	}
}

USeikanSpeedFxComponent::USeikanSpeedFxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the camera's arm, which flies in its own post-physics tick (BeginPlay makes that the order).
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> TrailAsset(TEXT("/Game/FX/Speed/NS_ShipTrail.NS_ShipTrail"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> DustAsset(TEXT("/Game/FX/Speed/NS_SpeedDust.NS_SpeedDust"));
	TrailSystem = TrailAsset.Object;
	DustSystem = DustAsset.Object;
}

void USeikanSpeedFxComponent::BeginPlay()
{
	Super::BeginPlay();

	const ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner());
	if (!Ship)
	{
		return;
	}
	Camera = Ship->FindComponentByClass<UCameraComponent>();
	if (!Camera)
	{
		// Without a camera the lines have nowhere to hang and no motion to follow: build nothing.
		return;
	}
	TrailLeft = MakeEffect(TrailSystem, Ship->GetAttachPoint(ESeikanAttachPoint::WingTipLeft), TEXT("SpeedFxTrailLeft"));
	TrailRight = MakeEffect(TrailSystem, Ship->GetAttachPoint(ESeikanAttachPoint::WingTipRight), TEXT("SpeedFxTrailRight"));
	Dust = MakeEffect(DustSystem, Camera, TEXT("SpeedFxDust"));

	// The systems' preview defaults would spawn before the first tick: hand them a dark frame, then start them.
	ApplyFrame(FSeikanSpeedFxFrame(), *Ship->GetShipNumbers(), FSeikanSpeedFx::ViewExtents(Camera->FieldOfView, 0.f));
	for (UNiagaraComponent* Effect : { TrailLeft.Get(), TrailRight.Get(), Dust.Get() })
	{
		if (Effect)
		{
			Effect->Activate();
		}
	}
	if (USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>())
	{
		AddTickPrerequisiteComponent(Arm);
	}
}

void USeikanSpeedFxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner());
	if (!Ship || !Camera)
	{
		return;
	}
	FFlightControlParams Control;
	Ship->GetEffectiveControlParams(Control);

	FSeikanSpeedFxInput In;
	In.CameraCm = Camera->GetComponentLocation();
	In.TipLeftCm = Ship->GetAttachPointTransform(ESeikanAttachPoint::WingTipLeft).GetLocation();
	In.TipRightCm = Ship->GetAttachPointTransform(ESeikanAttachPoint::WingTipRight).GetLocation();
	In.ShipSpeedMs = Ship->GetTelemetry().SpeedMs;
	In.TopSpeedMs = FlightControlMath::SpeedLimit(true, Control);
	In.Dt = DeltaTime;
	In.bActive = Ship->IsLocallyControlled();

	int32 ViewportWidth = 0;
	int32 ViewportHeight = 0;
	if (const APlayerController* Player = Cast<APlayerController>(Ship->GetController()))
	{
		Player->GetViewportSize(ViewportWidth, ViewportHeight);
	}
	const float Aspect = ViewportHeight > 0 ? static_cast<float>(ViewportWidth) / static_cast<float>(ViewportHeight) : 0.f;

	const USeikanShipTuning* Numbers = Ship->GetShipNumbers();
	ApplyFrame(Fx.Step(In, *Numbers), *Numbers, FSeikanSpeedFx::ViewExtents(Camera->FieldOfView, Aspect));
}

void USeikanSpeedFxComponent::ApplyFrame(const FSeikanSpeedFxFrame& Frame, const USeikanShipTuning& Numbers, const FVector2D& ViewExtents)
{
	for (UNiagaraComponent* Trail : { TrailLeft.Get(), TrailRight.Get() })
	{
		if (!Trail)
		{
			continue;
		}
		if (Frame.bTrailJumped)
		{
			// ResetSystem keeps the live instance and its particles, so the old points would link to the new ones
			// across the jump; this destroys the instance and starts a fresh one at the new place.
			Trail->ReinitializeSystem();
		}
		Trail->SetVariableFloat(SeikanSpeedFxParams::SpawnRate, Frame.bTrailEmit ? TrailPointsPerSecond : 0.f);
		Trail->SetVariableFloat(SeikanSpeedFxParams::Lifetime, Frame.TrailLifetimeS);
		Trail->SetVariableLinearColor(SeikanSpeedFxParams::Color, FLinearColor(1.f, 1.f, 1.f, Numbers.TrailAlpha * Frame.TrailStrength));
		Trail->SetVariableFloat(SeikanSpeedFxParams::TrailWidth, CmFromM(Numbers.TrailEndWidthM));
		Trail->SetVariableFloat(SeikanSpeedFxParams::TrailWidthShare, Numbers.TrailStartWidthM / FMath::Max(Numbers.TrailEndWidthM, UE_KINDA_SMALL_NUMBER));
		Trail->SetVariableFloat(SeikanSpeedFxParams::TrailLifeShare, Frame.TrailLifetimeS / FMath::Max(Numbers.TrailLifetimeS, UE_KINDA_SMALL_NUMBER));
	}
	if (Dust)
	{
		const FVector Direction = Frame.FlowMs.GetSafeNormal();
		if (!Direction.IsZero())
		{
			LastFlowDirection = Direction;
		}
		const float NearCm = CmFromM(Numbers.DustNearM);
		const float FarCm = CmFromM(Numbers.DustFarM);
		Dust->SetVariableFloat(SeikanSpeedFxParams::SpawnRate, Frame.DustStrength * Numbers.DustMaxPerSecond);
		Dust->SetVariableFloat(SeikanSpeedFxParams::Lifetime, Numbers.DustLifetimeS);
		FLinearColor DustColor = FMath::Lerp(DustBlueWhite, FLinearColor::White, Numbers.DustWhiteness);
		DustColor.A = Numbers.DustAlpha;
		Dust->SetVariableLinearColor(SeikanSpeedFxParams::Color, DustColor);
		Dust->SetVariableVec2(SeikanSpeedFxParams::DustSpriteSize, FVector2D(CmFromM(Numbers.DustLineWidthM),
			Frame.FlowMs.Size() * Numbers.DustStreakS * FlightCoreMath::CmPerMeter));
		Dust->SetVariableVec3(SeikanSpeedFxParams::DustBoxCenter, FVector((NearCm + FarCm) * 0.5, 0.0, 0.0));
		const double BoxViewCm = FarCm * DustBoxViewShare;
		Dust->SetVariableVec3(SeikanSpeedFxParams::DustBoxSize, FVector(FarCm - NearCm, 2.0 * BoxViewCm * ViewExtents.X, 2.0 * BoxViewCm * ViewExtents.Y));
		Dust->SetVariableVec3(SeikanSpeedFxParams::DustFlowDirection, LastFlowDirection);
		Dust->SetVariableFloat(SeikanSpeedFxParams::DustNear, NearCm);
		Dust->SetVariableFloat(SeikanSpeedFxParams::DustFar, FarCm);
	}
}

UNiagaraComponent* USeikanSpeedFxComponent::MakeEffect(UNiagaraSystem* System, USceneComponent* Parent, const FName Name)
{
	if (!System || !Parent)
	{
		return nullptr;
	}
	UNiagaraComponent* Effect = NewObject<UNiagaraComponent>(GetOwner(), Name);
	Effect->SetAutoActivate(false);
	// Niagara schedules from its attach parent, before this component's PostPhysics write: run last to read this frame's numbers.
	Effect->SetTickBehavior(ENiagaraTickBehavior::ForceTickLast);
	Effect->SetAsset(System);
	Effect->SetupAttachment(Parent);
	Effect->RegisterComponent();
	return Effect;
}

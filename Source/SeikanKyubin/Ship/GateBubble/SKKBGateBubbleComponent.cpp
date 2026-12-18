#include "Ship/GateBubble/SKKBGateBubbleComponent.h"

#include "Components/MaterialBillboardComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Delivery/Presentation/CargoShotRealTime.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Ship/SKKBShipLog.h"
#include "Ship/SKKBShipPawn.h"

namespace SKKBGateBubbleComponentDetail
{
	/** Half size of both quads as a share of the drawn radius: the pop ring reaches 1.28 radii, the skirt fades before 1.36. */
	constexpr double QuadHalfExtentPerRadius = 1.36;
	/** The film draws after the ship's exhaust and the planet's shells; the lens draws after the film, so it bends the film too. */
	constexpr float FilmSortOffset = -300.f;
	constexpr float LensSortOffset = -301.f;
	/** model.ts bubble(): phase: (f - start) * 0.075, radians per 60 fps frame. */
	constexpr double RefractionPhaseRadPerFrame = 0.075;
	/** The hull glow source of the launch rim; the handover accents use their own sources. */
	const FName HullRimSource(TEXT("GateLaunch"));

	/** One billboard element with Mid as its material, sized as a world-space quad with half extents (HalfCm, HalfCm). */
	void SetQuadElement(UMaterialBillboardComponent& Billboard, UMaterialInstanceDynamic* Mid, const float HalfCm)
	{
		FMaterialSpriteElement Element;
		Element.Material = Mid;
		Element.bSizeIsInScreenSpace = false;
		Element.BaseSizeX = HalfCm;
		Element.BaseSizeY = HalfCm;
		Billboard.SetElements({ Element });
	}
}

USKKBGateBubbleComponent::USKKBGateBubbleComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// The quads follow the ship's box, which the flight moves in its own tick; the bubble must not wait for it.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void USKKBGateBubbleComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UWorld* World = GetWorld();
	if (!World || !bPlaying || World->IsPaused())
	{
		return;
	}
	if (!bHeld)
	{
		if (bFreshPlay)
		{
			bFreshPlay = false;
		}
		else
		{
			AgeS += World->DeltaRealTimeSeconds;
		}
		DrawnAgeS = SKKBGateBubble::DrawnAgeS(AgeS, PreviousAgeS, PopStartS);
		PreviousAgeS = DrawnAgeS;
	}
	UpdateDrawing();
	AdvanceRim(*World);
}

void USKKBGateBubbleComponent::Play(const FSKKBGateBubbleLook& InLook, const double InPopStartS)
{
	Look = InLook;
	PopStartS = InPopStartS;
	AgeS = 0.0;
	DrawnAgeS = 0.0;
	PreviousAgeS = 0.0;
	bFreshPlay = true;
	bPlaying = true;
	bHeld = false;
	if (EnsureSparkle())
	{
		Sparkle->Activate(true);
	}
	UpdateDrawing();
}

void USKKBGateBubbleComponent::PlayRim(const float Level)
{
	ClearRim();
	if (Level <= 0.f)
	{
		return;
	}
	RimLevel = Level;
	RimAgeS = 0.0;
	bRimRunning = true;
	bRimFresh = true;
	if (ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner()))
	{
		Ship->SetHullGlow(SKKBGateBubbleComponentDetail::HullRimSource, { SKKBShotRealTime::LaunchRimAt(Level, 0.0), 0.f });
	}
}

void USKKBGateBubbleComponent::ClearRim()
{
	if (!bRimRunning)
	{
		return;
	}
	bRimRunning = false;
	bRimFresh = false;
	if (ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner()))
	{
		Ship->SetHullGlow(SKKBGateBubbleComponentDetail::HullRimSource, {});
	}
}

void USKKBGateBubbleComponent::AdvanceRim(const UWorld& World)
{
	if (!bRimRunning)
	{
		return;
	}
	if (bRimFresh)
	{
		bRimFresh = false;
	}
	else
	{
		RimAgeS += World.DeltaRealTimeSeconds;
	}
	if (RimAgeS >= 0.20)
	{
		ClearRim();
		return;
	}
	if (ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner()))
	{
		Ship->SetHullGlow(SKKBGateBubbleComponentDetail::HullRimSource, { SKKBShotRealTime::LaunchRimAt(RimLevel, RimAgeS), 0.f });
	}
}

void USKKBGateBubbleComponent::Clear()
{
	bPlaying = false;
	bHeld = false;
	bFreshPlay = false;
	AgeS = 0.0;
	DrawnAgeS = 0.0;
	PreviousAgeS = 0.0;
	State = SKKBGateBubble::FState();
	RadiusCm = 0.0;
	Hide();
	ClearRim();
}

void USKKBGateBubbleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Clear();
	Super::EndPlay(EndPlayReason);
}

void USKKBGateBubbleComponent::SetHold(const double HeldAgeS)
{
	bPlaying = true;
	bHeld = true;
	bFreshPlay = false;
	AgeS = HeldAgeS;
	DrawnAgeS = HeldAgeS;
	PreviousAgeS = HeldAgeS;
	UpdateDrawing();
}

void USKKBGateBubbleComponent::ClearHold()
{
	Clear();
}

bool USKKBGateBubbleComponent::EnsureBounds(USceneComponent& VisualRoot)
{
	if (Bounds)
	{
		return true;
	}
	Bounds = NewObject<USphereComponent>(GetOwner(), TEXT("GateBubbleBounds"));
	Bounds->SetupAttachment(&VisualRoot);
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetGenerateOverlapEvents(false);
	Bounds->SetCanEverAffectNavigation(false);
	Bounds->SetVisibility(false, false);
	Bounds->SetHiddenInGame(true);
	Bounds->RegisterComponent();
	Bounds->SetRelativeLocation(FVector::ZeroVector);
	Bounds->UpdateBounds();
	return true;
}

bool USKKBGateBubbleComponent::EnsureSparkle()
{
	if (Sparkle)
	{
		return true;
	}
	if (Look.SparkleEffect == nullptr)
	{
		return false;
	}
	AActor* Owner = GetOwner();
	UObject* Outer = Owner ? static_cast<UObject*>(Owner) : static_cast<UObject*>(GetTransientPackage());
	Sparkle = NewObject<UNiagaraComponent>(Outer, TEXT("GateBubbleSparkle"));
	Sparkle->SetAutoActivate(false);
	Sparkle->SetAutoDestroy(false);
	Sparkle->SetForceSolo(true);
	Sparkle->SetAsset(Look.SparkleEffect);
	if (Owner && Owner->GetRootComponent())
	{
		Sparkle->SetupAttachment(Owner->GetRootComponent());
	}
	Sparkle->SetUsingAbsoluteLocation(true);
	Sparkle->SetUsingAbsoluteRotation(true);
	Sparkle->SetUsingAbsoluteScale(true);
	Sparkle->RegisterComponent();
	return true;
}

bool USKKBGateBubbleComponent::EnsureFilm()
{
	if (Film)
	{
		return true;
	}
	if (Look.Material == nullptr || !Bounds)
	{
		return false;
	}
	Film = NewObject<UMaterialBillboardComponent>(GetOwner(), TEXT("GateBubbleFilm"));
	Film->SetupAttachment(Bounds);
	Film->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Film->SetGenerateOverlapEvents(false);
	Film->SetCastShadow(false);
	Film->bReceivesDecals = false;
	Film->bUseAttachParentBound = true;
	Film->TranslucencySortPriority = 0;
	Film->SetTranslucencySortDistanceOffset(SKKBGateBubbleComponentDetail::FilmSortOffset);
	Film->RegisterComponent();
	FilmMid = UMaterialInstanceDynamic::Create(Look.Material, this);
	Film->SetVisibility(false, false);
	AppliedFilmHalfCm = -1.f;
	return true;
}

bool USKKBGateBubbleComponent::EnsureLens()
{
	if (Lens)
	{
		return true;
	}
	if (Look.LensMaterial == nullptr || !Bounds)
	{
		return false;
	}
	Lens = NewObject<UMaterialBillboardComponent>(GetOwner(), TEXT("GateBubbleLens"));
	Lens->SetupAttachment(Bounds);
	Lens->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Lens->SetGenerateOverlapEvents(false);
	Lens->SetCastShadow(false);
	Lens->bReceivesDecals = false;
	Lens->bUseAttachParentBound = true;
	Lens->TranslucencySortPriority = 0;
	Lens->SetTranslucencySortDistanceOffset(SKKBGateBubbleComponentDetail::LensSortOffset);
	Lens->RegisterComponent();
	LensMid = UMaterialInstanceDynamic::Create(Look.LensMaterial, this);
	Lens->SetVisibility(false, false);
	AppliedLensHalfCm = -1.f;
	return true;
}

void USKKBGateBubbleComponent::UpdateDrawing()
{
	State = SKKBGateBubble::StateAt(DrawnAgeS, PopStartS, Look.BubbleGrowScale);
	RadiusCm = 0.0;
	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	UWorld* World = GetWorld();
	USceneComponent* VisualRoot = Ship ? Ship->GetVisualRoot() : nullptr;
	const FBox Box = Ship ? Ship->GetModelBox() : FBox(ForceInit);
	if (!World || !VisualRoot || !State.bActive || Box.GetSize().GetMax() <= 0.0)
	{
		Hide();
		return;
	}

	// The bubble trails the ship by one real 60 fps frame, so it settles behind the travel instead of snapping to it.
	const AWorldSettings* Settings = World->GetWorldSettings();
	const double Dilation = Settings ? static_cast<double>(Settings->GetEffectiveTimeDilation()) : 1.0;
	const FVector Centre = VisualRoot->GetComponentTransform().TransformPosition(Box.GetCenter())
		- Ship->GetFlightVelocity() * (Dilation / SKKBGateBubble::PrototypeFramesPerSecond);
	const double FullRadiusCm = 0.5 * Look.BubbleDiameter * Box.GetSize().GetMax();
	RadiusCm = FullRadiusCm * State.RadiusShare;
	const float HalfCm = static_cast<float>(RadiusCm * SKKBGateBubbleComponentDetail::QuadHalfExtentPerRadius);

	if (!EnsureBounds(*VisualRoot))
	{
		Hide();
		return;
	}
	Bounds->SetWorldLocation(Centre);
	if (Bounds->GetScaledSphereRadius() < static_cast<float>(RadiusCm * SKKBGateBubbleComponentDetail::QuadHalfExtentPerRadius * 1.5))
	{
		Bounds->SetSphereRadius(static_cast<float>(RadiusCm * SKKBGateBubbleComponentDetail::QuadHalfExtentPerRadius * 1.5), false);
	}

	if (Look.Material != nullptr && EnsureFilm())
	{
		if (!FMath::IsNearlyEqual(HalfCm, AppliedFilmHalfCm, 0.01f))
		{
			AppliedFilmHalfCm = HalfCm;
			SKKBGateBubbleComponentDetail::SetQuadElement(*Film, FilmMid, HalfCm);
		}
		FilmMid->SetScalarParameterValue(SKKBGateBubbleParams::Form, static_cast<float>(State.Form));
		FilmMid->SetScalarParameterValue(SKKBGateBubbleParams::Erosion, static_cast<float>(State.Erosion));
		FilmMid->SetScalarParameterValue(SKKBGateBubbleParams::BuildGain, static_cast<float>(State.BuildGain));
		FilmMid->SetScalarParameterValue(SKKBGateBubbleParams::FilmGain, static_cast<float>(State.FilmGain));
		FilmMid->SetScalarParameterValue(SKKBGateBubbleParams::Shell, static_cast<float>(State.Shell));
		FilmMid->SetScalarParameterValue(SKKBGateBubbleParams::RingRadius, static_cast<float>(State.RingRadius));
		FilmMid->SetScalarParameterValue(SKKBGateBubbleParams::RingLevel, static_cast<float>(State.RingLevel));
		FilmMid->SetScalarParameterValue(SKKBGateBubbleParams::Drift, static_cast<float>(State.DriftRad));
		FilmMid->SetScalarParameterValue(SKKBGateBubbleParams::Hue, static_cast<float>(State.Hue));
		FilmMid->SetScalarParameterValue(SKKBGateBubbleParams::Intensity, Look.BubbleIntensity);
		Film->SetVisibility(true, false);
	}
	else if (Film)
	{
		Film->SetVisibility(false, false);
	}

	if (Look.LensMaterial != nullptr && EnsureLens())
	{
		if (!FMath::IsNearlyEqual(HalfCm, AppliedLensHalfCm, 0.01f))
		{
			AppliedLensHalfCm = HalfCm;
			SKKBGateBubbleComponentDetail::SetQuadElement(*Lens, LensMid, HalfCm);
		}
		const SKKBGateBubble::FTimes Times = SKKBGateBubble::TimesFor(PopStartS);
		const double Phase = (DrawnAgeS - Times.FormStartS) * SKKBGateBubble::PrototypeFramesPerSecond
			* SKKBGateBubbleComponentDetail::RefractionPhaseRadPerFrame;
		LensMid->SetScalarParameterValue(SKKBGateBubbleParams::Shell, static_cast<float>(State.Shell));
		LensMid->SetScalarParameterValue(SKKBGateBubbleParams::Erosion, static_cast<float>(State.Erosion));
		LensMid->SetScalarParameterValue(SKKBGateBubbleParams::Phase, static_cast<float>(Phase));
		LensMid->SetScalarParameterValue(SKKBGateBubbleParams::Strength, Look.LensStrength);
		Lens->SetVisibility(true, false);
	}
	else if (Lens)
	{
		Lens->SetVisibility(false, false);
	}

	if (EnsureSparkle())
	{
		const SKKBShotRealTime::FPlayerView View = SKKBShotRealTime::PlayerView(*World);
		Sparkle->SetWorldLocationAndRotation(Centre, View.bValid ? View.Rotation : FQuat::Identity);
		Sparkle->SetVariableFloat(SKKBGateBubbleParams::SparkleAgeS, static_cast<float>(DrawnAgeS));
		Sparkle->SetVariableFloat(SKKBGateBubbleParams::SparkleRadiusCm, static_cast<float>(RadiusCm));
		Sparkle->SetVariableFloat(SKKBGateBubbleParams::SparklePopStartS, static_cast<float>(PopStartS));
		if (!Sparkle->IsActive())
		{
			Sparkle->Activate(false);
		}
	}
}

void USKKBGateBubbleComponent::Hide()
{
	if (Film)
	{
		Film->SetVisibility(false, false);
	}
	if (Lens)
	{
		Lens->SetVisibility(false, false);
	}
	if (Sparkle)
	{
		Sparkle->Deactivate();
	}
}

#if !UE_BUILD_SHIPPING
namespace SKKBGateBubbleConsoleDetail
{
	const TCHAR* MotionAssetPath = TEXT("/Game/Delivery/DA_CargoShotMotion.DA_CargoShotMotion");
	/** The pop start the hold command uses when no shot has played a bubble yet: the prototype's 1 s. */
	constexpr double HoldPopStartS = 1.0;

	void Hold(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		const bool bOff = Args.Num() == 1 && Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase);
		const bool bAge = Args.Num() == 1 && !bOff;
		if (!bOff && !bAge)
		{
			UE_LOG(LogSKKBShip, Warning, TEXT("usage: skkb.GateBubble.Hold <ageSeconds> | off"));
			return;
		}
		const double AgeS = bAge ? FMath::Max(0.0, FCString::Atod(*Args[0])) : 0.0;
		const UCargoShotMotion* Motion = nullptr;
		for (TActorIterator<ASKKBShipPawn> It(World); It; ++It)
		{
			USKKBGateBubbleComponent* Bubble = It->GateBubble;
			if (!Bubble)
			{
				continue;
			}
			if (bOff)
			{
				Bubble->ClearHold();
				continue;
			}
			if (!Bubble->IsPlaying())
			{
				if (!Motion)
				{
					Motion = LoadObject<UCargoShotMotion>(nullptr, MotionAssetPath);
				}
				if (!Motion)
				{
					UE_LOG(LogSKKBShip, Warning, TEXT("%s is not loaded: the gate bubble hold has no look"), MotionAssetPath);
					return;
				}
				Bubble->Play(Motion->Bubble, HoldPopStartS);
			}
			Bubble->SetHold(AgeS);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs ConsoleHold(TEXT("skkb.GateBubble.Hold"),
		TEXT("Freezes the gate bubble at an age for captures: <ageSeconds> | off."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Hold));
}
#endif // !UE_BUILD_SHIPPING

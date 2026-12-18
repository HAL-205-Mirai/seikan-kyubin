#include "Misc/AutomationTest.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Progression/SKKBRewardFx.h"
#include "Ship/GateBubble/SKKBGateBubbleComponent.h"
#include "Ship/GateBubble/SKKBGateBubbleLook.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"
#include "Tests/SKKBNiagaraTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBGateBubbleComponentSpecDetail
{
	constexpr double FrameS = 1.0 / 60.0;

	const TCHAR* FilmAsset = TEXT("/Game/FX/GateShot/M_SKKBGateBubble.M_SKKBGateBubble");
	const TCHAR* LensAsset = TEXT("/Game/FX/GateShot/M_SKKBGateBubbleLens.M_SKKBGateBubbleLens");
	const TCHAR* SparkleAsset = TEXT("/Game/FX/GateShot/NS_GateBubbleSparkle.NS_GateBubbleSparkle");
	const TCHAR* MotionAsset = TEXT("/Game/Delivery/DA_CargoShotMotion.DA_CargoShotMotion");

	UMaterialInstanceDynamic* MidOf(const UMaterialBillboardComponent* Billboard)
	{
		return Billboard ? Cast<UMaterialInstanceDynamic>(Billboard->GetMaterial(0)) : nullptr;
	}

	float ScalarOf(const UMaterialBillboardComponent* Billboard, const FName Name)
	{
		UMaterialInstanceDynamic* Mid = MidOf(Billboard);
		return Mid ? Mid->K2_GetScalarParameterValue(Name) : -1.f;
	}
}

BEGIN_DEFINE_SPEC(FSKKBGateBubbleComponentSpec, "SKKB.Ship.GateBubble.Component",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	USKKBGateBubbleComponent* Bubble = nullptr;

	FSKKBGateBubbleLook LoadLook() const
	{
		using namespace SKKBGateBubbleComponentSpecDetail;
		FSKKBGateBubbleLook Look;
		Look.Material = LoadObject<UMaterialInterface>(nullptr, FilmAsset);
		Look.LensMaterial = LoadObject<UMaterialInterface>(nullptr, LensAsset);
		return Look;
	}

	/** One tick at RealDeltaS of real time; the frame Play was called in is still the frame the first tick sees. */
	void TickFrame(const double RealDeltaS = SKKBGateBubbleComponentSpecDetail::FrameS)
	{
		World->DeltaRealTimeSeconds = RealDeltaS;
		Bubble->TickComponent(static_cast<float>(RealDeltaS), LEVELTICK_All, nullptr);
	}

	/** Ticks whole real frames until the drawn age reaches AgeS, at most 400 frames. */
	void TickToAge(const double AgeS, const double RealDeltaS = SKKBGateBubbleComponentSpecDetail::FrameS)
	{
		for (int32 Frame = 0; Frame < 400 && Bubble->GetAgeS() < AgeS - 1e-9; ++Frame)
		{
			TickFrame(RealDeltaS);
		}
	}

	bool FilmVisible() const
	{
		const UMaterialBillboardComponent* Film = Bubble->GetFilm();
		return Film && Film->IsVisible();
	}

	bool LensVisible() const
	{
		const UMaterialBillboardComponent* Lens = Bubble->GetLens();
		return Lens && Lens->IsVisible();
	}

	/** The hull rim by the hull part's custom primitive data; 0 where there is none. */
	float HullRim() const
	{
		const UStaticMeshComponent* Part = Ship ? Ship->GetPartComponent(ESKKBShipPart::Hull) : nullptr;
		if (!Part)
		{
			return -1.f;
		}
		const TArray<float>& Data = Part->GetCustomPrimitiveData().Data;
		return Data.IsValidIndex(SKKBRewardFx::HullRimDataIndex) ? Data[SKKBRewardFx::HullRimDataIndex] : 0.f;
	}

END_DEFINE_SPEC(FSKKBGateBubbleComponentSpec)

void FSKKBGateBubbleComponentSpec::Define()
{
	using namespace SKKBGateBubbleComponentSpecDetail;

	Describe("The drawn age", [this]()
	{
		It("keeps the real age away from the pop start", [this]()
		{
			TestEqual(TEXT("before the pop start"), SKKBGateBubble::DrawnAgeS(0.5, 0.48, 1.0), 0.5, 1e-9);
			TestEqual(TEXT("after the pop start"), SKKBGateBubble::DrawnAgeS(1.2, 1.18, 1.0), 1.2, 1e-9);
		});

		It("draws the pop start on the frame that crosses it, then the real age again", [this]()
		{
			TestEqual(TEXT("the crossing frame"), SKKBGateBubble::DrawnAgeS(1.02, 0.98, 1.0), 1.0, 1e-9);
			TestEqual(TEXT("the next frame"), SKKBGateBubble::DrawnAgeS(1.06, 1.0, 1.0), 1.06, 1e-9);
		});
	});

	Describe("On the ship", [this]()
	{
		BeforeEach([this]()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!TestNotNull(TEXT("test world"), World))
			{
				return;
			}
			World->InitializeActorsForPlay(FURL());
			UClass* ShipClass = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
			if (!TestNotNull(TEXT("BP_SKKBShip"), ShipClass))
			{
				return;
			}
			Ship = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
			if (TestNotNull(TEXT("a BP_SKKBShip instance"), Ship))
			{
				USKKBShipTuning* Tuning = NewObject<USKKBShipTuning>();
				Tuning->ModelRadiusM = 2.6f;
				SetShipTuning(Ship, Tuning);
				Ship->DispatchBeginPlay();
				Bubble = Ship->GateBubble;
				TestNotNull(TEXT("the gate bubble component"), Bubble);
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
			Bubble = nullptr;
		});

		It("ticks in the post update work group and stays inactive until played", [this]()
		{
			if (!Bubble)
			{
				return;
			}
			TestEqual(TEXT("tick group"), static_cast<int32>(Bubble->PrimaryComponentTick.TickGroup), static_cast<int32>(TG_PostUpdateWork));
			TestFalse(TEXT("not playing"), Bubble->IsPlaying());
			TestFalse(TEXT("inactive"), Bubble->GetState().bActive);
			TestNull(TEXT("no film"), Bubble->GetFilm());
			TestNull(TEXT("no lens"), Bubble->GetLens());
			TickFrame();
			TestFalse(TEXT("still inactive after a tick"), Bubble->GetState().bActive);
			TestNull(TEXT("still no film"), Bubble->GetFilm());
		});

		It("shows the film and the lens only while the bubble is active", [this]()
		{
			if (!Bubble)
			{
				return;
			}
			Bubble->Play(LoadLook(), 1.0);
			TestTrue(TEXT("playing"), Bubble->IsPlaying());
			TestEqual(TEXT("the play frame does not advance the age"), Bubble->GetAgeS(), 0.0, 1e-9);
			TestFalse(TEXT("inactive at the crossing"), Bubble->GetState().bActive);
			TestFalse(TEXT("no film before the form start"), FilmVisible());
			TestFalse(TEXT("no lens before the form start"), LensVisible());

			TickToAge(0.08);
			TestFalse(TEXT("inactive just before the form start"), Bubble->GetState().bActive);
			TestNull(TEXT("the film is made only when first drawn"), Bubble->GetFilm());
			TestNull(TEXT("the lens is made only when first drawn"), Bubble->GetLens());

			TickToAge(0.12);
			TestTrue(TEXT("active after the form start"), Bubble->GetState().bActive);
			TestTrue(TEXT("the film shows"), FilmVisible());
			TestTrue(TEXT("the lens shows"), LensVisible());

			const SKKBGateBubble::FTimes Times = SKKBGateBubble::TimesFor(1.0);
			TickToAge(Times.FormStartS + 0.05 + 1.0 / 60.0);
			TestTrue(TEXT("still active during the form"), Bubble->GetState().bActive);
			TickToAge(Times.EndS + 0.01);
			TestFalse(TEXT("inactive at the end"), Bubble->GetState().bActive);
			TestFalse(TEXT("the film hides at the end"), FilmVisible());
			TestFalse(TEXT("the lens hides at the end"), LensVisible());
		});

		It("writes the state to the film and the lens", [this]()
		{
			if (!Bubble)
			{
				return;
			}
			FSKKBGateBubbleLook Look = LoadLook();
			Look.BubbleIntensity = 0.8f;
			Look.LensStrength = 0.02f;
			Look.BubbleGrowScale = 1.6f;
			Bubble->Play(Look, 1.0);
			TickToAge(0.6);
			const SKKBGateBubble::FState& State = Bubble->GetState();
			if (!TestTrue(TEXT("active"), State.bActive) || !TestNotNull(TEXT("film material"), Bubble->GetFilm())
				|| !TestNotNull(TEXT("lens material"), Bubble->GetLens()))
			{
				return;
			}
			TestEqual(TEXT("Form"), ScalarOf(Bubble->GetFilm(), SKKBGateBubbleParams::Form), static_cast<float>(State.Form), 1e-4f);
			TestEqual(TEXT("Erosion"), ScalarOf(Bubble->GetFilm(), SKKBGateBubbleParams::Erosion), static_cast<float>(State.Erosion), 1e-4f);
			TestEqual(TEXT("BuildGain"), ScalarOf(Bubble->GetFilm(), SKKBGateBubbleParams::BuildGain), static_cast<float>(State.BuildGain), 1e-4f);
			TestEqual(TEXT("FilmGain"), ScalarOf(Bubble->GetFilm(), SKKBGateBubbleParams::FilmGain), static_cast<float>(State.FilmGain), 1e-4f);
			TestEqual(TEXT("Shell"), ScalarOf(Bubble->GetFilm(), SKKBGateBubbleParams::Shell), static_cast<float>(State.Shell), 1e-4f);
			TestEqual(TEXT("RingRadius"), ScalarOf(Bubble->GetFilm(), SKKBGateBubbleParams::RingRadius), static_cast<float>(State.RingRadius), 1e-4f);
			TestEqual(TEXT("RingLevel"), ScalarOf(Bubble->GetFilm(), SKKBGateBubbleParams::RingLevel), static_cast<float>(State.RingLevel), 1e-4f);
			TestEqual(TEXT("Drift"), ScalarOf(Bubble->GetFilm(), SKKBGateBubbleParams::Drift), static_cast<float>(State.DriftRad), 1e-4f);
			TestEqual(TEXT("Hue"), ScalarOf(Bubble->GetFilm(), SKKBGateBubbleParams::Hue), static_cast<float>(State.Hue), 1e-4f);
			TestEqual(TEXT("Intensity"), ScalarOf(Bubble->GetFilm(), SKKBGateBubbleParams::Intensity), 0.8f, 1e-5f);

			const double FormStartS = SKKBGateBubble::TimesFor(1.0).FormStartS;
			const float Phase = static_cast<float>((Bubble->GetAgeS() - FormStartS) * SKKBGateBubble::PrototypeFramesPerSecond * 0.075);
			TestEqual(TEXT("lens Shell"), ScalarOf(Bubble->GetLens(), SKKBGateBubbleParams::Shell), static_cast<float>(State.Shell), 1e-4f);
			TestEqual(TEXT("lens Erosion"), ScalarOf(Bubble->GetLens(), SKKBGateBubbleParams::Erosion), static_cast<float>(State.Erosion), 1e-4f);
			TestEqual(TEXT("lens Phase"), ScalarOf(Bubble->GetLens(), SKKBGateBubbleParams::Phase), Phase, 1e-3f);
			TestEqual(TEXT("lens Strength"), ScalarOf(Bubble->GetLens(), SKKBGateBubbleParams::Strength), 0.02f, 1e-6f);
		});

		It("advances the age in real seconds under a world dilation of 0.15", [this]()
		{
			if (!Bubble)
			{
				return;
			}
			World->GetWorldSettings()->SetTimeDilation(0.15f);
			World->DeltaTimeSeconds = 0.15 * FrameS;
			Bubble->Play(LoadLook(), 1.0);
			for (int32 Frame = 0; Frame < 11; ++Frame)
			{
				TickFrame(FrameS);
			}
			TestEqual(TEXT("10 real frames"), Bubble->GetAgeS(), 10.0 * FrameS, 1e-6);
			const SKKBGateBubble::FState Expected = SKKBGateBubble::StateAt(Bubble->GetAgeS(), 1.0, 1.4);
			TestEqual(TEXT("the state is taken at the real age"), Bubble->GetState().Form, Expected.Form, 1e-6);
			World->GetWorldSettings()->SetTimeDilation(1.f);
		});

		It("holds the age while the game is paused and goes on after it resumes", [this]()
		{
			if (!Bubble)
			{
				return;
			}
			Bubble->Play(LoadLook(), 1.0);
			TickToAge(0.3);
			const double HeldAgeS = Bubble->GetAgeS();
			AWorldSettings* Settings = World->GetWorldSettings();
			APlayerState* Pauser = World->SpawnActor<APlayerState>();
			if (!TestNotNull(TEXT("world settings"), Settings) || !TestNotNull(TEXT("a player state to pause"), Pauser))
			{
				return;
			}
			Settings->SetPauserPlayerState(Pauser);
			if (!TestTrue(TEXT("the world is paused"), World->IsPaused()))
			{
				return;
			}
			TickFrame();
			TickFrame();
			TestEqual(TEXT("the age stands still"), Bubble->GetAgeS(), HeldAgeS, 1e-9);
			TestTrue(TEXT("the bubble stays as it is"), FilmVisible());
			Settings->SetPauserPlayerState(nullptr);
			TickFrame();
			TestEqual(TEXT("the age goes on after the pause"), Bubble->GetAgeS(), HeldAgeS + FrameS, 1e-6);
		});

		It("draws the flare frame once when a step crosses the pop start", [this]()
		{
			if (!Bubble)
			{
				return;
			}
			Bubble->Play(LoadLook(), 0.5);
			int32 FlareFrames = 0;
			float FlareBuildGain = 0.f;
			for (int32 Frame = 0; Frame < 6; ++Frame)
			{
				TickFrame(0.12);
				if (FMath::IsNearlyEqual(Bubble->GetAgeS(), 0.5, 1e-9))
				{
					++FlareFrames;
					FlareBuildGain = ScalarOf(Bubble->GetFilm(), SKKBGateBubbleParams::BuildGain);
				}
			}
			TestEqual(TEXT("one flare frame at the pop start"), FlareFrames, 1);
			TestEqual(TEXT("the flare gain"), FlareBuildGain, 1.3f, 1e-4f);
			TickFrame(0.12);
			TestTrue(TEXT("past the pop end the bubble is drawn no more"), Bubble->GetAgeS() > 0.6);
			TestFalse(TEXT("the film is hidden"), FilmVisible());
		});

		It("restarts at age 0 on a second Play", [this]()
		{
			if (!Bubble)
			{
				return;
			}
			Bubble->Play(LoadLook(), 1.0);
			TickToAge(0.4);
			TestTrue(TEXT("active before the restart"), Bubble->GetState().bActive);
			Bubble->Play(LoadLook(), 0.5);
			TestEqual(TEXT("age back to 0"), Bubble->GetAgeS(), 0.0, 1e-9);
			TestFalse(TEXT("inactive again"), Bubble->GetState().bActive);
			TestFalse(TEXT("hidden again"), FilmVisible());
		});

		It("clears on a relocation", [this]()
		{
			if (!Bubble)
			{
				return;
			}
			Bubble->Play(LoadLook(), 1.0);
			TickToAge(0.3);
			TestTrue(TEXT("active before the relocation"), Bubble->GetState().bActive);
			Ship->ResetTo(FTransform(FVector(500.0, 0.0, 0.0)));
			TestFalse(TEXT("not playing"), Bubble->IsPlaying());
			TestFalse(TEXT("inactive"), Bubble->GetState().bActive);
			TestFalse(TEXT("the film is hidden"), FilmVisible());
			TestFalse(TEXT("the lens is hidden"), LensVisible());
		});

		It("hides only the layer whose material is null", [this]()
		{
			if (!Bubble)
			{
				return;
			}
			FSKKBGateBubbleLook NoFilm = LoadLook();
			NoFilm.Material = nullptr;
			Bubble->Play(NoFilm, 1.0);
			TickToAge(0.2);
			TestNull(TEXT("no film quad"), Bubble->GetFilm());
			TestTrue(TEXT("the lens shows"), LensVisible());

			FSKKBGateBubbleLook NoLens = LoadLook();
			NoLens.LensMaterial = nullptr;
			Bubble->Play(NoLens, 1.0);
			TickToAge(0.2);
			TestTrue(TEXT("the film shows"), FilmVisible());
			TestFalse(TEXT("no lens"), LensVisible());
		});

		It("sizes and places the quads from the model box and the drawn radius", [this]()
		{
			if (!Bubble)
			{
				return;
			}
			Bubble->Play(LoadLook(), 1.0);
			TickToAge(0.2);
			const FBox Box = Ship->GetModelBox();
			if (!TestTrue(TEXT("the ship has a model box"), Box.IsValid != 0) || !TestNotNull(TEXT("film"), Bubble->GetFilm())
				|| !TestNotNull(TEXT("lens"), Bubble->GetLens()))
			{
				return;
			}
			const double FullRadiusCm = 0.5 * 1.25 * Box.GetSize().GetMax();
			const double ExpectedRadiusCm = FullRadiusCm * Bubble->GetState().RadiusShare;
			TestEqual(TEXT("the drawn radius"), Bubble->GetRadiusCm(), ExpectedRadiusCm, 1e-2);
			const float HalfCm = static_cast<float>(ExpectedRadiusCm * 1.36);
			const TArray<FMaterialSpriteElement>& FilmElements = Bubble->GetFilm()->Elements;
			const TArray<FMaterialSpriteElement>& LensElements = Bubble->GetLens()->Elements;
			if (TestEqual(TEXT("one film element"), FilmElements.Num(), 1) && TestEqual(TEXT("one lens element"), LensElements.Num(), 1))
			{
				TestEqual(TEXT("film half width"), FilmElements[0].BaseSizeX, HalfCm, 0.02f);
				TestEqual(TEXT("film half height"), FilmElements[0].BaseSizeY, HalfCm, 0.02f);
				TestEqual(TEXT("lens half width"), LensElements[0].BaseSizeX, HalfCm, 0.02f);
				TestFalse(TEXT("film is a world quad"), FilmElements[0].bSizeIsInScreenSpace);
			}
			const FVector ExpectedCentre = Ship->GetVisualRoot()->GetComponentTransform().TransformPosition(Box.GetCenter());
			TestTrue(TEXT("the film sits at the box centre"), Bubble->GetFilm()->GetComponentLocation().Equals(ExpectedCentre, 1.0));
			TestTrue(TEXT("the lens sits at the box centre"), Bubble->GetLens()->GetComponentLocation().Equals(ExpectedCentre, 1.0));
		});

		It("does not move the centre with the visual root's roll", [this]()
		{
			if (!Bubble)
			{
				return;
			}
			Bubble->Play(LoadLook(), 1.0);
			TickToAge(0.2);
			if (!TestNotNull(TEXT("film"), Bubble->GetFilm()))
			{
				return;
			}
			const FVector Before = Bubble->GetFilm()->GetComponentLocation();
			Ship->GetVisualRoot()->SetRelativeRotation(FRotator(0.0, 0.0, 35.0));
			TickFrame();
			TestTrue(TEXT("the centre is the same under roll"), Bubble->GetFilm()->GetComponentLocation().Equals(Before, 1.0));
		});

		It("names both materials and the look numbers in DA_CargoShotMotion", [this]()
		{
			const UCargoShotMotion* Motion = LoadObject<UCargoShotMotion>(nullptr, MotionAsset);
			if (!TestNotNull(TEXT("DA_CargoShotMotion"), Motion))
			{
				return;
			}
			TestNotNull(TEXT("the film material"), Motion->Bubble.Material.Get());
			TestNotNull(TEXT("the lens material"), Motion->Bubble.LensMaterial.Get());
			if (Motion->Bubble.Material)
			{
				TestEqual(TEXT("the film material name"), Motion->Bubble.Material->GetName(), FString(TEXT("M_SKKBGateBubble")));
			}
			if (Motion->Bubble.LensMaterial)
			{
				TestEqual(TEXT("the lens material name"), Motion->Bubble.LensMaterial->GetName(), FString(TEXT("M_SKKBGateBubbleLens")));
			}
			TestEqual(TEXT("BubbleDiameter"), Motion->Bubble.BubbleDiameter, 1.25f, 1e-6f);
			TestEqual(TEXT("BubbleGrowScale"), Motion->Bubble.BubbleGrowScale, 1.4f, 1e-6f);
			TestEqual(TEXT("BubbleIntensity"), Motion->Bubble.BubbleIntensity, 3.5f, 1e-6f);
			TestEqual(TEXT("LensStrength"), Motion->Bubble.LensStrength, 0.015f, 1e-6f);
		});

		Describe("The sparkles", [this]()
		{
			It("defaults to no sparkle effect", [this]()
			{
				TestNull(TEXT("the default SparkleEffect"), FSKKBGateBubbleLook().SparkleEffect.Get());
			});

			It("draws the sparkle system at the bubble centre from the drawn age and radius, and follows the camera", [this]()
			{
				if (!Bubble)
				{
					return;
				}
				UNiagaraSystem* Sparkles = LoadObject<UNiagaraSystem>(nullptr, SparkleAsset);
				if (!TestNotNull(TEXT("NS_GateBubbleSparkle"), Sparkles))
				{
					return;
				}
				FSKKBGateBubbleLook Look = LoadLook();
				Look.SparkleEffect = Sparkles;
				Bubble->Play(Look, 1.0);
				UNiagaraComponent* Sparkle = Bubble->GetSparkle();
				if (!TestNotNull(TEXT("the sparkle component is made by Play"), Sparkle))
				{
					return;
				}
				TickToAge(0.3);
				TestEqual(TEXT("User.AgeS"), SKKBNiagaraTest::FloatParam(Sparkle, SKKBGateBubbleParams::SparkleAgeS),
					static_cast<float>(Bubble->GetAgeS()), 1e-4f);
				TestEqual(TEXT("User.RadiusCm"), SKKBNiagaraTest::FloatParam(Sparkle, SKKBGateBubbleParams::SparkleRadiusCm),
					static_cast<float>(Bubble->GetRadiusCm()), 1e-2f);
				TestEqual(TEXT("User.PopStartS"), SKKBNiagaraTest::FloatParam(Sparkle, SKKBGateBubbleParams::SparklePopStartS), 1.f, 1e-5f);
				if (const UMaterialBillboardComponent* Film = Bubble->GetFilm())
				{
					TestTrue(TEXT("at the bubble centre"), Sparkle->GetComponentLocation().Equals(Film->GetComponentLocation(), 1.0));
				}
				// The script's world has no player camera, so the sparkle faces identity.
				TestTrue(TEXT("identity rotation without a camera"), Sparkle->GetComponentQuat().Equals(FQuat::Identity, 1e-5));

				APlayerController* Controller = World->SpawnActor<APlayerController>(APlayerController::StaticClass(), FTransform::Identity);
				if (TestNotNull(TEXT("player controller"), Controller))
				{
					World->AddController(Controller);
					Controller->SpawnPlayerCameraManager();
					APlayerCameraManager* Camera = Controller->PlayerCameraManager;
					if (TestNotNull(TEXT("player camera manager"), Camera))
					{
						FMinimalViewInfo Pov;
						Pov.Location = FVector(0.0, -2000.0, 300.0);
						Pov.Rotation = FRotator(10.0, 25.0, 0.0);
						Pov.FOV = 90.f;
						Camera->SetCameraCachePOV(Pov);
						TickFrame();
						TestTrue(TEXT("faces the camera"), Sparkle->GetComponentQuat().Equals(Pov.Rotation.Quaternion(), 1e-4));
						World->RemoveController(Controller);
					}
				}
			});

			It("freezes the written age and radius on a hold and stops the sparkles on Clear", [this]()
			{
				if (!Bubble)
				{
					return;
				}
				UNiagaraSystem* Sparkles = LoadObject<UNiagaraSystem>(nullptr, SparkleAsset);
				if (!TestNotNull(TEXT("NS_GateBubbleSparkle"), Sparkles))
				{
					return;
				}
				FSKKBGateBubbleLook Look = LoadLook();
				Look.SparkleEffect = Sparkles;
				Bubble->Play(Look, 1.0);
				UNiagaraComponent* Sparkle = Bubble->GetSparkle();
				if (!TestNotNull(TEXT("the sparkle component"), Sparkle))
				{
					return;
				}
				TickToAge(0.3);
				Bubble->SetHold(0.6);
				const float HeldRadius = static_cast<float>(Bubble->GetRadiusCm());
				TickFrame();
				TestEqual(TEXT("held AgeS"), SKKBNiagaraTest::FloatParam(Sparkle, SKKBGateBubbleParams::SparkleAgeS), 0.6f, 1e-5f);
				TestEqual(TEXT("held RadiusCm"), SKKBNiagaraTest::FloatParam(Sparkle, SKKBGateBubbleParams::SparkleRadiusCm), HeldRadius, 1e-2f);
				Bubble->Clear();
				TestFalse(TEXT("inactive after Clear"), Sparkle->IsActive());
			});

			It("makes no sparkle component without a sparkle effect", [this]()
			{
				if (!Bubble)
				{
					return;
				}
				Bubble->Play(LoadLook(), 1.0);
				TickToAge(0.3);
				TestNull(TEXT("no sparkle component"), Bubble->GetSparkle());
			});
		});

		Describe("The launch hull rim", [this]()
		{
			It("writes 0.4 at once, 0.1 at 0.10 s and removes the source at 0.20 s", [this]()
			{
				if (!Bubble)
				{
					return;
				}
				Bubble->Play(LoadLook(), 1.0);
				Bubble->PlayRim(0.4f);
				TestEqual(TEXT("full on the crossing"), HullRim(), 0.4f, 1e-5f);
				TickFrame();
				TestEqual(TEXT("the play frame does not advance the rim"), HullRim(), 0.4f, 1e-5f);
				for (int32 Frame = 0; Frame < 6; ++Frame)
				{
					TickFrame();
				}
				TestEqual(TEXT("0.10 s"), HullRim(), 0.1f, 1e-3f);
				for (int32 Frame = 0; Frame < 3; ++Frame)
				{
					TickFrame();
				}
				TestEqual(TEXT("0.15 s"), HullRim(), 0.025f, 1e-3f);
				for (int32 Frame = 0; Frame < 3; ++Frame)
				{
					TickFrame();
				}
				TestEqual(TEXT("0.20 s removes the source"), HullRim(), 0.f, 1e-6f);
			});

			It("does nothing for a level of 0", [this]()
			{
				if (!Bubble)
				{
					return;
				}
				Bubble->Play(LoadLook(), 1.0);
				Bubble->PlayRim(0.f);
				TickFrame();
				TestEqual(TEXT("no rim"), HullRim(), 0.f, 1e-6f);
			});

			It("removes the rim on a relocation and on EndPlay", [this]()
			{
				if (!Bubble)
				{
					return;
				}
				Bubble->Play(LoadLook(), 1.0);
				Bubble->PlayRim(0.4f);
				TestEqual(TEXT("lit"), HullRim(), 0.4f, 1e-5f);
				TickFrame();
				Ship->ResetTo(FTransform(FVector(500.0, 0.0, 0.0)));
				TestEqual(TEXT("removed on a relocation"), HullRim(), 0.f, 1e-6f);

				Bubble->Play(LoadLook(), 1.0);
				Bubble->PlayRim(0.4f);
				TestEqual(TEXT("lit again"), HullRim(), 0.4f, 1e-5f);
				Bubble->EndPlay(EEndPlayReason::Quit);
				TestEqual(TEXT("removed on EndPlay"), HullRim(), 0.f, 1e-6f);
			});
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

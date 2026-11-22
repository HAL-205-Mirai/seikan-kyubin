#include "Misc/AutomationTest.h"
#include "FlightChaseCamera.h"

#if WITH_DEV_AUTOMATION_TESTS
BEGIN_DEFINE_SPEC(FFlightChaseCameraFramingSpec, "FlightControl.Core.FlightChaseCamera.Framing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FFlightControlParams C;
END_DEFINE_SPEC(FFlightChaseCameraFramingSpec)

void FFlightChaseCameraFramingSpec::Define()
{
	BeforeEach([this]()
	{
		C = FFlightControlParams();
		C.ArmLength = 7; C.ArmLengthCruise = 9; C.ArmLengthBurn = 10; C.ArmLengthGate = 14;
		C.BaseFOV = 100; C.FOVCruise = 100; C.FOVBurn = 110; C.FOVGate = 115;
		C.CameraFramingGateSpeedMs = 432; C.bCameraFramingCurve = true;
	});
	It("reads each key at its speed", [this]()
	{
		for (const auto& Key : { FVector(0, 7, 100), FVector(120, 9, 100), FVector(216, 10, 110), FVector(432, 14, 115) })
		{
			float Arm, FOV;
			FFlightChaseCamera::FramingAt(Key.X, C, Arm, FOV);
			TestEqual(TEXT("arm"), Arm, static_cast<float>(Key.Y), 1e-4f);
			TestEqual(TEXT("FOV"), FOV, static_cast<float>(Key.Z), 1e-4f);
		}
	});
	It("interpolates linearly between keys", [this]()
	{
		for (const auto& Key : { FVector(60, 8, 100), FVector(168, 9.5, 105), FVector(324, 12, 112.5) })
		{
			float Arm, FOV; FFlightChaseCamera::FramingAt(Key.X, C, Arm, FOV);
			TestEqual(TEXT("arm"), Arm, static_cast<float>(Key.Y), 1e-4f);
			TestEqual(TEXT("FOV"), FOV, static_cast<float>(Key.Z), 1e-4f);
		}
	});
	It("holds the last key past the gate speed and the first below 0", [this]()
	{
		for (const auto& Key : { FVector(-5, 7, 100), FVector(1000, 14, 115) })
		{
			float Arm, FOV; FFlightChaseCamera::FramingAt(Key.X, C, Arm, FOV);
			TestEqual(TEXT("arm"), Arm, static_cast<float>(Key.Y), 1e-4f);
			TestEqual(TEXT("FOV"), FOV, static_cast<float>(Key.Z), 1e-4f);
		}
	});
	It("stays continuous when two keys share a speed", [this]()
	{
		C.AfterburnerMultiplier = 1;
		for (const auto& Key : { FVector(119.9, 8.99833, 100), FVector(120, 9, 100), FVector(121, 9.016026, 100.048077) })
		{
			float Arm, FOV; FFlightChaseCamera::FramingAt(Key.X, C, Arm, FOV);
			TestEqual(TEXT("arm"), Arm, static_cast<float>(Key.Y), 1e-4f);
			TestEqual(TEXT("FOV"), FOV, static_cast<float>(Key.Z), 1e-4f);
		}
		C.AfterburnerMultiplier = 1.8f; C.CameraFramingGateSpeedMs = 100;
		for (double Speed : {216.0, 300.0}) { float A, F; FFlightChaseCamera::FramingAt(Speed, C, A, F); TestEqual(TEXT("burn arm"), A, 10.f, 1e-4f); TestEqual(TEXT("burn FOV"), F, 110.f, 1e-4f); }
		C.TopSpeed = 0; C.CameraFramingGateSpeedMs = 0;
		for (double Speed : {0.0, 50.0}) { float A, F; FFlightChaseCamera::FramingAt(Speed, C, A, F); TestEqual(TEXT("zero arm"), A, 7.f, 1e-4f); TestEqual(TEXT("zero FOV"), F, 100.f, 1e-4f); }
	});
	It("settles the boom at the curve's length with the height scaled by it", [this]()
	{
		C.CameraLagSpeed = 0; C.CameraHeight = 1; FFlightChaseCamera Chase;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 216, 1.f/60, false, C);
		TestTrue(TEXT("scaled offset"), Chase.LocationCm.Equals(FVector(-1000, 0, 142.857), 0.01));
	});
	It("orbits level with the free look at a scaled height", [this]()
	{
		C.CameraLagSpeed = 0; C.CameraHeight = 1; FFlightChaseCamera Chase;
		Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FRotator(0,90,0).Quaternion(), 432, 1.f/60, false, C);
		TestEqual(TEXT("free look stays level"), Chase.CameraLocationCm.Z, 200.0, 1.0);
	});
	It("targets the curve's FOV and still lets an override win", [this]()
	{
		TestEqual(TEXT("curve"), FFlightChaseCamera::TargetFOV(216,C,{}), 110.f, 1e-4f);
		TestEqual(TEXT("override"), FFlightChaseCamera::TargetFOV(216,C,TOptional<float>(88.f)), 88.f, 1e-4f);
	});
	It("holds the actual distance when the hold begins, even mid-change", [this]()
	{
		C.bCameraFollowInShipFrame = true; C.CameraLagSpeed = 10; C.CameraPositionDamping = 0; C.CameraHeight = 2.5;
		FFlightChaseCamera Chase; const float Dt = 1.f/60;
		auto Step = [&](double Speed, bool Snap = false) { Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,Speed,Dt,Snap,C); };
		for (int I=0; I<180; ++I) Step(120); for (int I=0; I<12; ++I) Step(432);
		const double D0 = Chase.LocationCm.Size(); const double Speed0 = Chase.FramingSpeedMs;
		Chase.bFramingHeld = true; for (int I=0; I<60; ++I) Step(432);
		TestEqual(TEXT("actual distance held"), Chase.LocationCm.Size(), D0, 1.0);
		TestEqual(TEXT("held arm"), Chase.HeldArmM, static_cast<float>(D0/100/FMath::Sqrt(1+FMath::Square(2.5/7))), .01f);
		TestEqual(TEXT("speed frozen"), Chase.FramingSpeedMs, Speed0, 1e-6);
		Step(432,true); TestEqual(TEXT("snap holds"), Chase.LocationCm.Size(), D0, 1.0);
		Chase.bFramingHeld = false; for (int I=0; I<120; ++I) Step(432);
		TestEqual(TEXT("released"), Chase.LocationCm.Size(), 1486.6, 1.0);
	});
	It("holds the boom target in world-follow mode", [this]()
	{
		FFlightChaseCamera Chase;
		FVector Ship = FVector::ZeroVector;
		const float Dt = 1.f / 60.f;
		for (int32 I = 0; I < 180; ++I)
		{
			Ship.X += 21600.0 * Dt;
			Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 216, Dt, false, C);
		}
		const double Distance = (Chase.LocationCm - Ship).Size();
		Chase.bFramingHeld = true;
		for (int32 I = 0; I < 120; ++I)
		{
			Ship.X += 21600.0 * Dt;
			Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 432, Dt, false, C);
		}
		TestEqual(TEXT("world-follow distance remains steady"), (Chase.LocationCm - Ship).Size(), Distance, 2.0);
	});
	It("holds actual distance through acceleration in world follow and returns on release", [this]()
	{
		C.CameraPositionDamping = .6f;
		FFlightChaseCamera Chase; FVector Ship = FVector::ZeroVector; const float Dt = 1.f/60;
		auto Step = [&](double Speed) { Ship.X += Speed * 100 * Dt; Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, Speed, Dt, false, C); };
		for (int I=0; I<180; ++I) Step(120);
		const double Held = (Chase.LocationCm - Ship).Size(); Chase.bFramingHeld = true;
		for (int I=0; I<120; ++I) { Step(432); TestEqual(TEXT("held distance"), (Chase.LocationCm-Ship).Size(), Held, 2.0); }
		const FVector BeforeRelease = Chase.LocationCm; Chase.bFramingHeld = false; Step(432);
		TestTrue(TEXT("release retains world speed"), (Chase.LocationCm-BeforeRelease).Size()/Dt >= 43200.0 - 10.0);
		for (int I=0; I<180; ++I) Step(432);
		TestEqual(TEXT("release reaches world-follow steady state"), (Chase.LocationCm-Ship).Size(), FMath::Sqrt(FMath::Square(1400.0+4320.0)+FMath::Square(500.0)), 5.0);
	});
	It("holds actual distance with radial spring inertia", [this]()
	{
		C.bCameraFollowInShipFrame = true; C.CameraPositionDamping = .6f;
		FFlightChaseCamera Chase; const float Dt = 1.f/60;
		auto Step = [&](double Speed) { Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, Speed, Dt, false, C); };
		for (int I=0; I<180; ++I) Step(120); for (int I=0; I<12; ++I) Step(432);
		const double Held = Chase.LocationCm.Size(); Chase.bFramingHeld = true;
		for (int I=0; I<120; ++I) { Step(432); TestEqual(TEXT("inertial distance held"), Chase.LocationCm.Size(), Held, 2.0); }
	});
	It("recentres a hold captured during a turn while keeping its length", [this]()
	{
		C.bCameraFollowInShipFrame = true; C.CameraLagSpeed = 10; C.CameraPositionDamping = .6f;
		C.CameraLookLagSpeed = 10; C.CameraLookDamping = .6f; C.CameraLookMaxOffsetDeg = 12;
		C.CameraLookAheadSec = .28f; C.CameraLookAheadBuildRate = 3; C.CameraLookAheadReleaseRate = 10;
		C.bCameraLookAheadFromVelocity = true;
		FFlightChaseCamera Chase; Chase.bInertiaBlocked = true; const float Dt=1.f/60;
		FVector Ship=FVector::ZeroVector; double Yaw=0;
		auto Step = [&](double Rate) { Yaw += Rate*Dt; const FVector Nose=FRotator(0,Yaw,0).Vector(); Chase.ShipVelocityCmS=Nose*12000; Ship += Chase.ShipVelocityCmS*Dt; Chase.Update(Ship,Nose,FQuat::Identity,120,Dt,false,C); };
		Step(0); for (int I=0; I<60; ++I) Step(60);
		const double Held=(Chase.LocationCm-Ship).Size(); Chase.bFramingHeld=true;
		for (int I=0; I<30; ++I) Step(60); for (int I=0; I<90; ++I) Step(0);
		const FVector BoomOffset = FFlightChaseCamera::BoomPoint(FVector::ZeroVector, FRotator(0,Yaw,0), C);
		const double Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((Chase.LocationCm-Ship).GetSafeNormal() | BoomOffset.GetSafeNormal(),-1.0,1.0)));
		TestTrue(TEXT("held camera recentres on boom"), Angle < .5);
		TestEqual(TEXT("held distance"), (Chase.LocationCm-Ship).Size(), Held, 2.0);

		Chase = FFlightChaseCamera(); Chase.bInertiaBlocked = true; Ship = FVector::ZeroVector; Yaw = 0;
		Step(0); for (int I=0; I<60; ++I) Step(60); const double SnapLength = (Chase.LocationCm-Ship).Size();
		Chase.bFramingHeld = true; Step(60);
		const FVector SnapNose = FRotator(0,Yaw,0).Vector();
		Chase.Update(Ship,SnapNose,FQuat::Identity,120,Dt,true,C);
		const FVector SnapBoom = FFlightChaseCamera::BoomPoint(FVector::ZeroVector, FRotator(0,Yaw,0), C).GetSafeNormal();
		TestTrue(TEXT("snap resets held direction"), (Chase.LocationCm-Ship).GetSafeNormal().Equals(SnapBoom,1e-5));
		TestEqual(TEXT("snap keeps held distance"), (Chase.LocationCm-Ship).Size(), SnapLength, .01);
	});
	It("preserves relative offset on ship-frame release", [this]()
	{
		C.bCameraFollowInShipFrame = true; FFlightChaseCamera Chase; FVector Ship=FVector::ZeroVector; const float Dt=1.f/60;
		auto Step = [&]() { Ship.X += 720; Chase.Update(Ship, FVector::ForwardVector, FQuat::Identity, 432, Dt, false, C); };
		Step(); Chase.bFramingHeld=true; Step(); const FVector Offset=Chase.LocationCm-Ship;
		Chase.bFramingHeld=false; Step();
		TestTrue(TEXT("release preserves relative offset"), (Chase.LocationCm-Ship).Equals(Offset,.01));
	});
	It("resamples framing after the curve is disabled during a hold", [this]()
	{
		FFlightChaseCamera Chase; const float Dt = 1.f/60;
		auto Step = [&](double Speed) { Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, Speed, Dt, false, C); };
		Step(120); Chase.bFramingHeld = true; Step(120);
		C.bCameraFramingCurve = false; Step(120); Chase.bFramingHeld = false; Step(432); Chase.bFramingHeld = true; for (int I=0; I<120; ++I) Step(432);
		const float ActualArm = static_cast<float>(FMath::Abs(Chase.LocationCm.X)/100.0);
		TestEqual(TEXT("curve-off arm settled away from old hold"), ActualArm, 7.f, .01f);
		C.bCameraFramingCurve = true; Step(432);
		TestEqual(TEXT("fresh speed"), Chase.FramingSpeedMs, 432.0, 1e-4);
		TestEqual(TEXT("fresh actual arm"), Chase.HeldArmM, ActualArm, .01f);
	});
	It("keeps the legacy free look frame during a pitch step", [this]()
	{
		C.bCameraFramingCurve = false; C.bCameraFollowInShipFrame = false;
		FFlightChaseCamera Chase; const float Dt=1.f/60; const FQuat FreeLook=FRotator(0,90,0).Quaternion();
		Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,0,Dt,false,C);
		Chase.Update(FVector::ZeroVector,FRotator(30,0,0).Vector(),FreeLook,0,Dt,false,C);
		const FVector View = -Chase.LocationCm.GetSafeNormal();
		const double Pitch = FMath::RadiansToDegrees(FMath::Asin(View.Z)) + FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(C.CameraHeight*100.0/Chase.LocationCm.Size(),-1.0,1.0)));
		const FQuat Frame = FRotator(Pitch, View.Rotation().Yaw, 0).Quaternion();
		const FVector Expected = (Frame * FreeLook * Frame.Inverse()).RotateVector(Chase.LocationCm);
		TestTrue(TEXT("legacy free look position"), Chase.CameraLocationCm.Equals(Expected, .01));
	});
	It("keeps the free look frame when hold begins without a step", [this]()
	{
		FFlightChaseCamera Chase;
		const FQuat FreeLook = FRotator(0, 90, 0).Quaternion();
		const FQuat Before = Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FreeLook, 216, 1.f / 60.f, false, C);
		const FVector BeforeLocation = Chase.CameraLocationCm;
		Chase.bFramingHeld = true;
		const FQuat After = Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FreeLook, 432, 0.f, false, C);
		TestTrue(TEXT("free look position unchanged"), Chase.CameraLocationCm.Equals(BeforeLocation, 0.01));
		TestTrue(TEXT("free look rotation unchanged"), After.Equals(Before, 1e-5));
	});
	It("keeps the free look's frame continuous when a hold is released", [this]()
	{
		C.bCameraFollowInShipFrame = true;
		FFlightChaseCamera Chase;
		const float Dt = 1.f / 60.f;
		const FQuat FreeLook = FRotator(0, 90, 0).Quaternion();
		auto Step = [&](double Speed, float Delta)
		{
			return Chase.Update(FVector::ZeroVector, FVector::ForwardVector, FreeLook, Speed, Delta, false, C);
		};
		for (int32 I = 0; I < 180; ++I) Step(120, Dt);
		Chase.bFramingHeld = true;
		for (int32 I = 0; I < 60; ++I) Step(432, Dt);
		auto FramePitch = [&]()
		{
			return FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(
				(Chase.CameraLocationCm.Z - Chase.LocationCm.Z) / Chase.LocationCm.Size(), -1.0, 1.0)));
		};
		double PreviousPitch = FramePitch();
		const FVector PreviousCamera = Chase.CameraLocationCm;
		Chase.bFramingHeld = false;
		Step(432, 0.f);
		TestTrue(TEXT("zero-time release keeps free look position"), Chase.CameraLocationCm.Equals(PreviousCamera, 0.01));
		for (int32 I = 0; I < 10; ++I)
		{
			Step(432, Dt);
			const double Pitch = FramePitch();
			TestTrue(TEXT("frame pitch changes by less than 0.2 deg per update"), FMath::Abs(Pitch - PreviousPitch) < 0.2);
			PreviousPitch = Pitch;
		}
	});
	It("holds from the very first update", [this]()
	{
		FFlightChaseCamera Chase; Chase.bFramingHeld = true;
		Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,216,1.f/60,false,C);
		for (int32 I = 0; I < 60; ++I)
			Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,432,1.f/60,false,C);
		TestEqual(TEXT("held boom"), Chase.LocationCm.Size(), 1000.0 * FMath::Sqrt(1.0 + FMath::Square(2.5 / 7)), 1.0); TestTrue(TEXT("started"), Chase.bFramingStarted); TestEqual(TEXT("speed"), Chase.FramingSpeedMs, 216.0, 1e-6);
	});
	It("keeps the held boom length through a turn", [this]()
	{
		C.bCameraFollowInShipFrame = true; C.CameraLagSpeed = 10; C.CameraPositionDamping = 0; C.CameraHeight = 2.5;
		FFlightChaseCamera Chase; const float Dt = 1.f/60;
		for (int I=0; I<180; ++I) Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,120,Dt,false,C);
		for (int I=0; I<12; ++I) Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,432,Dt,false,C);
		const double D0 = Chase.LocationCm.Size(); Chase.bFramingHeld = true;
		for (int I=0; I<60; ++I) Chase.Update(FVector::ZeroVector,FRotator(0,30.0*(I+1)/60,0).Vector(),FQuat::Identity,432,Dt,false,C);
		for (int I=0; I<60; ++I) Chase.Update(FVector::ZeroVector,FRotator(0,30,0).Vector(),FQuat::Identity,432,Dt,false,C);
		TestEqual(TEXT("held distance after turn"), Chase.LocationCm.Size(), D0, 1.0);
	});
	It("keeps the hold across a snap", [this]()
	{
		C.CameraHeight = 2.5f; FFlightChaseCamera Chase;
		Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,120,1.f/60,false,C);
		Chase.bFramingHeld = true;
		Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,120,1.f/60,false,C);
		Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,432,1.f/60,true,C);
		TestEqual(TEXT("snap retains 9 m boom"), Chase.LocationCm.Size(), 900.0 * FMath::Sqrt(1.0 + FMath::Square(2.5/7)), 1.0);
	});
	It("keeps the old FOV and boom without the curve", [this]()
	{
		C.bCameraFramingCurve = false; C.CameraLagSpeed = 0; C.CameraHeight = 0; FFlightChaseCamera Chase;
		TestEqual(TEXT("old FOV"), FFlightChaseCamera::TargetFOV(216,C,{}), 114.f, 1e-4f);
		Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,216,1.f/60,false,C);
		TestEqual(TEXT("original boom"), Chase.LocationCm.Size(), 700.0, .01);
	});
	It("tilts the view up by CameraBaseTiltDeg when parked", [this]()
	{
		FFlightChaseCamera Chase; C.CameraBaseTiltDeg = 12.6f; C.CameraSpeedTiltDeg = 2;
		Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,0,0,true,C); TestEqual(TEXT("rest"), Chase.TiltDeg, 12.6f, 1e-4f);
		Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,216,0,true,C); TestEqual(TEXT("fast"), Chase.TiltDeg, 14.6f, 1e-4f);
		C.CameraBaseTiltDeg = 29; Chase.Update(FVector::ZeroVector,FVector::ForwardVector,FQuat::Identity,216,0,true,C); TestEqual(TEXT("clamped"), Chase.TiltDeg, 30.f, 1e-4f);
	});
	It("has no lag flying straight in the ship's frame", [this]()
	{
		C.bCameraFramingCurve = false; C.ArmLength = 14; C.CameraHeight = 2.5; C.bCameraFollowInShipFrame = true; C.CameraLagSpeed = 10; C.CameraPositionDamping = .6f;
		FFlightChaseCamera Chase, World; FFlightControlParams W = C; W.bCameraFollowInShipFrame = false;
		FVector Ship = FVector::ZeroVector; const float Dt = 1.f/60;
		for (int I=0; I<120; ++I) { Ship.X += 10000*Dt; Chase.Update(Ship,FVector::ForwardVector,FQuat::Identity,100,Dt,false,C); World.Update(Ship,FVector::ForwardVector,FQuat::Identity,100,Dt,false,W); TestTrue(TEXT("offset"), (Chase.LocationCm-Ship).Equals(FVector(-1400,0,250),.5)); }
		TestEqual(TEXT("world lags"), Chase.LocationCm.X-World.LocationCm.X, 1000.0, 5.0);
	});
	It("still lags a turn in the ship's frame", [this]()
	{
		C.bCameraFramingCurve = false; C.ArmLength = 14; C.CameraHeight = 2.5; C.bCameraFollowInShipFrame = true; C.CameraLagSpeed = 10; C.CameraPositionDamping = .6f;
		FFlightChaseCamera Chase; FVector Ship = FVector::ZeroVector; const float Dt = 1.f/60;
		Chase.Update(Ship,FVector::ForwardVector,FQuat::Identity,100,Dt,false,C);
		const FVector Turn = FVector::RightVector; Chase.Update(Ship,Turn,FQuat::Identity,100,Dt,false,C);
		TestTrue(TEXT("turn lags"), (Chase.LocationCm - Ship - FVector(0,-1400,250)).Size() > 1000);
		for (int I=0; I<120; ++I) Chase.Update(Ship,Turn,FQuat::Identity,100,Dt,false,C);
		TestTrue(TEXT("turn settles"), (Chase.LocationCm-Ship).Equals(FVector(0,-1400,250),1));
	});
	It("commits the ship history only on a snap or a step", [this]()
	{
		C.bCameraFramingCurve = false; C.ArmLength = 14; C.CameraHeight = 2.5; C.bCameraFollowInShipFrame = true; C.CameraLagSpeed = 10; C.CameraPositionDamping = .6f;
		FFlightChaseCamera Chase; FVector Ship = FVector::ZeroVector; const float Dt = 1.f/60;
		Chase.Update(Ship,FVector::ForwardVector,FQuat::Identity,100,Dt,false,C); Ship.X += 500;
		Chase.Update(Ship,FVector::ForwardVector,FQuat::Identity,100,0,false,C); TestTrue(TEXT("history held"), Chase.PreviousShipCm.IsZero());
		Chase.Update(Ship,FVector::ForwardVector,FQuat::Identity,100,Dt,false,C); TestTrue(TEXT("no jump"), (Chase.LocationCm-Ship).Equals(FVector(-1400,0,250),1));
	});
	It("reseeds the spring when the follow mode is switched", [this]()
	{
		C.bCameraFramingCurve = false; C.ArmLength = 14; C.CameraHeight = 2.5; C.bCameraFollowInShipFrame = true; C.CameraLagSpeed = 10; C.CameraPositionDamping = .6f;
		FFlightChaseCamera Chase; FVector Ship = FVector::ZeroVector; const float Dt = 1.f/60;
		for (int I=0; I<120; ++I)
		{
			const FVector Nose = FRotator(0, I * 0.5, 0).Vector();
			Ship += Nose * (10000.0 * Dt);
			Chase.Update(Ship,Nose,FQuat::Identity,100,Dt,false,C);
		}
		TestTrue(TEXT("turn has spring velocity"), Chase.VelocityCmS.Size() > 1.0);
		Ship.X += 10000.0 * Dt; const FVector Before = Chase.LocationCm; C.bCameraFollowInShipFrame = false;
		Chase.Update(Ship,FVector::RightVector,FQuat::Identity,100,Dt,false,C); TestTrue(TEXT("switch off holds"), Chase.LocationCm.Equals(Before,.01)); TestTrue(TEXT("velocity cleared"), Chase.VelocityCmS.IsZero());
		const FVector Offset = Chase.LocationCm-Chase.PreviousShipCm; Ship.X += 10000.0 * Dt; C.bCameraFollowInShipFrame = true;
		Chase.Update(Ship,FVector::RightVector,FQuat::Identity,100,Dt,false,C); TestTrue(TEXT("switch on retains offset"), (Chase.LocationCm-Ship).Equals(Offset,.01)); TestTrue(TEXT("velocity cleared again"), Chase.VelocityCmS.IsZero());
	});
}
#endif

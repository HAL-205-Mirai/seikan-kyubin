#include "Flight/Game/SKKBHUD.h"

#include "Camera/PlayerCameraManager.h"
#include "CanvasItem.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoRing.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Progression/SKKBProgressionComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/PlanetAttributeDefinition.h"
#include "Stellar/StellarSystemActor.h"

namespace SKKBHUDPrivate
{
	TAutoConsoleVariable<int32> CVarShowAttributes(
		TEXT("skkb.Planet.ShowAttributes"), 1,
		TEXT("1: draws each near planet's attributes beside it."));

	TAutoConsoleVariable<float> CVarAttributeTextRangeM(
		TEXT("skkb.Planet.AttributeTextRangeM"), 150.f,
		TEXT("Distance in metres from a planet's surface within which its attributes are drawn."));

	TAutoConsoleVariable<int32> CVarShowProgression(
		TEXT("skkb.Progression.Show"), 1,
		TEXT("1: draws every upgrade's level and the cargos unlocked this round."));

	TAutoConsoleVariable<int32> CVarShowShootArea(
		TEXT("skkb.Cargo.ShowShootArea"), 0,
		TEXT("1: outlines the screen area a shot on button can aim at."));

	FColor TextColour(EPlanetColour Colour)
	{
		switch (Colour)
		{
		case EPlanetColour::Green: return FColor::Green;
		case EPlanetColour::Blue: return FColor::Blue;
		default: return FColor::Red;
		}
	}

	void DrawShootArea(AHUD& Hud, const UCanvas& Canvas, const UShipCargoTuning& Tuning)
	{
		const FVector2D Viewport(Canvas.SizeX, Canvas.SizeY);
		const FVector2D Half = Viewport * Tuning.ShootAreaHalfSize;
		const FVector2D Centre = Viewport * 0.5;
		const FVector2D Corners[] = {
			Centre + FVector2D(-Half.X, -Half.Y), Centre + FVector2D(Half.X, -Half.Y),
			Centre + FVector2D(Half.X, Half.Y), Centre + FVector2D(-Half.X, Half.Y) };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FVector2D& From = Corners[Index];
			const FVector2D& To = Corners[(Index + 1) % 4];
			Hud.DrawLine(From.X, From.Y, To.X, To.Y, FLinearColor::Yellow);
		}
	}
}

void ASKKBHUD::DrawHUD()
{
	Super::DrawHUD();
	if (SKKBHUDPrivate::CVarShowShootArea.GetValueOnGameThread() != 0 && Canvas)
	{
		const ASKKBShipPawn* PlayerShip = ASKKBShipPawn::GetPlayerShip(this);
		if (const ACargoRing* Ring = PlayerShip ? PlayerShip->GetCargoRing() : nullptr)
		{
			SKKBHUDPrivate::DrawShootArea(*this, *Canvas, Ring->GetTuning());
		}
	}
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	const USKKBProgressionComponent* Progression = USKKBProgressionComponent::Get(this);
	if (SKKBHUDPrivate::CVarShowProgression.GetValueOnGameThread() != 0 && Progression && Canvas && Font)
	{
		FCanvasTextItem Status(FVector2D(32.0, 96.0), FText::FromString(ProgressionDebug::StatusLine(*Progression)), Font, FLinearColor::White);
		Status.EnableShadow(FLinearColor::Black);
		Status.Scale = FVector2D(1.5, 1.5);
		Canvas->DrawItem(Status);
	}
	if (SKKBHUDPrivate::CVarShowAttributes.GetValueOnGameThread() == 0 || !Canvas || !Font) return;
	const ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this);
	const APlayerController* Controller = GetOwningPlayerController();
	if (!Ship || !Controller || !Controller->PlayerCameraManager) return;
	const FVector CameraRight = Controller->PlayerCameraManager->GetCameraRotation().RotateVector(FVector::RightVector);
	const double RangeM = SKKBHUDPrivate::CVarAttributeTextRangeM.GetValueOnGameThread();
	for (TActorIterator<AStellarSystemActor> SystemIt(GetWorld()); SystemIt; ++SystemIt)
	{
		const AStellarSystemActor* System = *SystemIt;
		if (!System->PlanetAttributes) continue;
		for (const TPair<FName, TObjectPtr<APlanet>>& Entry : System->GetPlanets())
		{
			const FPlanetAttributes* Row = System->FindPlanetAttributes(Entry.Key);
			const APlanet* Planet = Entry.Value;
			if (!Row || !Planet) continue;
			const UCargoReceiverComponent* Receiver = Planet->GetCargoReceiver();
			const FVector Centre = Planet->GetActorLocation();
			const double BodyRadiusCm = Planet->GetBodyRadiusCm();
			if (!PlanetAttributeDebug::IsWithinTextRange(Ship->GetActorLocation(), Centre, BodyRadiusCm, RangeM)) continue;
			const FVector Screen = Canvas->Project(Centre + CameraRight * BodyRadiusCm);
			if (Screen.Z <= 0.0) continue;
			FString Label = PlanetAttributeDebug::Label(Receiver->Colour, Receiver->Satisfaction, Receiver->SatisfactionTarget);
			if (Progression)
			{
				Label += TEXT(" ") + ProgressionDebug::RewardLabel(Progression->GetPlanetReward(Planet));
			}
			FCanvasTextItem Item(FVector2D(Screen.X, Screen.Y), FText::FromString(Label), Font,
				FLinearColor(SKKBHUDPrivate::TextColour(Row->Colour)));
			Item.EnableShadow(FLinearColor::Black);
			Item.Scale = FVector2D(2.0, 2.0);
			Canvas->DrawItem(Item);
		}
	}
}

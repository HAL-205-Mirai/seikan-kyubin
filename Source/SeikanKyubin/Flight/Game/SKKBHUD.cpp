#include "Flight/Game/SKKBHUD.h"

#include "Cargo/CargoRing.h"
#include "Engine/Canvas.h"
#include "HAL/IConsoleManager.h"
#include "Ship/SKKBShipPawn.h"

namespace SKKBHUDPrivate
{
	TAutoConsoleVariable<int32> CVarShowShootArea(
		TEXT("skkb.Cargo.ShowShootArea"), 0,
		TEXT("1: outlines the screen area a shot on button can aim at."));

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
}

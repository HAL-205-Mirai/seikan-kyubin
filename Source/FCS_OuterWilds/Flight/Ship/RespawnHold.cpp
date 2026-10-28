#include "Flight/Ship/RespawnHold.h"

bool FRespawnHold::Update(bool bPressed, float Dt)
{
	if (!bPressed)
	{
		Held = 0.f;
		bFired = false;
		return false;
	}
	if (bFired)
	{
		return false; // wait for the release
	}
	Held += Dt;
	if (Held < HoldSeconds)
	{
		return false;
	}
	Held = 0.f;
	bFired = true;
	return true;
}

float FRespawnHold::GetProgress() const
{
	return bFired ? 0.f : FMath::Clamp(Held / HoldSeconds, 0.f, 1.f);
}

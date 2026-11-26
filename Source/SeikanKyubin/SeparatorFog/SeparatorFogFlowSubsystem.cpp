#include "SeparatorFog/SeparatorFogFlowSubsystem.h"

#include "Cargo/CargoActor.h"
#include "Engine/Texture2D.h"
#include "Engine/VolumeTexture.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "SeparatorFog/FogAreaLook.h"
#include "SeparatorFog/SeparatorFogAreaActor.h"
#include "SeparatorFog/SeparatorFogNoise.h"

namespace SeparatorFogFlowPrivate
{
	/** A frame longer than this counts as this long, so a hitch does not regrow the cloud at once. */
	constexpr float MaxStepSeconds = 0.1f;
	/** A body that moved farther than this in one frame was teleported: it starts a new path. */
	constexpr double MaxStampPathCm = 20000.0;
	const FColor AtRest(128, 128, 128, 0);

	uint8 ToByte(const float Signed)
	{
		return uint8(FMath::Clamp(FMath::RoundToInt32(128.f + Signed * 127.f), 0, 255));
	}
}

UVolumeTexture* USeparatorFogFlowSubsystem::GetNoiseTexture()
{
	if (NoiseTexture) return NoiseTexture;
	using namespace SeparatorFogNoise;
	const TArray<uint8> ValueNoise = BuildValueVolume(VolumeSize, VolumeSeed);
	const TArray<uint8> WorleyNoise = BuildWorleyVolume(VolumeSize, VolumeSeed + 1);
	NoiseTexture = UVolumeTexture::CreateTransient(VolumeSize, VolumeSize, VolumeSize, PF_R8G8);
	NoiseTexture->SRGB = false;
	NoiseTexture->Filter = TF_Bilinear;
	NoiseTexture->AddressMode = TA_Wrap;
	FByteBulkData& Texels = NoiseTexture->GetPlatformData()->Mips[0].BulkData;
	uint8* Data = static_cast<uint8*>(Texels.Lock(LOCK_READ_WRITE));
	for (int32 Index = 0; Index < ValueNoise.Num(); ++Index)
	{
		Data[Index * 2] = ValueNoise[Index];
		Data[Index * 2 + 1] = WorleyNoise[Index];
	}
	Texels.Unlock();
	NoiseTexture->UpdateResource();
	return NoiseTexture;
}

UTexture2D* USeparatorFogFlowSubsystem::GetFlowTexture()
{
	if (FlowTexture) return FlowTexture;
	using namespace FogFlowMath;
	FlowTexture = UTexture2D::CreateTransient(TextureWidth, TextureHeight, PF_B8G8R8A8);
	FlowTexture->SRGB = false;
	FlowTexture->Filter = TF_Bilinear;
	FlowTexture->AddressX = TA_Clamp;
	FlowTexture->AddressY = TA_Clamp;
	FlowTexture->NeverStream = true;
	FByteBulkData& Texels = FlowTexture->GetPlatformData()->Mips[0].BulkData;
	FColor* Data = static_cast<FColor*>(Texels.Lock(LOCK_READ_WRITE));
	for (int32 Index = 0; Index < TextureWidth * TextureHeight; ++Index) Data[Index] = SeparatorFogFlowPrivate::AtRest;
	Texels.Unlock();
	FlowTexture->UpdateResource();
	return FlowTexture;
}

void USeparatorFogFlowSubsystem::Tick(const float DeltaSeconds)
{
	using namespace SeparatorFogFlowPrivate;
	if (!GetWorld()->IsGameWorld()) return;
	const APawn* Ship = UGameplayStatics::GetPlayerPawn(this, 0);
	bHasShip = Ship != nullptr;
	if (Ship)
	{
		ShipPosition = Ship->GetActorLocation();
		ShipForward = Ship->GetActorForwardVector();
	}
	// Every frame: at a fixed rate below the frame rate, the hole moved in steps under a ship light that did not.
	StepFlow(FMath::Min(DeltaSeconds, MaxStepSeconds));
	UploadFlow();
	// Actors tick before this subsystem: without this, a frame in which the grid moved draws the new texture at the old place.
	for (ASeparatorFogArea* Area : TActorRange<ASeparatorFogArea>(GetWorld())) Area->PushShipParameters();
}

void USeparatorFogFlowSubsystem::StepFlow(const float DeltaSeconds)
{
	const APawn* Ship = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Ship) FogFlowMath::MoveGrid(Grid, FogFlowMath::OriginCellFor(Ship->GetActorLocation()));
	FogFlowMath::Decay(Grid, DeltaSeconds, RegrowSeconds);

	TMap<TWeakObjectPtr<const AActor>, FVector> Positions;
	if (Ship) StampBody(*Ship, true, DeltaSeconds, Positions);
	for (const ACargoActor* Cargo : TActorRange<ACargoActor>(GetWorld()))
	{
		if (Cargo->GetState() == ECargoState::Flying || Cargo->GetState() == ECargoState::Absorbed) StampBody(*Cargo, false, DeltaSeconds, Positions);
	}
	// A body missing this step forgets its previous position.
	PreviousPositions = MoveTemp(Positions);
}

void USeparatorFogFlowSubsystem::StampBody(const AActor& Body, const bool bIsShip, const float DeltaSeconds, TMap<TWeakObjectPtr<const AActor>, FVector>& Positions)
{
	const FVector Position = Body.GetActorLocation();
	Positions.Add(&Body, Position);
	for (const ASeparatorFogArea* Area : TActorRange<ASeparatorFogArea>(GetWorld()))
	{
		if (!Area->bShipsClearFog || !Area->Contains(Position)) continue;
		const FFogAreaFlow& Flow = Area->GetLook().Flow;
		const FVector* Previous = PreviousPositions.Find(&Body);
		const bool bMovedInOneStep = Previous && FVector::DistSquared(*Previous, Position) < FMath::Square(SeparatorFogFlowPrivate::MaxStampPathCm);
		const FogFlowMath::FBody Shape{ bIsShip ? Flow.ShipHoleRadiusCm : Flow.CargoHoleRadiusCm, Flow.PushReachRadii, Flow.Drag };
		FogFlowMath::Stamp(Grid, bMovedInOneStep ? *Previous : Position, FogFlowMath::PathEnd(Position, Body.GetVelocity(), Flow.LeadSeconds), Shape,
			Flow.OpenSeconds > 0.f ? DeltaSeconds / Flow.OpenSeconds : 1.0);
		RegrowSeconds = Flow.RegrowSeconds;
		return;
	}
}

void USeparatorFogFlowSubsystem::UploadFlow()
{
	using namespace FogFlowMath;
	using namespace SeparatorFogFlowPrivate;
	if (!Grid.bDisturbed && bTextureAtRest) return;
	UTexture2D* Texture = GetFlowTexture();
	// Without a render resource (-nullrhi, dedicated server) UpdateTextureRegions never calls the cleanup.
	if (!Texture->GetResource()) return;
	bTextureAtRest = !Grid.bDisturbed;
	FColor* Texels = new FColor[TextureWidth * TextureHeight];
	const FCell* Cell = Grid.Cells.GetData();
	for (int32 Z = 0; Z < CellsZ; ++Z) for (int32 Y = 0; Y < CellsY; ++Y)
	{
		const FIntPoint RowStart = TexelOf(0, Y, Z);
		FColor* Row = Texels + RowStart.Y * TextureWidth + RowStart.X;
		for (int32 X = 0; X < CellsX; ++X, ++Cell)
		{
			Row[X] = FColor(ToByte(Cell->Push.X), ToByte(Cell->Push.Y), ToByte(Cell->Push.Z), uint8(FMath::RoundToInt32(Cell->Clear * 255.f)));
		}
	}
	const FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, TextureWidth, TextureHeight);
	Texture->UpdateTextureRegions(0, 1, Region, TextureWidth * sizeof(FColor), sizeof(FColor), reinterpret_cast<uint8*>(Texels),
		[](uint8* Data, const FUpdateTextureRegion2D* UpdatedRegion)
		{
			delete[] reinterpret_cast<FColor*>(Data);
			delete UpdatedRegion;
		});
}

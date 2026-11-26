#include "SeparatorFog/SeparatorFogAreaActor.h"

#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/VolumeTexture.h"
#include "EngineUtils.h"
#include "Expressway/ExpresswayLook.h"
#include "Expressway/SKKBExpressway.h"
#include "KismetProceduralMeshLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "SeparatorFog/FogAreaLook.h"
#include "SeparatorFog/FogAreaMaterialContract.h"
#include "SeparatorFog/SeparatorFogFlowSubsystem.h"
#include "Sky/SkyDirector.h"
#include "Stellar/StellarSystemActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogSeparatorFogArea, Log, All);

namespace SeparatorFogAreaPrivate
{
	/** Draws the clouds before every other translucent surface: glows, trails and atmospheres show on top of them. */
	constexpr int32 BaseSortPriority = -100;
	/** DrawOrder's range, so an area never draws over a translucent surface at priority 0. */
	constexpr int32 MaxDrawOrder = 50;
	/** Smallest size of the shape on any axis after the actor's scale: a zero size would divide by zero in the shader. */
	constexpr double MinSizeCm = 100.0;
	constexpr int32 OutlineSegments = 48;

	FLinearColor Pack(const double X, const double Y = 0.0, const double Z = 0.0, const double W = 0.0)
	{
		return FLinearColor(float(X), float(Y), float(Z), float(W));
	}

	FLinearColor Pack(const FVector& Vector, const double W = 0.0)
	{
		return Pack(Vector.X, Vector.Y, Vector.Z, W);
	}

	/** The two stellar systems nearest to a point; a level with fewer repeats the last one, or the point itself. */
	TStaticArray<FVector, 2> NearestStars(const UWorld& World, const FVector& Point)
	{
		TArray<FVector> Centres;
		for (const AStellarSystemActor* System : TActorRange<AStellarSystemActor>(&World)) Centres.Add(System->GetActorLocation());
		Centres.Sort([&Point](const FVector& A, const FVector& B) { return FVector::DistSquared(A, Point) < FVector::DistSquared(B, Point); });
		TStaticArray<FVector, 2> Stars;
		Stars[0] = Centres.IsValidIndex(0) ? Centres[0] : Point + FVector::UpVector;
		Stars[1] = Centres.IsValidIndex(1) ? Centres[1] : Stars[0];
		return Stars;
	}

	/** The hues of the two skies nearest a point; white in a level without a sky director. */
	TStaticArray<FLinearColor, 2> SkyHues(const UWorld& World, const FVector& Point)
	{
		const TActorIterator<ASkyDirector> Director(&World);
		return Director ? Director->GetNearestFogTints(Point) : TStaticArray<FLinearColor, 2>(InPlace, FLinearColor::White);
	}

	bool IsMadeFromFogAreaMaterial(const UMaterialInterface& Material)
	{
		return FSoftObjectPath(Material.GetMaterial()) == FSoftObjectPath(FogAreaMaterialContract::ParentMaterialPath);
	}

	void DrawEllipse(const UWorld* World, const FVector& Centre, const FVector& AxisA, const FVector& AxisB, const FColor& Colour)
	{
		FVector Previous = Centre + AxisA;
		for (int32 Index = 1; Index <= OutlineSegments; ++Index)
		{
			const double Angle = UE_DOUBLE_TWO_PI * Index / OutlineSegments;
			const FVector Next = Centre + AxisA * FMath::Cos(Angle) + AxisB * FMath::Sin(Angle);
			DrawDebugLine(World, Previous, Next, Colour);
			Previous = Next;
		}
	}
}

ASeparatorFogArea::ASeparatorFogArea()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	BoundsMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BoundsMesh"));
	BoundsMesh->SetupAttachment(GetRootComponent());
	// The shader works in world axes and unscaled cm around the actor: rotation and scale are folded into the shape.
	BoundsMesh->SetUsingAbsoluteRotation(true);
	BoundsMesh->SetUsingAbsoluteScale(true);
	BoundsMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoundsMesh->SetCastShadow(false);
	BoundsMesh->SetTranslucentSortPriority(SeparatorFogAreaPrivate::BaseSortPriority);
}

FogAreaMath::FShape ASeparatorFogArea::GetScaledShape() const
{
	using SeparatorFogAreaPrivate::MinSizeCm;
	const FVector Scale = GetActorScale3D().GetAbs();
	FogAreaMath::FShape Scaled;
	Scaled.Kind = Shape;
	Scaled.ExtentCm = (ExtentCm * Scale).ComponentMax(FVector(MinSizeCm));
	Scaled.RingRadiusCm = FMath::Max(RingRadiusCm * FMath::Max(Scale.X, Scale.Y), MinSizeCm);
	Scaled.TubeRadiusCm = FMath::Max(TubeRadiusCm * Scale.Z, MinSizeCm);
	return Scaled;
}

const UFogAreaLook& ASeparatorFogArea::GetLook() const
{
	return Look ? *Look : *GetDefault<UFogAreaLook>();
}

bool ASeparatorFogArea::Contains(const FVector& World) const
{
	const FVector Local = GetActorQuat().UnrotateVector(World - GetActorLocation());
	return FogAreaMath::SignedDistance(GetScaledShape(), Local) < 0.0;
}

void ASeparatorFogArea::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildBounds();
	PushPlacementParameters();
	PushExpresswayParameters();
	PushSkyTintedColours();
}

void ASeparatorFogArea::BeginPlay()
{
	Super::BeginPlay();
	// A level actor copied into a play world keeps neither the construction result nor the transient material.
	RebuildBounds();
	PushPlacementParameters();
	PushExpresswayParameters();
	PushSkyTintedColours();
}

void ASeparatorFogArea::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetWorld()->IsGameWorld()) return;
	// In the editor the area, its material instance, the stars, the skies and the expressways can all change between frames.
	PushPlacementParameters();
	PushExpresswayParameters();
	PushSkyTintedColours();
#if WITH_EDITOR
	UpdateOverlappingAreas();
	if (IsSelected()) DrawShapeOutline(OverlappingAreas.IsEmpty() ? FColor::Cyan : FColor::Red);
#endif
}

void ASeparatorFogArea::RebuildBounds()
{
	using namespace SeparatorFogAreaPrivate;
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
	UKismetProceduralMeshLibrary::GenerateBoxMesh(FogAreaMath::BoundsHalfExtent(GetScaledShape()), Vertices, Triangles, Normals, UVs, Tangents);
	// Only the far faces are drawn, so the clouds still show with the camera inside the box.
	for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3) Swap(Triangles[Index + 1], Triangles[Index + 2]);
	const FQuat Rotation = GetActorQuat();
	for (FVector& Vertex : Vertices) Vertex = Rotation.RotateVector(Vertex);
	BoundsMesh->CreateMeshSection(0, Vertices, Triangles, TArray<FVector>(), TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	BoundsMesh->SetTranslucentSortPriority(BaseSortPriority + FMath::Clamp(DrawOrder, -MaxDrawOrder, MaxDrawOrder));

	UMaterialInterface* Parent = AreaMaterial.LoadSynchronous();
	if (!Parent || !IsMadeFromFogAreaMaterial(*Parent))
	{
		// Without the fog material the bounds box would draw as a solid box with the engine's default material.
		Material = nullptr;
		BoundsMesh->SetVisibility(false);
		if (!bWarnedAboutMaterial)
		{
			UE_LOG(LogSeparatorFogArea, Warning, TEXT("%s: Area Material %s; the area is hidden. Pick a material instance made from M_FogArea, such as MI_FogArea_Default."),
				*GetActorNameOrLabel(), Parent ? *FString::Printf(TEXT("%s is not made from M_FogArea"), *Parent->GetName()) : TEXT("is empty"));
			bWarnedAboutMaterial = true;
		}
		return;
	}
	bWarnedAboutMaterial = false;
	if (!Material || Material->Parent != Parent) Material = UMaterialInstanceDynamic::Create(Parent, this, NAME_None);
	Material->SetFlags(RF_Transient);
	BoundsMesh->SetMaterial(0, Material);
}

void ASeparatorFogArea::PushPlacementParameters()
{
	using namespace SeparatorFogAreaPrivate;
	UWorld* World = GetWorld();
	if (!Material || !World) return;
	const FFogAreaFlow& FlowSettings = GetLook().Flow;
	USeparatorFogFlowSubsystem* Flow = World->GetSubsystem<USeparatorFogFlowSubsystem>();
	const FogAreaMath::FShape Scaled = GetScaledShape();
	const FVector Origin = GetActorLocation();
	const FQuat Rotation = GetActorQuat();
	const TStaticArray<FVector, 2> Stars = NearestStars(*World, Origin);

	float DensityPerCm = 1.f;
	Material->GetScalarParameterValue(FogAreaMaterialContract::DensityPerCm, DensityPerCm);
	BoundsMesh->SetVisibility(DensityPerCm > 0.f);
	// A Blueprint editor's preview world has no world subsystems: the area is drawn there without noise and flow.
	if (Flow)
	{
		Material->SetTextureParameterValue(FogAreaMaterialContract::Noise, Flow->GetNoiseTexture());
		Material->SetTextureParameterValue(FogAreaMaterialContract::Flow, Flow->GetFlowTexture());
		// In a game world the flow subsystem does this every frame, after it moves the grid.
		if (!World->IsGameWorld()) PushShipParameters();
	}
	using FogAreaMaterialContract::NoiseCells;
	Material->SetVectorParameterValue(FogAreaMaterialContract::FlowSettings, Pack(FlowSettings.PushDistanceCm, FlowSettings.RimPile));
	Material->SetVectorParameterValue(FogAreaMaterialContract::FlowSwirl,
		Pack(FlowSettings.SwirlDistanceCm, 1.0 / (NoiseCells * FlowSettings.SwirlSizeCm), FlowSettings.SwirlSpeedPerS / NoiseCells));
	Material->SetVectorParameterValue(FogAreaMaterialContract::ExtentShape, Pack(Scaled.ExtentCm, double(Shape)));
	Material->SetVectorParameterValue(FogAreaMaterialContract::OriginSeed, Pack(Origin, Seed));
	Material->SetVectorParameterValue(FogAreaMaterialContract::AxisXRing, Pack(Rotation.GetAxisX(), Scaled.RingRadiusCm));
	Material->SetVectorParameterValue(FogAreaMaterialContract::AxisYTube, Pack(Rotation.GetAxisY(), Scaled.TubeRadiusCm));
	Material->SetScalarParameterValue(FogAreaMaterialContract::EdgeFadeCm, FMath::Max(EdgeFadeCm, 1.f));
	Material->SetVectorParameterValue(FogAreaMaterialContract::StarA, Pack(Stars[0] - Origin));
	Material->SetVectorParameterValue(FogAreaMaterialContract::StarB, Pack(Stars[1] - Origin));
}

void ASeparatorFogArea::PushSkyTintedColours()
{
	if (!Material) return;
	// Read from the parent: the area's own material already holds the tinted colours of the previous push.
	const UMaterialInterface& Instance = *Material->Parent;
	float TintAmount = 0.f;
	FLinearColor CoreColor, EdgeColor, EdgeColorB;
	Instance.GetScalarParameterValue(FogAreaMaterialContract::SkyTintAmount, TintAmount);
	Instance.GetVectorParameterValue(FogAreaMaterialContract::CoreColor, CoreColor);
	Instance.GetVectorParameterValue(FogAreaMaterialContract::EdgeColor, EdgeColor);
	Instance.GetVectorParameterValue(FogAreaMaterialContract::EdgeColorB, EdgeColorB);

	const TStaticArray<FLinearColor, 2> Hues = SeparatorFogAreaPrivate::SkyHues(*GetWorld(), GetActorLocation());
	const float Amount = FMath::Clamp(TintAmount, 0.f, 1.f);
	const FLinearColor Tint = FMath::Lerp(FLinearColor::White, Hues[0], Amount);
	const FLinearColor TintB = FMath::Lerp(FLinearColor::White, Hues[1], Amount);
	// Each rim colour takes the hue of one of the two nearest skies; the core takes both.
	Material->SetVectorParameterValue(FogAreaMaterialContract::EdgeColor, EdgeColor * Tint);
	Material->SetVectorParameterValue(FogAreaMaterialContract::EdgeColorB, EdgeColorB * TintB);
	Material->SetVectorParameterValue(FogAreaMaterialContract::CoreColor, CoreColor * (0.5f * (Tint + TintB)));
}

void ASeparatorFogArea::PushShipParameters()
{
	using namespace SeparatorFogAreaPrivate;
	const USeparatorFogFlowSubsystem* Flow = GetWorld()->GetSubsystem<USeparatorFogFlowSubsystem>();
	if (!Material || !Flow) return;
	const FFogAreaShipLight& Light = GetLook().ShipLight;
	const FVector Origin = GetActorLocation();
	const bool bLit = bShipsClearFog && Flow->HasShip();
	Material->SetVectorParameterValue(FogAreaMaterialContract::FlowWindow, Pack(Flow->GetFlowOrigin() - Origin, bShipsClearFog && Flow->IsFlowDisturbed() ? 1.0 : 0.0));
	Material->SetVectorParameterValue(FogAreaMaterialContract::ShipLight, Pack(Flow->GetShipPosition() - Origin, Light.RangeCm));
	Material->SetVectorParameterValue(FogAreaMaterialContract::ShipLightAim, Pack(Flow->GetShipForward(), Light.ForwardFocus));
	Material->SetVectorParameterValue(FogAreaMaterialContract::ShipLightColor, Light.Color * (bLit ? Light.Intensity : 0.f));

	float NearSteps = 0.f;
	Material->Parent->GetScalarParameterValue(FogAreaMaterialContract::MaxSteps, NearSteps);
	const FFogAreaQuality& Quality = GetLook().Quality;
	const FVector ShipLocal = GetActorQuat().UnrotateVector(Flow->GetShipPosition() - Origin);
	const double ShipOutsideCm = Flow->HasShip() ? FogAreaMath::SignedDistance(GetScaledShape(), ShipLocal) : 0.0;
	Material->SetScalarParameterValue(FogAreaMaterialContract::MaxSteps,
		FogAreaMath::StepsAtDistance(NearSteps, Quality.FarMaxSteps, ShipOutsideCm, Quality.FarStepsFromCm));
}

void ASeparatorFogArea::PushExpresswayParameters()
{
	using namespace SeparatorFogAreaPrivate;
	using FogAreaMaterialContract::MaxCorridors;
	if (!Material) return;
	const FFogAreaFlow& Settings = GetLook().Flow;
	TArray<FogAreaMath::FCorridor> Corridors;
	if (bExpresswaysClearFog)
	{
		for (const ASKKBExpressway* Expressway : TActorRange<ASKKBExpressway>(GetWorld()))
		{
			const SKKBExpresswayMath::FShape Ride = Expressway->GetShape();
			FogAreaMath::FCorridor& Corridor = Corridors.AddDefaulted_GetRef();
			Corridor.StartCm = Ride.GateACm;
			Corridor.EndCm = Ride.GateBCm;
			Corridor.TubeRadiusCm = Ride.TubeRadiusCm;
			Corridor.GateRadiusCm = Ride.GateRadiusCm;
			Corridor.FunnelCm = SKKBExpresswayMath::FunnelCm(Ride);
			Corridor.FlarePower = SKKBExpresswayLook::LookFlarePower(Expressway->TunnelFunnelFlare);
		}
	}
	const FVector Origin = GetActorLocation();
	// The ragged margin can end this far out, and the rim follows it.
	const double ReachCm = Settings.ExpresswayClearMarginCm * (1.0 + Settings.ExpresswayEdgeRagged) + Settings.ExpresswayEdgeSoftnessCm;
	TArray<FogAreaMath::FCorridor> Through = FogAreaMath::CorridorsThroughArea(GetScaledShape(), Origin, GetActorQuat(), Corridors, ReachCm);
	if (Through.Num() > MaxCorridors && Through.Num() != LastWarnedCorridorCount)
	{
		UE_LOG(LogSeparatorFogArea, Warning, TEXT("%s: %d expressways cross this fog area; only the %d nearest its centre clear the clouds."),
			*GetActorNameOrLabel(), Through.Num(), MaxCorridors);
	}
	LastWarnedCorridorCount = Through.Num();
	Through.SetNum(FMath::Min(Through.Num(), MaxCorridors));

	for (int32 Index = 0; Index < MaxCorridors; ++Index)
	{
		const bool bInUse = Through.IsValidIndex(Index);
		const FogAreaMath::FCorridor Corridor = bInUse ? Through[Index] : FogAreaMath::FCorridor();
		Material->SetVectorParameterValue(FogAreaMaterialContract::CorridorStart[Index], Pack(Corridor.StartCm - Origin, Corridor.TubeRadiusCm));
		Material->SetVectorParameterValue(FogAreaMaterialContract::CorridorEnd[Index], Pack(Corridor.EndCm - Origin, Corridor.GateRadiusCm));
		Material->SetVectorParameterValue(FogAreaMaterialContract::CorridorFunnel[Index], Pack(Corridor.FunnelCm, Corridor.FlarePower, bInUse ? 1.0 : 0.0));
	}
	Material->SetVectorParameterValue(FogAreaMaterialContract::CorridorClear,
		Pack(Settings.ExpresswayClearMarginCm, Settings.ExpresswayEdgeSoftnessCm, Settings.ExpresswayRimPile, Settings.ExpresswayEdgeRagged));
}

#if WITH_EDITOR
void ASeparatorFogArea::UpdateOverlappingAreas()
{
	const FogAreaMath::FShape Scaled = GetScaledShape();
	TArray<TObjectPtr<ASeparatorFogArea>> Found;
	for (ASeparatorFogArea* Other : TActorRange<ASeparatorFogArea>(GetWorld()))
	{
		if (Other != this && FogAreaMath::BoundsOverlap(Scaled, GetActorLocation(), GetActorQuat(), Other->GetScaledShape(), Other->GetActorLocation(), Other->GetActorQuat()))
		{
			Found.Add(Other);
		}
	}
	if (!Found.IsEmpty() && Found != OverlappingAreas)
	{
		const FString Names = FString::JoinBy(Found, TEXT(", "), [](const ASeparatorFogArea* Area) { return Area->GetActorNameOrLabel(); });
		UE_LOG(LogSeparatorFogArea, Warning, TEXT("%s overlaps %s: where fog areas overlap, their clouds add up. Move or resize them, or give them different Seeds."),
			*GetActorNameOrLabel(), *Names);
	}
	OverlappingAreas = MoveTemp(Found);
}

void ASeparatorFogArea::DrawShapeOutline(const FColor& Colour) const
{
	using SeparatorFogAreaPrivate::DrawEllipse;
	const UWorld* World = GetWorld();
	const FogAreaMath::FShape Scaled = GetScaledShape();
	const FVector Centre = GetActorLocation();
	const FQuat Rotation = GetActorQuat();
	const FVector X = Rotation.GetAxisX();
	const FVector Y = Rotation.GetAxisY();
	const FVector Z = Rotation.GetAxisZ();
	switch (Shape)
	{
	case EFogAreaShape::Box:
		DrawDebugBox(World, Centre, Scaled.ExtentCm, Rotation, Colour);
		break;
	case EFogAreaShape::Sphere:
		DrawEllipse(World, Centre, X * Scaled.ExtentCm.X, Y * Scaled.ExtentCm.Y, Colour);
		DrawEllipse(World, Centre, X * Scaled.ExtentCm.X, Z * Scaled.ExtentCm.Z, Colour);
		DrawEllipse(World, Centre, Y * Scaled.ExtentCm.Y, Z * Scaled.ExtentCm.Z, Colour);
		break;
	case EFogAreaShape::Donut:
		for (const double Radius : { Scaled.RingRadiusCm - Scaled.TubeRadiusCm, Scaled.RingRadiusCm + Scaled.TubeRadiusCm })
		{
			DrawEllipse(World, Centre, X * Radius, Y * Radius, Colour);
		}
		for (const double Side : { -1.0, 1.0 })
		{
			DrawEllipse(World, Centre + Z * (Side * Scaled.TubeRadiusCm), X * Scaled.RingRadiusCm, Y * Scaled.RingRadiusCm, Colour);
			DrawEllipse(World, Centre + X * (Side * Scaled.RingRadiusCm), X * Scaled.TubeRadiusCm, Z * Scaled.TubeRadiusCm, Colour);
			DrawEllipse(World, Centre + Y * (Side * Scaled.RingRadiusCm), Y * Scaled.TubeRadiusCm, Z * Scaled.TubeRadiusCm, Colour);
		}
		break;
	}
}
#endif

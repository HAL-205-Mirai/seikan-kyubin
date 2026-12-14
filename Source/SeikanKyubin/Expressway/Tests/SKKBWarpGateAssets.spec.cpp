#include "Misc/AutomationTest.h"

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Expressway/ExpresswayLook.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraRendererProperties.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshResources.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** The folder _tools\StarGate\t3\import_warp_gate.py writes the gate's assets to (Global Constraints). */
	const TCHAR* const GGateAssetDirectory = TEXT("/Game/Expressway/Gate");

	/** Loads one of the gate's assets by name; a missing asset fails the test that asked for it. */
	template <typename AssetType>
	AssetType* LoadGateAsset(const TCHAR* AssetName, FAutomationTestBase& Test)
	{
		const FString Path = FString::Printf(TEXT("%s/%s.%s"), GGateAssetDirectory, AssetName, AssetName);
		AssetType* Asset = LoadObject<AssetType>(nullptr, *Path);
		Test.TestNotNull(*FString::Printf(
			TEXT("%s loads (run _tools\\StarGate\\t3\\import_warp_gate.py)"), AssetName), Asset);
		return Asset;
	}

	/** True when the material exposes a parameter with the given name. */
	bool HasMaterialParameter(const TArray<FMaterialParameterInfo>& ParameterInfos, const TCHAR* ParameterName)
	{
		for (const FMaterialParameterInfo& ParameterInfo : ParameterInfos)
		{
			if (ParameterInfo.Name == FName(ParameterName))
			{
				return true;
			}
		}
		return false;
	}

	/** The simple collision shapes a static mesh carries, across all the aggregate arrays. */
	int32 CountSimpleCollisionShapes(const UStaticMesh* Mesh)
	{
		const UBodySetup* BodySetup = Mesh ? Mesh->GetBodySetup() : nullptr;
		if (!BodySetup)
		{
			return 0;
		}
		const FKAggregateGeom& Aggregate = BodySetup->AggGeom;
		return Aggregate.SphereElems.Num() + Aggregate.BoxElems.Num() + Aggregate.ConvexElems.Num()
			+ Aggregate.SphylElems.Num() + Aggregate.TaperedCapsuleElems.Num();
	}
}

BEGIN_DEFINE_SPEC(FWarpGateAssetsSpec, "SKKB.Expressway.Assets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FWarpGateAssetsSpec)

void FWarpGateAssetsSpec::Define()
{
	It("ships the warp gate meshes with the measured bounds", [this]()
	{
		// The bounds measured from the glbs (usage note 2026-11-17 section 5, Global Constraints): the mesh's local
		// box, origin at the part's pivot. The centimetre of slack covers the float round-trip through the importer.
		struct FMeshBounds
		{
			const TCHAR* AssetName;
			FVector Min;
			FVector Max;
		};
		static const FMeshBounds Meshes[] =
		{
			{ TEXT("SM_SKKBWarpGateRing"), FVector(-517.5, -78.0, -458.2), FVector(517.5, 149.0, 513.2) },
			{ TEXT("SM_SKKBWarpGateDishYaw"), FVector(-15.0, -8.5, -3.0), FVector(15.0, 8.5, 20.0) },
			{ TEXT("SM_SKKBWarpGateDishTilt"), FVector(-50.8, -34.1, -50.8), FVector(50.8, 28.9, 50.8) },
		};

		for (const FMeshBounds& Row : Meshes)
		{
			UStaticMesh* Mesh = LoadGateAsset<UStaticMesh>(Row.AssetName, *this);
			if (!Mesh)
			{
				continue;
			}
			const FBox Bounds = Mesh->GetBoundingBox();
			TestEqual(*FString::Printf(TEXT("%s min X, cm"), Row.AssetName), Bounds.Min.X, Row.Min.X, 1.0);
			TestEqual(*FString::Printf(TEXT("%s min Y, cm"), Row.AssetName), Bounds.Min.Y, Row.Min.Y, 1.0);
			TestEqual(*FString::Printf(TEXT("%s min Z, cm"), Row.AssetName), Bounds.Min.Z, Row.Min.Z, 1.0);
			TestEqual(*FString::Printf(TEXT("%s max X, cm"), Row.AssetName), Bounds.Max.X, Row.Max.X, 1.0);
			TestEqual(*FString::Printf(TEXT("%s max Y, cm"), Row.AssetName), Bounds.Max.Y, Row.Max.Y, 1.0);
			TestEqual(*FString::Printf(TEXT("%s max Z, cm"), Row.AssetName), Bounds.Max.Z, Row.Max.Z, 1.0);
		}
	});

#if WITH_EDITOR
	It("opens 368 cm across with its lamps on the front", [this]()
	{
		// The two numbers the gate's placement depends on, read from the ring's LOD0 rather than its bounds: the
		// smallest XZ radius is the opening WarpGateTransform divides GateRadiusCm by, and the status lamps (slot 2)
		// must sit on the +Y side, the front the placement points away from the tunnel. Render data is editor-only.
		UStaticMesh* Ring = LoadGateAsset<UStaticMesh>(TEXT("SM_SKKBWarpGateRing"), *this);
		if (!Ring)
		{
			return;
		}
		const FStaticMeshRenderData* RenderData = Ring->GetRenderData();
		if (!TestNotNull(TEXT("the ring's render data"), RenderData)
			|| !TestTrue(TEXT("the ring has an LOD0"), RenderData->LODResources.Num() > 0))
		{
			return;
		}
		const FStaticMeshLODResources& Lod = RenderData->LODResources[0];
		const FPositionVertexBuffer& Positions = Lod.VertexBuffers.PositionVertexBuffer;
		if (!TestTrue(TEXT("LOD0 has vertex positions"), Positions.GetNumVertices() > 0))
		{
			return;
		}

		// The smallest distance from the ring's local axis: the ring's inner edge, nominal 368 cm (usage note
		// section 5). The 1 cm of slack covers the float round-trip through the importer, as the bounds test does.
		double MinRadiusCm = TNumericLimits<double>::Max();
		for (uint32 VertexIndex = 0; VertexIndex < Positions.GetNumVertices(); ++VertexIndex)
		{
			const FVector3f Position = Positions.VertexPosition(VertexIndex);
			MinRadiusCm = FMath::Min(MinRadiusCm, FMath::Sqrt(
				static_cast<double>(Position.X) * Position.X + static_cast<double>(Position.Z) * Position.Z));
		}
		TestEqual(TEXT("the ring's smallest XZ radius, cm"), MinRadiusCm,
			SKKBExpresswayLook::WarpGateInnerRadiusCm, 1.0);

		// The lamp slot's triangles: their vertices' centroid must lie on the front (+Y) side.
		const FStaticMeshSection* LampSection = nullptr;
		for (const FStaticMeshSection& Section : Lod.Sections)
		{
			if (Section.MaterialIndex == 2)
			{
				LampSection = &Section;
				break;
			}
		}
		if (!TestNotNull(TEXT("the lamp slot's section"), LampSection)
			|| !TestTrue(TEXT("the lamp section has triangles"), LampSection->NumTriangles > 0))
		{
			return;
		}
		double CentroidY = 0.0;
		uint32 CornerCount = 0;
		for (uint32 Triangle = 0; Triangle < LampSection->NumTriangles; ++Triangle)
		{
			for (uint32 Corner = 0; Corner < 3; ++Corner)
			{
				const uint32 VertexIndex =
					Lod.IndexBuffer.GetIndex(LampSection->FirstIndex + Triangle * 3 + Corner);
				CentroidY += static_cast<double>(Positions.VertexPosition(VertexIndex).Y);
				++CornerCount;
			}
		}
		TestTrue(TEXT("the lamp triangles' centroid is on the front (+Y) side"), CentroidY / CornerCount > 0.0);
	});

	It("measures the neon star's notch and tip radii against the funnel's constants", [this]()
	{
		// The funnel's gate ring is built from WarpGateStarTipRatio and the opening, so both must match the mesh.
		UStaticMesh* Star = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/FX/Fx_Boost/NeonStarGateHK/SM_NeonStarGateHK.SM_NeonStarGateHK"));
		if (!TestNotNull(TEXT("SM_NeonStarGateHK loads"), Star))
		{
			return;
		}
		const FStaticMeshRenderData* RenderData = Star->GetRenderData();
		if (!TestNotNull(TEXT("the star's render data"), RenderData)
			|| !TestTrue(TEXT("the star has an LOD0"), RenderData->LODResources.Num() > 0))
		{
			return;
		}
		const FPositionVertexBuffer& Positions = RenderData->LODResources[0].VertexBuffers.PositionVertexBuffer;
		if (!TestTrue(TEXT("LOD0 has vertex positions"), Positions.GetNumVertices() > 0))
		{
			return;
		}

		// The notch is the smallest XZ radius of any vertex; a tip's inner radius is the smallest XZ radius among the
		// vertices within 1.5 degrees of that tip's direction (90 degrees + 72 per tip, from +X toward +Z).
		constexpr double TipWindowDegrees = 1.5;
		double NotchCm = TNumericLimits<double>::Max();
		double TipRadiiCm[5];
		for (double& TipRadiusCm : TipRadiiCm)
		{
			TipRadiusCm = TNumericLimits<double>::Max();
		}
		for (uint32 VertexIndex = 0; VertexIndex < Positions.GetNumVertices(); ++VertexIndex)
		{
			const FVector3f Position = Positions.VertexPosition(VertexIndex);
			const double RadiusCm = FMath::Sqrt(
				static_cast<double>(Position.X) * Position.X + static_cast<double>(Position.Z) * Position.Z);
			NotchCm = FMath::Min(NotchCm, RadiusCm);
			const double AngleDegrees = FMath::RadiansToDegrees(FMath::Atan2(Position.Z, Position.X));
			for (int32 Tip = 0; Tip < 5; ++Tip)
			{
				const double OffsetDegrees = FMath::Abs(FMath::FindDeltaAngleDegrees(90.0 + 72.0 * Tip, AngleDegrees));
				if (OffsetDegrees <= TipWindowDegrees)
				{
					TipRadiiCm[Tip] = FMath::Min(TipRadiiCm[Tip], RadiusCm);
				}
			}
		}

		double TipSumCm = 0.0;
		for (int32 Tip = 0; Tip < 5; ++Tip)
		{
			if (!TestTrue(*FString::Printf(TEXT("tip %d has vertices in its direction"), Tip),
				TipRadiiCm[Tip] < TNumericLimits<double>::Max()))
			{
				return;
			}
			TipSumCm += TipRadiiCm[Tip];
		}
		TestEqual(TEXT("the notch radius, cm"), NotchCm, 371.41, 1.0);
		TestEqual(TEXT("the average tip radius over the notch radius"), (TipSumCm / 5.0) / NotchCm,
			SKKBExpresswayLook::WarpGateStarTipRatio, SKKBExpresswayLook::WarpGateStarTipRatio * 0.03);
	});
#endif // WITH_EDITOR

	It("gives the ring three slots with the gate materials", [this]()
	{
		// The glow slots are the polyfork ring's own split (usage note section 4), in the glb's order. The slot names
		// stay as imported, so the ring in the content browser still reads like the glb.
		UStaticMesh* Ring = LoadGateAsset<UStaticMesh>(TEXT("SM_SKKBWarpGateRing"), *this);
		if (!Ring)
		{
			return;
		}
		const TArray<FStaticMaterial>& Slots = Ring->GetStaticMaterials();
		if (!TestEqual(TEXT("three material slots"), Slots.Num(), 3))
		{
			return;
		}
		const TCHAR* const SlotNames[] =
		{
			TEXT("M_PolyforkVertexColor"), TEXT("M_GateEnergy"), TEXT("M_GateLamp"),
		};
		const TCHAR* const MaterialNames[] =
		{
			TEXT("M_SKKBGateVertexColor"), TEXT("MI_SKKBGateEnergy"), TEXT("MI_SKKBGateLamp"),
		};
		for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
		{
			TestEqualSensitive(*FString::Printf(TEXT("slot %d's name"), SlotIndex),
				Slots[SlotIndex].MaterialSlotName.ToString(), FString(SlotNames[SlotIndex]));
			UMaterialInterface* Material = Slots[SlotIndex].MaterialInterface.Get();
			if (TestNotNull(*FString::Printf(TEXT("slot %d's material"), SlotIndex), Material))
			{
				const FString ExpectedPath = FString::Printf(
					TEXT("%s/%s.%s"), GGateAssetDirectory, MaterialNames[SlotIndex], MaterialNames[SlotIndex]);
				TestEqualSensitive(*FString::Printf(TEXT("slot %d is %s"), SlotIndex, MaterialNames[SlotIndex]),
					Material->GetPathName(), ExpectedPath);
			}
		}
	});

	It("places the dish sockets", [this]()
	{
		// The two pivots the radar assembly hangs from (usage note section 5): the yaw turntable sits on the ring's
		// top, the tilt axis in the turntable's centre.
		struct FSockets
		{
			const TCHAR* AssetName;
			const TCHAR* SocketName;
			FVector Location;
		};
		static const FSockets Rows[] =
		{
			{ TEXT("SM_SKKBWarpGateRing"), TEXT("DishYaw"), FVector(0.0, 0.0, 513.21) },
			{ TEXT("SM_SKKBWarpGateDishYaw"), TEXT("DishTilt"), FVector(0.0, 0.0, 18.0) },
		};

		for (const FSockets& Row : Rows)
		{
			UStaticMesh* Mesh = LoadGateAsset<UStaticMesh>(Row.AssetName, *this);
			if (!Mesh)
			{
				continue;
			}
			const UStaticMeshSocket* Socket = Mesh->FindSocket(Row.SocketName);
			if (!TestNotNull(*FString::Printf(TEXT("%s's %s socket"), Row.AssetName, Row.SocketName), Socket))
			{
				continue;
			}
			TestEqual(*FString::Printf(TEXT("%s's %s socket X, cm"), Row.AssetName, Row.SocketName),
				Socket->RelativeLocation.X, Row.Location.X, 0.01);
			TestEqual(*FString::Printf(TEXT("%s's %s socket Y, cm"), Row.AssetName, Row.SocketName),
				Socket->RelativeLocation.Y, Row.Location.Y, 0.01);
			TestEqual(*FString::Printf(TEXT("%s's %s socket Z, cm"), Row.AssetName, Row.SocketName),
				Socket->RelativeLocation.Z, Row.Location.Z, 0.01);
		}
	});

	It("gives the gate meshes no collision", [this]()
	{
		// Ships pass through the ring body (design section 5.1): the glb carries no collision and the importer
		// removes what Interchange generates.
		static const TCHAR* const MeshNames[] =
		{
			TEXT("SM_SKKBWarpGateRing"),
			TEXT("SM_SKKBWarpGateDishYaw"),
			TEXT("SM_SKKBWarpGateDishTilt"),
		};
		for (const TCHAR* MeshName : MeshNames)
		{
			UStaticMesh* Mesh = LoadGateAsset<UStaticMesh>(MeshName, *this);
			if (!Mesh)
			{
				continue;
			}
			TestEqual(*FString::Printf(TEXT("%s has no simple collision"), MeshName),
				CountSimpleCollisionShapes(Mesh), 0);
		}
	});

#if WITH_EDITOR
	It("keeps the gate meshes off Nanite", [this]()
	{
		// The gate is a small hand-built mesh like the rest of Content/Expressway; Nanite is unnecessary and the
		// glow material does not carry the Nanite flag. GetNaniteSettings is editor-only, and this spec runs there.
		static const TCHAR* const MeshNames[] =
		{
			TEXT("SM_SKKBWarpGateRing"),
			TEXT("SM_SKKBWarpGateDishYaw"),
			TEXT("SM_SKKBWarpGateDishTilt"),
		};
		for (const TCHAR* MeshName : MeshNames)
		{
			UStaticMesh* Mesh = LoadGateAsset<UStaticMesh>(MeshName, *this);
			if (!Mesh)
			{
				continue;
			}
			TestFalse(*FString::Printf(TEXT("%s has Nanite off"), MeshName), Mesh->GetNaniteSettings().bEnabled);
		}
	});
#endif // WITH_EDITOR

	It("sets the glow parameters", [this]()
	{
		// The night colours from the Polyfork generator (linear; Global Constraints) and the plan's preview
		// intensities. Each instance takes them from its parent's Color and Intensity parameters.
		struct FGlowInstance
		{
			const TCHAR* AssetName;
			FLinearColor Color;
			float Intensity;
		};
		static const FGlowInstance Instances[] =
		{
			{ TEXT("MI_SKKBGateEnergy"), FLinearColor(0.0685f, 0.6584f, 0.6584f, 1.0f), 2.0f },
			{ TEXT("MI_SKKBGateLamp"), FLinearColor(1.0f, 0.4793f, 0.0685f, 1.0f), 1.6f },
		};
		UMaterial* GlowParent = LoadGateAsset<UMaterial>(TEXT("M_SKKBGateGlow"), *this);
		UMaterial* VertexColorParent = LoadGateAsset<UMaterial>(TEXT("M_SKKBGateVertexColor"), *this);
		// Both parent materials blend opaque: the glow rides the emissive, and the vertex-colour material the base
		// colour. A translucent or masked parent would change how the ring body reads.
		if (GlowParent)
		{
			TestTrue(TEXT("M_SKKBGateGlow is opaque"), GlowParent->GetBlendMode() == BLEND_Opaque);
		}
		if (VertexColorParent)
		{
			TestTrue(TEXT("M_SKKBGateVertexColor is opaque"), VertexColorParent->GetBlendMode() == BLEND_Opaque);
		}
		for (const FGlowInstance& Row : Instances)
		{
			UMaterialInstanceConstant* Instance = LoadGateAsset<UMaterialInstanceConstant>(Row.AssetName, *this);
			if (!Instance)
			{
				continue;
			}
			if (GlowParent)
			{
				TestTrue(*FString::Printf(TEXT("%s's parent is M_SKKBGateGlow"), Row.AssetName),
					Instance->GetMaterial() == GlowParent);
			}
			FLinearColor Color;
			if (TestTrue(*FString::Printf(TEXT("%s sets Color"), Row.AssetName),
				Instance->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Color")), Color)))
			{
				TestEqual(*FString::Printf(TEXT("%s's Color R"), Row.AssetName), Color.R, Row.Color.R, 1.0e-3f);
				TestEqual(*FString::Printf(TEXT("%s's Color G"), Row.AssetName), Color.G, Row.Color.G, 1.0e-3f);
				TestEqual(*FString::Printf(TEXT("%s's Color B"), Row.AssetName), Color.B, Row.Color.B, 1.0e-3f);
				TestEqual(*FString::Printf(TEXT("%s's Color A"), Row.AssetName), Color.A, Row.Color.A, 1.0e-3f);
			}
			float Intensity = 0.0f;
			if (TestTrue(*FString::Printf(TEXT("%s sets Intensity"), Row.AssetName),
				Instance->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Intensity")), Intensity)))
			{
				TestEqual(*FString::Printf(TEXT("%s's Intensity"), Row.AssetName), Intensity, Row.Intensity, 1.0e-4f);
			}
			// The energy MI expects 2.0, which is also M_SKKBGateGlow's parent default, so the value above cannot tell
			// an override from the inherited default: the instance must carry its own Intensity override (the import
			// script's scalar_parameter_values).
			bool bHasIntensityOverride = false;
			for (const FScalarParameterValue& ScalarValue : Instance->ScalarParameterValues)
			{
				if (ScalarValue.ParameterInfo.Name == FName(TEXT("Intensity")))
				{
					bHasIntensityOverride = true;
					TestEqual(*FString::Printf(TEXT("%s's own Intensity override"), Row.AssetName),
						ScalarValue.ParameterValue, Row.Intensity, 1.0e-4f);
				}
			}
			TestTrue(*FString::Printf(TEXT("%s overrides Intensity itself"), Row.AssetName), bHasIntensityOverride);
		}

		if (!GlowParent)
		{
			return;
		}
		// GetAll*ParameterInfo appends, so each parameter type gets its own arrays.
		TArray<FMaterialParameterInfo> VectorParameterInfos;
		TArray<FGuid> VectorParameterIds;
		GlowParent->GetAllVectorParameterInfo(VectorParameterInfos, VectorParameterIds);
		TestTrue(TEXT("M_SKKBGateGlow exposes Color"),
			HasMaterialParameter(VectorParameterInfos, TEXT("Color")));
		TArray<FMaterialParameterInfo> ScalarParameterInfos;
		TArray<FGuid> ScalarParameterIds;
		GlowParent->GetAllScalarParameterInfo(ScalarParameterInfos, ScalarParameterIds);
		TestTrue(TEXT("M_SKKBGateGlow exposes Intensity"),
			HasMaterialParameter(ScalarParameterInfos, TEXT("Intensity")));
		TestTrue(TEXT("M_SKKBGateGlow exposes PulseAmount"),
			HasMaterialParameter(ScalarParameterInfos, TEXT("PulseAmount")));
		TestTrue(TEXT("M_SKKBGateGlow exposes PulseHz"),
			HasMaterialParameter(ScalarParameterInfos, TEXT("PulseHz")));

		struct FGlowDefault
		{
			const TCHAR* ParameterName;
			float Value;
		};
		static const FGlowDefault GlowDefaults[] =
		{
			{ TEXT("Intensity"), 2.0f },
			{ TEXT("PulseAmount"), 0.25f },
			{ TEXT("PulseHz"), 0.5f },
		};
		for (const FGlowDefault& Row : GlowDefaults)
		{
			float Value = 0.0f;
			if (TestTrue(*FString::Printf(TEXT("M_SKKBGateGlow's %s has a default"), Row.ParameterName),
				GlowParent->GetScalarParameterValue(FHashedMaterialParameterInfo(Row.ParameterName), Value)))
			{
				TestEqual(*FString::Printf(TEXT("M_SKKBGateGlow's %s default"), Row.ParameterName),
					Value, Row.Value, 1.0e-4f);
			}
		}
	});

	It("makes the tunnel wall unlit, translucent and two-sided with its parameters", [this]()
	{
		// The tunnel wall's material: its pattern is computed in the material from the world position, so the actor
		// only feeds its parameters. _tools\StarGate\t5\make_tunnel_wall.py builds it.
		UMaterial* TunnelWall = LoadObject<UMaterial>(nullptr,
			TEXT("/Game/Expressway/Tunnel/M_SKKBTunnelWall.M_SKKBTunnelWall"));
		if (!TestNotNull(TEXT("M_SKKBTunnelWall loads (run _tools\\StarGate\\t5\\make_tunnel_wall.py)"), TunnelWall))
		{
			return;
		}
		TestTrue(TEXT("M_SKKBTunnelWall is unlit"), TunnelWall->GetShadingModels().HasShadingModel(MSM_Unlit));
		TestTrue(TEXT("M_SKKBTunnelWall is translucent"), TunnelWall->GetBlendMode() == BLEND_Translucent);
		TestTrue(TEXT("M_SKKBTunnelWall is two-sided"), TunnelWall->IsTwoSided());

		// The five vectors and five scalars the MID feeds. GetAll*ParameterInfo appends, so each type gets its own arrays.
		TArray<FMaterialParameterInfo> VectorParameterInfos;
		TArray<FGuid> VectorParameterIds;
		TunnelWall->GetAllVectorParameterInfo(VectorParameterInfos, VectorParameterIds);
		for (const TCHAR* ParameterName : { TEXT("GateACm"), TEXT("AxisDir"), TEXT("SideDir"), TEXT("ColorA"),
			TEXT("ColorB") })
		{
			TestTrue(*FString::Printf(TEXT("M_SKKBTunnelWall exposes the vector %s"), ParameterName),
				HasMaterialParameter(VectorParameterInfos, ParameterName));
		}
		TArray<FMaterialParameterInfo> ScalarParameterInfos;
		TArray<FGuid> ScalarParameterIds;
		TunnelWall->GetAllScalarParameterInfo(ScalarParameterInfos, ScalarParameterIds);
		for (const TCHAR* ParameterName : { TEXT("LengthM"), TEXT("Opacity"), TEXT("Glow"), TEXT("StreakDensity"),
			TEXT("SparkleDensity") })
		{
			TestTrue(*FString::Printf(TEXT("M_SKKBTunnelWall exposes the scalar %s"), ParameterName),
				HasMaterialParameter(ScalarParameterInfos, ParameterName));
		}

#if WITH_EDITOR
		// The wall renders through its emissive with the pattern's opacity; an unconnected input would fall back to the
		// material default (black / opaque) and the tunnel would read as a plain black tube.
		const FExpressionInput* EmissiveInput = TunnelWall->GetExpressionInputForProperty(MP_EmissiveColor);
		TestTrue(TEXT("M_SKKBTunnelWall wires its emissive"), EmissiveInput && EmissiveInput->Expression);
		const FExpressionInput* OpacityInput = TunnelWall->GetExpressionInputForProperty(MP_Opacity);
		TestTrue(TEXT("M_SKKBTunnelWall wires its opacity"), OpacityInput && OpacityInput->Expression);
#endif // WITH_EDITOR
	});

#if WITH_EDITOR
	It("renders the camera streaks with the streak material", [this]()
	{
		// The Niagara build script's two sprite renderers both wear M_SKKBTunnelStreak (t6/ns-spec.json). Without them
		// the camera layer draws nothing while every other spec, which only checks the user parameters, stays green.
		UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr,
			TEXT("/Game/Expressway/Tunnel/NS_SKKBTunnelStreaks.NS_SKKBTunnelStreaks"));
		if (!TestNotNull(TEXT("NS_SKKBTunnelStreaks loads (run _tools\\StarGate\\t6\\build_tunnel_streaks.py)"), System))
		{
			return;
		}
		UMaterial* StreakMaterial = LoadObject<UMaterial>(nullptr,
			TEXT("/Game/Expressway/Tunnel/M_SKKBTunnelStreak.M_SKKBTunnelStreak"));
		if (!TestNotNull(TEXT("M_SKKBTunnelStreak loads (run _tools\\StarGate\\t6\\_make_tunnel_streak_material.py)"),
			StreakMaterial))
		{
			return;
		}

		int32 SpriteRendererCount = 0;
		for (const FNiagaraEmitterHandle& EmitterHandle : System->GetEmitterHandles())
		{
			const FVersionedNiagaraEmitterData* EmitterData = EmitterHandle.GetEmitterData();
			if (!EmitterData)
			{
				continue;
			}
			for (const UNiagaraRendererProperties* Renderer : EmitterData->GetRenderers())
			{
				const UNiagaraSpriteRendererProperties* SpriteRenderer = Cast<UNiagaraSpriteRendererProperties>(Renderer);
				if (!SpriteRenderer)
				{
					continue;
				}
				++SpriteRendererCount;
				UMaterialInterface* Material = SpriteRenderer->Material;
				if (TestNotNull(*FString::Printf(TEXT("sprite renderer %d's material"), SpriteRendererCount), Material))
				{
					TestEqualSensitive(*FString::Printf(TEXT("sprite renderer %d wears M_SKKBTunnelStreak"),
						SpriteRendererCount), Material->GetPathName(),
						FString(TEXT("/Game/Expressway/Tunnel/M_SKKBTunnelStreak.M_SKKBTunnelStreak")));
				}
			}
		}
		TestEqual(TEXT("both emitters' sprite renderers"), SpriteRendererCount, 2);

		// The same flags the wall's test pins: the t6 material script makes the streaks unlit, additive and two-sided.
		TestTrue(TEXT("M_SKKBTunnelStreak is unlit"), StreakMaterial->GetShadingModels().HasShadingModel(MSM_Unlit));
		TestTrue(TEXT("M_SKKBTunnelStreak is additive"), StreakMaterial->GetBlendMode() == BLEND_Additive);
		TestTrue(TEXT("M_SKKBTunnelStreak is two-sided"), StreakMaterial->IsTwoSided());
	});
#endif // WITH_EDITOR
}

#endif // WITH_DEV_AUTOMATION_TESTS

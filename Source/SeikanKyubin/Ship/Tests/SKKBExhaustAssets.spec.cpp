#include "Misc/AutomationTest.h"

#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "Ship/SKKBExhaustFxParams.h"

#if WITH_EDITOR
#include "MeshDescription.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** The mote's material, which the motes system uses. */
	const TCHAR* const GSKKBExhaustAssetsSpecMoteMaterialPath =
		TEXT("/Game/FX/Exhaust/M_SKKBExhaustMote.M_SKKBExhaustMote");

	/** Loads an exhaust asset by the path the exhaust component will use, or null. */
	template <typename TAsset>
	TAsset* SKKBExhaustAssetsSpecLoad(const TCHAR* Path)
	{
		return LoadObject<TAsset>(nullptr, Path);
	}

	/** The cone haze's mesh and material, which the haze sprites (NS_SKKBExhaustHaze) replaced. */
	const TCHAR* const GSKKBExhaustAssetsSpecRetiredPackages[] = {
		TEXT("/Game/FX/Exhaust/SM_SKKBExhaustCone"),
		TEXT("/Game/FX/Exhaust/M_SKKBExhaustHeatHaze"),
	};

	/** The plume's parent material: both plume instances walk up to it. */
	const TCHAR* const GSKKBExhaustAssetsSpecPlumeParentPath =
		TEXT("/Game/FX/Exhaust/M_SKKBExhaustPlume.M_SKKBExhaustPlume");

	/** The palette the user chose in PIE, linear: the beam's white core, its cyan middle and its violet tail. */
	const FLinearColor GSKKBExhaustAssetsSpecPlumeWhite(1.f, 1.f, 1.f, 1.f);
	const FLinearColor GSKKBExhaustAssetsSpecPlumeCyan(0.25f, 0.75f, 1.f, 1.f);
	const FLinearColor GSKKBExhaustAssetsSpecPlumeViolet(0.45f, 0.15f, 1.f, 1.f);

	/** The colour breakpoints the user chose in PIE, as a share of the beam's length: where the cyan turns violet at
	 *  full thrust and at full burner. The parent and both instances hold the same two. */
	constexpr float GSKKBExhaustAssetsSpecMidEndCruise = 0.7f;
	constexpr float GSKKBExhaustAssetsSpecMidEndBurner = 0.45f;

	/** Every scalar M_SKKBExhaustPlume exposes. C++ writes only Intensity and Burner; MidEnd is computed inside. */
	const TCHAR* const GSKKBExhaustAssetsSpecPlumeScalars[] = {
		TEXT("Intensity"), TEXT("EdgePower"), TEXT("CoreEnd"), TEXT("MidEndCruise"), TEXT("MidEndBurner"),
		TEXT("Burner"), TEXT("CoreBoost"), TEXT("FadePower"), TEXT("CenterWhite"), TEXT("CenterPower"),
		TEXT("WhiteLen"), TEXT("FlowAmount"), TEXT("NozzleFade"), TEXT("Profile"),
	};

	/** The colours M_SKKBExhaustPlume exposes. */
	const TCHAR* const GSKKBExhaustAssetsSpecPlumeVectors[] = {
		TEXT("CoreColor"), TEXT("MidColor"), TEXT("TailColor"),
	};

	/** A scalar an instance overrides, and the value it must hold. */
	struct FSKKBExhaustAssetsSpecPlumeScalar
	{
		const TCHAR* Name;
		float Value;
	};

	/** A colour an instance overrides, and the value it must hold. */
	struct FSKKBExhaustAssetsSpecPlumeVector
	{
		const TCHAR* Name;
		FLinearColor Value;
	};

	/** True when the material exposes a scalar parameter with that name. */
	bool SKKBExhaustAssetsSpecHasScalar(const UMaterialInterface* Material, const FName Name)
	{
		TArray<FMaterialParameterInfo> ParameterInfo;
		TArray<FGuid> ParameterIds;
		Material->GetAllScalarParameterInfo(ParameterInfo, ParameterIds);
		return ParameterInfo.ContainsByPredicate(
			[Name](const FMaterialParameterInfo& Info) { return Info.Name == Name; });
	}

	/** True when the material exposes a vector parameter with that name. */
	bool SKKBExhaustAssetsSpecHasVector(const UMaterialInterface* Material, const FName Name)
	{
		TArray<FMaterialParameterInfo> ParameterInfo;
		TArray<FGuid> ParameterIds;
		Material->GetAllVectorParameterInfo(ParameterInfo, ParameterIds);
		return ParameterInfo.ContainsByPredicate(
			[Name](const FMaterialParameterInfo& Info) { return Info.Name == Name; });
	}
}

BEGIN_DEFINE_SPEC(FSKKBExhaustAssetsSpec, "SKKB.Ship.ExhaustAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Asserts that the plume instance at Path has M_SKKBExhaustPlume as its parent and overrides each value. */
	void CheckPlumeInstance(const TCHAR* Name, const TCHAR* Path,
		TArrayView<const FSKKBExhaustAssetsSpecPlumeScalar> Scalars,
		TArrayView<const FSKKBExhaustAssetsSpecPlumeVector> Vectors)
	{
		UMaterialInstanceConstant* Instance = SKKBExhaustAssetsSpecLoad<UMaterialInstanceConstant>(Path);
		if (!TestNotNull(*FString::Printf(TEXT("%s (built by the exhaust asset tools; rebuild it)"), Name), Instance))
		{
			return;
		}
		UMaterial* Parent = SKKBExhaustAssetsSpecLoad<UMaterial>(GSKKBExhaustAssetsSpecPlumeParentPath);
		TestTrue(*FString::Printf(TEXT("%s's parent is M_SKKBExhaustPlume"), Name),
			Parent != nullptr && Instance->Parent.Get() == Parent);

		// Overridden only: the instance itself holds each value, so a change of the parent's default cannot move it.
		for (const FSKKBExhaustAssetsSpecPlumeScalar& Expected : Scalars)
		{
			float Actual = -1.f;
			const bool bFound = Instance->GetScalarParameterValue(
				FHashedMaterialParameterInfo(FName(Expected.Name)), Actual, /*bOveriddenOnly*/ true);
			TestTrue(*FString::Printf(TEXT("%s overrides %s"), Name, Expected.Name), bFound);
			TestEqual(*FString::Printf(TEXT("%s's %s"), Name, Expected.Name), Actual, Expected.Value, 1e-5f);
		}
		for (const FSKKBExhaustAssetsSpecPlumeVector& Expected : Vectors)
		{
			FLinearColor Actual(ForceInit);
			const bool bFound = Instance->GetVectorParameterValue(
				FHashedMaterialParameterInfo(FName(Expected.Name)), Actual, /*bOveriddenOnly*/ true);
			TestTrue(*FString::Printf(TEXT("%s overrides %s"), Name, Expected.Name), bFound);
			TestTrue(*FString::Printf(TEXT("%s's %s %s, expected %s"), Name, Expected.Name, *Actual.ToString(),
				*Expected.Value.ToString()), Actual.Equals(Expected.Value, 0.001f));
		}
	}
END_DEFINE_SPEC(FSKKBExhaustAssetsSpec)

void FSKKBExhaustAssetsSpec::Define()
{
	It("has no cone haze left", [this]()
	{
		// Checked on disk, not loaded: a load of a missing package would log a streaming warning.
		for (const TCHAR* const Package : GSKKBExhaustAssetsSpecRetiredPackages)
		{
			TestFalse(*FString::Printf(TEXT("%s is deleted"), Package), FPackageName::DoesPackageExist(Package));
		}
	});

	It("makes the mote material additive sprites", [this]()
	{
		UMaterial* Mote = SKKBExhaustAssetsSpecLoad<UMaterial>(GSKKBExhaustAssetsSpecMoteMaterialPath);
		if (!TestNotNull(TEXT("M_SKKBExhaustMote (built by the exhaust asset tools; rebuild it)"), Mote))
		{
			return;
		}
		TestTrue(TEXT("M_SKKBExhaustMote's blend mode is additive"), Mote->GetBlendMode() == BLEND_Additive);
		TestTrue(TEXT("M_SKKBExhaustMote is unlit"), Mote->GetShadingModels().IsUnlit());
		TestTrue(TEXT("M_SKKBExhaustMote is used with Niagara sprites"),
			Mote->GetUsageByFlag(MATUSAGE_NiagaraSprites));
	});

	It("makes the nozzle halo an additive unlit glow with Color and Intensity", [this]()
	{
		UMaterial* Halo = SKKBExhaustAssetsSpecLoad<UMaterial>(SKKBExhaustFxParams::Paths::NozzleHaloMaterial);
		if (!TestNotNull(TEXT("M_SKKBExhaustNozzleHalo (built by the exhaust asset tools; rebuild it)"), Halo))
		{
			return;
		}
		TestTrue(TEXT("M_SKKBExhaustNozzleHalo's blend mode is additive"), Halo->GetBlendMode() == BLEND_Additive);
		TestTrue(TEXT("M_SKKBExhaustNozzleHalo is unlit"), Halo->GetShadingModels().IsUnlit());
		// The hull in front of the nozzle must hide the halo.
		TestFalse(TEXT("M_SKKBExhaustNozzleHalo keeps the depth test"), static_cast<bool>(Halo->bDisableDepthTest));
		// A UMaterialBillboardComponent draws through the local vertex factory, which a cooked build compiles only
		// for materials used with static meshes.
		TestTrue(TEXT("M_SKKBExhaustNozzleHalo is used with static meshes (the billboard sprite)"),
			Halo->GetUsageByFlag(MATUSAGE_StaticMesh));

		TArray<FMaterialParameterInfo> VectorInfo;
		TArray<FGuid> VectorIds;
		Halo->GetAllVectorParameterInfo(VectorInfo, VectorIds);
		TestTrue(TEXT("M_SKKBExhaustNozzleHalo exposes the vector Color"), VectorInfo.ContainsByPredicate(
			[](const FMaterialParameterInfo& Info) { return Info.Name == SKKBExhaustFxParams::Material::Color; }));

		TArray<FMaterialParameterInfo> ScalarInfo;
		TArray<FGuid> ScalarIds;
		Halo->GetAllScalarParameterInfo(ScalarInfo, ScalarIds);
		TestTrue(TEXT("M_SKKBExhaustNozzleHalo exposes the scalar Intensity"), ScalarInfo.ContainsByPredicate(
			[](const FMaterialParameterInfo& Info) { return Info.Name == SKKBExhaustFxParams::Material::Intensity; }));
	});

	It("gives the nozzle halo a white core of CoreSize 0.3", [this]()
	{
		UMaterial* Halo = SKKBExhaustAssetsSpecLoad<UMaterial>(SKKBExhaustFxParams::Paths::NozzleHaloMaterial);
		if (!TestNotNull(TEXT("M_SKKBExhaustNozzleHalo (built by the exhaust asset tools; rebuild it)"), Halo))
		{
			return;
		}
		// The white centre's size, a share of the quad's radius. C++ never writes it, so the asset is its only home.
		float CoreSize = -1.f;
		TestTrue(TEXT("M_SKKBExhaustNozzleHalo exposes the scalar CoreSize"), Halo->GetScalarParameterDefaultValue(
			FHashedMaterialParameterInfo(FName(TEXT("CoreSize"))), CoreSize));
		TestEqual(TEXT("CoreSize's default"), CoreSize, 0.3f, 1e-5f);
	});

	It("makes the plume mesh from its nozzle to its tail apex", [this]()
	{
		UStaticMesh* Plume = SKKBExhaustAssetsSpecLoad<UStaticMesh>(SKKBExhaustFxParams::Paths::PlumeMesh);
		if (!TestNotNull(TEXT("SM_SKKBExhaustPlume (built by the exhaust asset tools; rebuild it)"), Plume))
		{
			return;
		}

		// Origin at the open nozzle end, 100 cm along +X, 100 cm across at the nozzle: the component scales it in m.
		const FBox Box = Plume->GetBounds().GetBox();
		TestTrue(*FString::Printf(TEXT("bounds %s..%s, expected X 0..100"), *Box.Min.ToString(), *Box.Max.ToString()),
			FMath::IsNearlyEqual(Box.Min.X, 0.f, 0.5f) && FMath::IsNearlyEqual(Box.Max.X, 100.f, 0.5f));
		TestTrue(*FString::Printf(TEXT("bounds %s..%s, expected Y and Z -50..50"), *Box.Min.ToString(),
			*Box.Max.ToString()),
			FMath::IsNearlyEqual(Box.Min.Y, -50.f, 0.5f) && FMath::IsNearlyEqual(Box.Max.Y, 50.f, 0.5f)
			&& FMath::IsNearlyEqual(Box.Min.Z, -50.f, 0.5f) && FMath::IsNearlyEqual(Box.Max.Z, 50.f, 0.5f));

		// Exhaust parts are visual only: no simple collision.
		const UBodySetup* BodySetup = Plume->GetBodySetup();
		const int32 CollisionElements = BodySetup ? BodySetup->AggGeom.GetElementCount() : 0;
		TestEqual(TEXT("SM_SKKBExhaustPlume's simple collision elements"), CollisionElements, 0);

#if WITH_EDITOR
		// Translucency on Nanite is invalid, so the plume must not be Nanite.
		TestFalse(TEXT("SM_SKKBExhaustPlume is Nanite"), Plume->GetNaniteSettings().bEnabled);

		const FMeshDescription* Description = Plume->GetMeshDescription(0);
		if (!TestNotNull(TEXT("SM_SKKBExhaustPlume's mesh description"), Description))
		{
			return;
		}

		// The fat profile the material's Profile 0.4 assumes: r = 50 (1 - x/100)^0.4.
		int32 OffProfile = 0;
		float WorstMiss = 0.f;
		for (const FVertexID VertexId : Description->Vertices().GetElementIDs())
		{
			const FVector3f Position = Description->GetVertexPosition(VertexId);
			const float Radius = FMath::Sqrt(Position.Y * Position.Y + Position.Z * Position.Z);
			const float Expected = 50.f * FMath::Pow(FMath::Max(1.f - Position.X / 100.f, 0.f), 0.4f);
			const float Miss = FMath::Abs(Radius - Expected);
			WorstMiss = FMath::Max(WorstMiss, Miss);
			if (Miss > 0.05f)
			{
				++OffProfile;
			}
		}
		TestEqual(*FString::Printf(TEXT("vertices off r = 50 (1 - x/100)^0.4 by more than 0.05 cm (worst %g cm)"),
			WorstMiss), OffProfile, 0);

		// StaticMeshDescription registers the two vertex-instance attributes under these names; this module does not
		// link that module, so the spec looks them up by name instead of through FStaticMeshConstAttributes.
		const auto UVs = Description->VertexInstanceAttributes().GetAttributesRef<FVector2f>(
			FName(TEXT("TextureCoordinate")));
		const auto Normals = Description->VertexInstanceAttributes().GetAttributesRef<FVector3f>(
			FName(TEXT("Normal")));
		if (!TestTrue(TEXT("SM_SKKBExhaustPlume has UVs"), UVs.IsValid())
			|| !TestTrue(TEXT("SM_SKKBExhaustPlume has vertex normals"), Normals.IsValid()))
		{
			return;
		}

		int32 NozzleVertices = 0;
		int32 ApexVertices = 0;
		int32 OutwardNormals = 0;
		int32 CheckedNormals = 0;
		for (const FVertexInstanceID VertexInstanceId : Description->VertexInstances().GetElementIDs())
		{
			const FVector3f Position = Description->GetVertexPosition(
				Description->GetVertexInstanceVertex(VertexInstanceId));
			const int32 VertexIndex = VertexInstanceId.GetValue();
			const FVector2f Uv = UVs.Get(VertexIndex, 0);
			if (FMath::IsNearlyEqual(Position.X, 0.f, 0.5f))
			{
				++NozzleVertices;
				TestTrue(*FString::Printf(TEXT("V %g at the nozzle (X %g)"), Uv.Y, Position.X),
					FMath::IsNearlyEqual(Uv.Y, 0.f, 0.01f));
			}
			if (FMath::IsNearlyEqual(Position.X, 100.f, 0.5f))
			{
				++ApexVertices;
				TestTrue(*FString::Printf(TEXT("V %g at the apex (X %g)"), Uv.Y, Position.X),
					FMath::IsNearlyEqual(Uv.Y, 1.f, 0.01f));
			}
			if (FMath::Sqrt(Position.Y * Position.Y + Position.Z * Position.Z) > 1.f)
			{
				const FVector3f Normal = Normals.Get(VertexIndex, 0);
				++CheckedNormals;
				if (Normal.Y * Position.Y + Normal.Z * Position.Z > 0.f)
				{
					++OutwardNormals;
				}
			}
		}
		TestTrue(TEXT("the nozzle ring's vertices"), NozzleVertices > 0);
		TestTrue(TEXT("the apex's vertices"), ApexVertices > 0);
		TestTrue(TEXT("vertex normals were checked"), CheckedNormals > 0);
		TestEqual(*FString::Printf(TEXT("vertex instances with an outward normal (%d of %d)"),
			OutwardNormals, CheckedNormals), OutwardNormals, CheckedNormals);

		// The material is one-sided, so the front faces must face out: UE's front-face normal is
		// Cross(P2 - P0, P1 - P0) (StaticMeshOperations.cpp), which must agree with the vertex normals.
		int32 FrontFacesOut = 0;
		int32 Triangles = 0;
		for (const FTriangleID TriangleId : Description->Triangles().GetElementIDs())
		{
			const TArrayView<const FVertexInstanceID> Corners = Description->GetTriangleVertexInstances(TriangleId);
			if (Corners.Num() != 3)
			{
				continue;
			}
			FVector3f Corner[3];
			FVector3f NormalSum = FVector3f::ZeroVector;
			for (int32 Index = 0; Index < 3; ++Index)
			{
				Corner[Index] = Description->GetVertexPosition(Description->GetVertexInstanceVertex(Corners[Index]));
				NormalSum += Normals.Get(Corners[Index].GetValue(), 0);
			}
			const FVector3f FaceNormal = FVector3f::CrossProduct(Corner[2] - Corner[0], Corner[1] - Corner[0]);
			++Triangles;
			if (FVector3f::DotProduct(FaceNormal, NormalSum) > 0.f)
			{
				++FrontFacesOut;
			}
		}
		TestTrue(TEXT("SM_SKKBExhaustPlume has triangles"), Triangles > 0);
		TestEqual(*FString::Printf(TEXT("triangles whose front face points out (%d of %d)"), FrontFacesOut, Triangles),
			FrontFacesOut, Triangles);
#endif // WITH_EDITOR
	});

	It("makes the plume material additive, unlit and parameterised", [this]()
	{
		UMaterial* Plume = SKKBExhaustAssetsSpecLoad<UMaterial>(GSKKBExhaustAssetsSpecPlumeParentPath);
		if (!TestNotNull(TEXT("M_SKKBExhaustPlume (built by the exhaust asset tools; rebuild it)"), Plume))
		{
			return;
		}
		TestTrue(TEXT("M_SKKBExhaustPlume's blend mode is additive"), Plume->GetBlendMode() == BLEND_Additive);
		TestTrue(TEXT("M_SKKBExhaustPlume is unlit"), Plume->GetShadingModels().IsUnlit());
		// The camera never sits inside the plume, so one side is enough; the hull in front of it must hide it.
		TestFalse(TEXT("M_SKKBExhaustPlume is two-sided"), Plume->IsTwoSided());
		TestFalse(TEXT("M_SKKBExhaustPlume keeps the depth test"), static_cast<bool>(Plume->bDisableDepthTest));
		TestTrue(TEXT("M_SKKBExhaustPlume is used with static meshes"), Plume->GetUsageByFlag(MATUSAGE_StaticMesh));

		TestTrue(TEXT("M_SKKBExhaustPlume exposes the scalar Plume::Intensity"),
			SKKBExhaustAssetsSpecHasScalar(Plume, SKKBExhaustFxParams::Plume::Intensity));
		TestTrue(TEXT("M_SKKBExhaustPlume exposes the scalar Plume::Burner"),
			SKKBExhaustAssetsSpecHasScalar(Plume, SKKBExhaustFxParams::Plume::Burner));
		for (const TCHAR* const Name : GSKKBExhaustAssetsSpecPlumeScalars)
		{
			TestTrue(*FString::Printf(TEXT("M_SKKBExhaustPlume exposes the scalar %s"), Name),
				SKKBExhaustAssetsSpecHasScalar(Plume, FName(Name)));
		}
		for (const TCHAR* const Name : GSKKBExhaustAssetsSpecPlumeVectors)
		{
			TestTrue(*FString::Printf(TEXT("M_SKKBExhaustPlume exposes the vector %s"), Name),
				SKKBExhaustAssetsSpecHasVector(Plume, FName(Name)));
		}
		// The colour breakpoint follows Burner inside the material, so there is no MidEnd for anyone to set.
		TestFalse(TEXT("M_SKKBExhaustPlume has no MidEnd parameter"),
			SKKBExhaustAssetsSpecHasScalar(Plume, FName(TEXT("MidEnd"))));

		// The parent's own breakpoints are the beam's, so the material previews as the beam does.
		float MidEndCruiseDefault = -1.f;
		float MidEndBurnerDefault = -1.f;
		TestTrue(TEXT("M_SKKBExhaustPlume has a MidEndCruise default"), Plume->GetScalarParameterDefaultValue(
			FHashedMaterialParameterInfo(FName(TEXT("MidEndCruise"))), MidEndCruiseDefault));
		TestTrue(TEXT("M_SKKBExhaustPlume has a MidEndBurner default"), Plume->GetScalarParameterDefaultValue(
			FHashedMaterialParameterInfo(FName(TEXT("MidEndBurner"))), MidEndBurnerDefault));
		TestEqual(TEXT("M_SKKBExhaustPlume's MidEndCruise default"), MidEndCruiseDefault,
			GSKKBExhaustAssetsSpecMidEndCruise, 1e-5f);
		TestEqual(TEXT("M_SKKBExhaustPlume's MidEndBurner default"), MidEndBurnerDefault,
			GSKKBExhaustAssetsSpecMidEndBurner, 1e-5f);
	});

	It("gives the plume beam instance the brief's values", [this]()
	{
		const FSKKBExhaustAssetsSpecPlumeScalar Scalars[] = {
			{ TEXT("EdgePower"), 1.5f }, { TEXT("CoreEnd"), 0.12f },
			{ TEXT("MidEndCruise"), GSKKBExhaustAssetsSpecMidEndCruise },
			{ TEXT("MidEndBurner"), GSKKBExhaustAssetsSpecMidEndBurner },
			{ TEXT("CoreBoost"), 3.f }, { TEXT("FadePower"), 1.2f },
			{ TEXT("CenterWhite"), 1.f }, { TEXT("CenterPower"), 4.f }, { TEXT("WhiteLen"), 0.3f },
			{ TEXT("FlowAmount"), 0.1f }, { TEXT("NozzleFade"), 0.f }, { TEXT("Profile"), 0.4f },
		};
		const FSKKBExhaustAssetsSpecPlumeVector Vectors[] = {
			{ TEXT("CoreColor"), GSKKBExhaustAssetsSpecPlumeWhite },
			{ TEXT("MidColor"), GSKKBExhaustAssetsSpecPlumeCyan },
			{ TEXT("TailColor"), GSKKBExhaustAssetsSpecPlumeViolet },
		};
		CheckPlumeInstance(TEXT("MI_SKKBExhaustPlume"), SKKBExhaustFxParams::Paths::PlumeMaterial, Scalars, Vectors);
	});

	It("gives the plume glow instance the brief's values", [this]()
	{
		const FSKKBExhaustAssetsSpecPlumeScalar Scalars[] = {
			{ TEXT("EdgePower"), 3.f }, { TEXT("CoreEnd"), 0.12f },
			{ TEXT("MidEndCruise"), GSKKBExhaustAssetsSpecMidEndCruise },
			{ TEXT("MidEndBurner"), GSKKBExhaustAssetsSpecMidEndBurner },
			{ TEXT("CoreBoost"), 0.f }, { TEXT("FadePower"), 1.2f },
			{ TEXT("CenterWhite"), 0.f }, { TEXT("FlowAmount"), 0.f }, { TEXT("NozzleFade"), 0.06f },
			{ TEXT("Profile"), 0.4f },
		};
		// The glow has no white core: its CoreColor is the palette's cyan.
		const FSKKBExhaustAssetsSpecPlumeVector Vectors[] = {
			{ TEXT("CoreColor"), GSKKBExhaustAssetsSpecPlumeCyan },
			{ TEXT("MidColor"), GSKKBExhaustAssetsSpecPlumeCyan },
			{ TEXT("TailColor"), GSKKBExhaustAssetsSpecPlumeViolet },
		};
		CheckPlumeInstance(TEXT("MI_SKKBExhaustPlumeGlow"), SKKBExhaustFxParams::Paths::PlumeGlowMaterial, Scalars,
			Vectors);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

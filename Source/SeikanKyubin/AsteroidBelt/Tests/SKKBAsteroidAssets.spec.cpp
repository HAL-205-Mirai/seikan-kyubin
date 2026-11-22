#include "Misc/AutomationTest.h"

#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionParticleColor.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraTypes.h"
#include "PhysicsEngine/BodySetup.h"
#include "Rendering/ColorVertexBuffer.h"
#include "Rendering/PositionVertexBuffer.h"
#include "StaticMeshResources.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** An asteroid mesh asset (issue #69, Task 7): its name under /Game/Asteroids, the bounds decoded from its glb
	 *  (within 1 cm), and the mean of the glb's linear COLOR_0 values (global constraints). */
	struct FSKKBAsteroidAssetsSpecMesh
	{
		const TCHAR* Name;
		FVector Min;
		FVector Max;
		FLinearColor SourceMean;
	};

	const FSKKBAsteroidAssetsSpecMesh GSKKBAsteroidAssetsSpecMeshes[] =
	{
		{ TEXT("SM_SKKBAsteroidSmall"), FVector(-110.0, -97.4, 0.0), FVector(110.0, 97.4, 202.5),
			FLinearColor(0.296f, 0.229f, 0.190f, 1.f) },
		{ TEXT("SM_SKKBAsteroidMedium"), FVector(-241.4, -250.0, 0.0), FVector(241.4, 250.0, 454.8),
			FLinearColor(0.222f, 0.174f, 0.155f, 1.f) },
		{ TEXT("SM_SKKBAsteroidLarge"), FVector(-500.0, -465.0, 0.0), FVector(500.0, 465.0, 970.0),
			FLinearColor(0.126f, 0.130f, 0.151f, 1.f) },
	};

	const TCHAR* GSKKBAsteroidAssetsSpecMaterial = TEXT("M_SKKBAsteroidVertexColor");

	UStaticMesh* SKKBLoadAsteroidMesh(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr,
			*FString::Printf(TEXT("/Game/Asteroids/%s.%s"), Name, Name));
	}

	UMaterialInterface* SKKBLoadAsteroidMaterial()
	{
		return LoadObject<UMaterialInterface>(nullptr,
			*FString::Printf(TEXT("/Game/Asteroids/%s.%s"), GSKKBAsteroidAssetsSpecMaterial,
				GSKKBAsteroidAssetsSpecMaterial));
	}

	FString SKKBAsteroidPath(const UObject* Object)
	{
		return Object ? Object->GetPathName() : FString(TEXT("null"));
	}

	/** The sRGB encoding the engine applies to an FColor channel (FLinearColor::ToFColor(true)). */
	float SKKBLinearToSRGBChannel(float Linear)
	{
		return Linear <= 0.0031308f ? Linear * 12.92f : 1.055f * FMath::Pow(Linear, 1.f / 2.4f) - 0.055f;
	}

	FVector SKKBLinearToSRGB(const FLinearColor& Color)
	{
		return FVector(SKKBLinearToSRGBChannel(Color.R), SKKBLinearToSRGBChannel(Color.G),
			SKKBLinearToSRGBChannel(Color.B));
	}

	/** Does the break burst expose a user parameter of this type and name? */
	bool SKKBBurstExposes(const UNiagaraSystem* System, const FNiagaraTypeDefinition& Type, const FName Name)
	{
		return System && System->GetExposedParameters().IndexOf(FNiagaraVariable(Type, Name)) != INDEX_NONE;
	}

	UMaterialInterface* SKKBLoadBreakMaterial(const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr,
			*FString::Printf(TEXT("/Game/FX/Break/%s.%s"), Name, Name));
	}
}

BEGIN_DEFINE_SPEC(FSKKBAsteroidAssetsSpec, "SKKB.AsteroidBelt.Assets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBAsteroidAssetsSpec)

void FSKKBAsteroidAssetsSpec::Define()
{
	It("ships the three asteroid meshes with the measured bounds", [this]()
	{
		for (const FSKKBAsteroidAssetsSpecMesh& Expected : GSKKBAsteroidAssetsSpecMeshes)
		{
			UStaticMesh* Mesh = SKKBLoadAsteroidMesh(Expected.Name);
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the asteroid import, #69 Task 7)"), Expected.Name), Mesh))
			{
				continue;
			}
			const FBox Box = Mesh->GetBounds().GetBox();
			TestTrue(*FString::Printf(TEXT("%s bounds %s..%s, expected %s..%s"), Expected.Name,
				*Box.Min.ToString(), *Box.Max.ToString(), *Expected.Min.ToString(), *Expected.Max.ToString()),
				Box.Min.Equals(Expected.Min, 1.0) && Box.Max.Equals(Expected.Max, 1.0));
		}
	});

	It("gives each asteroid the vertex-colour material", [this]()
	{
		UMaterialInterface* Material = SKKBLoadAsteroidMaterial();
		if (!TestNotNull(TEXT("M_SKKBAsteroidVertexColor (run the asteroid import, #69 Task 7)"), Material))
		{
			return;
		}
		for (const FSKKBAsteroidAssetsSpecMesh& Expected : GSKKBAsteroidAssetsSpecMeshes)
		{
			UStaticMesh* Mesh = SKKBLoadAsteroidMesh(Expected.Name);
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the asteroid import, #69 Task 7)"), Expected.Name), Mesh))
			{
				continue;
			}
			const TArray<FStaticMaterial>& Slots = Mesh->GetStaticMaterials();
			TestEqual(*FString::Printf(TEXT("%s's material slots"), Expected.Name), Slots.Num(), 1);
			if (Slots.Num() == 1)
			{
				TestEqual(*FString::Printf(TEXT("%s's slot 0 is M_SKKBAsteroidVertexColor"), Expected.Name),
					SKKBAsteroidPath(Slots[0].MaterialInterface.Get()), SKKBAsteroidPath(Material));
			}
		}
	});

	It("marks the asteroid material for instancing", [this]()
	{
		UMaterialInterface* Material = SKKBLoadAsteroidMaterial();
		if (!TestNotNull(TEXT("M_SKKBAsteroidVertexColor (run the asteroid import, #69 Task 7)"), Material))
		{
			return;
		}
		const UMaterial* Base = Material->GetMaterial();
		if (TestNotNull(TEXT("M_SKKBAsteroidVertexColor's parent material"), Base))
		{
			// The editor preview uses instanced static mesh components.
			TestTrue(TEXT("M_SKKBAsteroidVertexColor is used with instanced static meshes"),
				Base->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes));
		}
	});

	It("wires Base Color to the vertex colour", [this]()
	{
		UMaterialInterface* Material = SKKBLoadAsteroidMaterial();
		if (!TestNotNull(TEXT("M_SKKBAsteroidVertexColor (run the asteroid import, #69 Task 7)"), Material))
		{
			return;
		}
		const UMaterial* Base = Material->GetMaterial();
		if (!TestNotNull(TEXT("M_SKKBAsteroidVertexColor's parent material"), Base))
		{
			return;
		}
#if WITH_EDITOR
		const UMaterialEditorOnlyData* EditorOnly = Base->GetEditorOnlyData();
		if (TestNotNull(TEXT("M_SKKBAsteroidVertexColor's editor data"), EditorOnly))
		{
			TestTrue(TEXT("M_SKKBAsteroidVertexColor's Base Color input is a vertex colour expression"),
				Cast<UMaterialExpressionVertexColor>(EditorOnly->BaseColor.Expression) != nullptr);
			TestEqual(TEXT("vertex colour RGB output"), EditorOnly->BaseColor.OutputIndex, 0);
		}
#else
		AddWarning(TEXT("the Base Color wiring is editor-only; this run cannot check it"));
#endif
	});

	It("gives the asteroid meshes no simple collision and no Nanite", [this]()
	{
		for (const FSKKBAsteroidAssetsSpecMesh& Expected : GSKKBAsteroidAssetsSpecMeshes)
		{
			UStaticMesh* Mesh = SKKBLoadAsteroidMesh(Expected.Name);
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the asteroid import, #69 Task 7)"), Expected.Name), Mesh))
			{
				continue;
			}
			// Interchange generates a convex hull for every glb primitive; the belt places rocks by its own maths
			// and sweeps them with a sphere, so a mesh collider would be dead weight.
			const UBodySetup* BodySetup = Mesh->GetBodySetup();
			const int32 Elements = BodySetup ? BodySetup->AggGeom.GetElementCount() : 0;
			TestEqual(*FString::Printf(TEXT("%s's simple collision elements"), Expected.Name), Elements, 0);
#if WITH_EDITOR
			// NaniteSettings lives in the editor-only data; the editor build is where the import ran anyway.
			TestFalse(*FString::Printf(TEXT("%s has Nanite enabled"), Expected.Name),
				Mesh->GetNaniteSettings().bEnabled);
#else
			AddWarning(TEXT("the Nanite flag is editor-only; this run cannot check it"));
#endif
		}
	});

	It("keeps the vertex colours", [this]()
	{
		for (const FSKKBAsteroidAssetsSpecMesh& Expected : GSKKBAsteroidAssetsSpecMeshes)
		{
			UStaticMesh* Mesh = SKKBLoadAsteroidMesh(Expected.Name);
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the asteroid import, #69 Task 7)"), Expected.Name), Mesh))
			{
				continue;
			}
			const FStaticMeshRenderData* RenderData = Mesh->GetRenderData();
			if (!TestNotNull(*FString::Printf(TEXT("%s's render data"), Expected.Name), RenderData)
				|| !TestTrue(*FString::Printf(TEXT("%s has an LOD"), Expected.Name), RenderData->LODResources.Num() > 0))
			{
				continue;
			}
			const FStaticMeshLODResources& LOD = RenderData->LODResources[0];
			TArray<FColor> Colors;
			LOD.VertexBuffers.ColorVertexBuffer.GetVertexColors(Colors);
			const uint32 PositionCount = LOD.VertexBuffers.PositionVertexBuffer.GetNumVertices();
			TestTrue(*FString::Printf(TEXT("%s's LOD has colour vertex data"), Expected.Name), LOD.bHasColorVertexData);
			TestEqual(*FString::Printf(TEXT("%s's colour buffer vertex count (positions %u)"),
				Expected.Name, PositionCount), static_cast<uint32>(Colors.Num()), PositionCount);
			if (Colors.Num() == 0)
			{
				continue;
			}
			bool bConstant = true;
			for (int32 Index = 1; Index < Colors.Num(); ++Index)
			{
				if (Colors[Index] != Colors[0])
				{
					bConstant = false;
					break;
				}
			}
			TestFalse(*FString::Printf(TEXT("%s's colour buffer is not constant"), Expected.Name), bConstant);

			FVector Mean = FVector::ZeroVector;
			for (const FColor& Color : Colors)
			{
				Mean += FVector(Color.R / 255.0, Color.G / 255.0, Color.B / 255.0);
			}
			Mean /= static_cast<double>(Colors.Num());

			// Interchange's glTF translator pre-decodes COLOR_0 and the mesh build re-encodes it, so the FColor
			// bytes hold the glb's linear values; a pipeline that stored the sRGB-encoded values instead would
			// still pass, hence the two forms (the report names which one matched).
			const FVector SourceLinear(Expected.SourceMean.R, Expected.SourceMean.G, Expected.SourceMean.B);
			const FVector SourceSRGB = SKKBLinearToSRGB(Expected.SourceMean);
			constexpr double Tolerance = 0.05;
			const bool bMatchesLinear = Mean.Equals(SourceLinear, Tolerance);
			const bool bMatchesSRGB = Mean.Equals(SourceSRGB, Tolerance);
			AddInfo(FString::Printf(
				TEXT("%s imported FColor/255 mean (%.4f, %.4f, %.4f); glb linear mean (%.4f, %.4f, %.4f); "
					"sRGB-encoded mean (%.4f, %.4f, %.4f); stored form: %s"),
				Expected.Name, Mean.X, Mean.Y, Mean.Z,
				SourceLinear.X, SourceLinear.Y, SourceLinear.Z,
				SourceSRGB.X, SourceSRGB.Y, SourceSRGB.Z,
				bMatchesLinear ? TEXT("linear") : bMatchesSRGB ? TEXT("sRGB-encoded") : TEXT("neither")));
			// Three samples (first, middle, last) with their positions, so the report can match them against the
			// glb's COLOR_0 and POSITION accessors.
			const int32 SampleIndices[] = { 0, Colors.Num() / 2, Colors.Num() - 1 };
			for (const int32 SampleIndex : SampleIndices)
			{
				const FColor& Sample = Colors[SampleIndex];
				const FVector3f Position = LOD.VertexBuffers.PositionVertexBuffer.VertexPosition(SampleIndex);
				AddInfo(FString::Printf(
					TEXT("%s imported colour sample %d of %d: FColor (%d, %d, %d) = (%.4f, %.4f, %.4f) "
						"at UE position (%.2f, %.2f, %.2f)"),
					Expected.Name, SampleIndex, Colors.Num(), Sample.R, Sample.G, Sample.B,
					Sample.R / 255.0, Sample.G / 255.0, Sample.B / 255.0,
					Position.X, Position.Y, Position.Z));
			}
			TestTrue(*FString::Printf(TEXT("%s's colour mean %s is the glb mean (linear %s or sRGB %s)"),
				Expected.Name, *Mean.ToString(), *SourceLinear.ToString(), *SourceSRGB.ToString()),
				bMatchesLinear || bMatchesSRGB);
		}
	});

	It("gives the break burst its user parameters and the materials their Niagara usage flags", [this]()
	{
		UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr,
			TEXT("/Game/FX/Break/NS_SKKBBreakBurst.NS_SKKBBreakBurst"));
		if (!TestNotNull(TEXT("NS_SKKBBreakBurst (run build_break_burst.py, #69 Task 8)"), System))
		{
			return;
		}
		TestTrue(TEXT("the burst exposes User.RockColor as a linear colour"),
			SKKBBurstExposes(System, FNiagaraTypeDefinition::GetColorDef(), FName(TEXT("User.RockColor"))));
		TestTrue(TEXT("the burst exposes User.RockRadius as a float"),
			SKKBBurstExposes(System, FNiagaraTypeDefinition::GetFloatDef(), FName(TEXT("User.RockRadius"))));
		TestTrue(TEXT("the burst exposes User.InheritVelocity as a vector"),
			SKKBBurstExposes(System, FNiagaraTypeDefinition::GetVec3Def(), FName(TEXT("User.InheritVelocity"))));
		TestTrue(TEXT("the burst exposes User.ShardSize as a float"),
			SKKBBurstExposes(System, FNiagaraTypeDefinition::GetFloatDef(), FName(TEXT("User.ShardSize"))));
		TestTrue(TEXT("the burst exposes User.DustSizeStart as a float"),
			SKKBBurstExposes(System, FNiagaraTypeDefinition::GetFloatDef(), FName(TEXT("User.DustSizeStart"))));
		TestTrue(TEXT("the burst exposes User.ShardCount as an int"),
			SKKBBurstExposes(System, FNiagaraTypeDefinition::GetIntDef(), FName(TEXT("User.ShardCount"))));
		TestTrue(TEXT("the burst exposes User.ChunkSize as a float"),
			SKKBBurstExposes(System, FNiagaraTypeDefinition::GetFloatDef(), FName(TEXT("User.ChunkSize"))));
		TestTrue(TEXT("the burst exposes User.ChunkCount as an int"),
			SKKBBurstExposes(System, FNiagaraTypeDefinition::GetIntDef(), FName(TEXT("User.ChunkCount"))));
		for (const FName Name : { FName(TEXT("Shards")), FName(TEXT("Dust")), FName(TEXT("Chunks")) })
		{
			TestTrue(*FString::Printf(TEXT("the burst has emitter %s"), *Name.ToString()),
				System->GetEmitterHandles().ContainsByPredicate([Name](const FNiagaraEmitterHandle& Handle)
				{
					return Handle.GetName() == Name;
				}));
		}

		UMaterialInterface* Shard = SKKBLoadBreakMaterial(TEXT("M_SKKBBreakShard"));
		if (TestNotNull(TEXT("M_SKKBBreakShard (run build_break_burst.py, #69 Task 8)"), Shard))
		{
			const UMaterial* Base = Shard->GetMaterial();
			if (TestNotNull(TEXT("M_SKKBBreakShard's parent material"), Base))
			{
				TestTrue(TEXT("M_SKKBBreakShard is used with Niagara mesh particles"),
					Base->GetUsageByFlag(MATUSAGE_NiagaraMeshParticles));
			}
		}
		UMaterialInterface* Dust = SKKBLoadBreakMaterial(TEXT("M_SKKBBreakDust"));
		if (TestNotNull(TEXT("M_SKKBBreakDust (run build_break_burst.py, #69 Task 8)"), Dust))
		{
			const UMaterial* Base = Dust->GetMaterial();
			if (TestNotNull(TEXT("M_SKKBBreakDust's parent material"), Base))
			{
				TestTrue(TEXT("M_SKKBBreakDust is used with Niagara sprites"),
					Base->GetUsageByFlag(MATUSAGE_NiagaraSprites));
			}
		}
	});

	It("glows the shard material in the particle colour", [this]()
	{
		// The shards' mean colours are dark (#69 Task 10 phase B); a little self-glow keeps them readable against
		// black space when the burst is backlit. The glow must be the shard's own colour, not a fixed colour.
		UMaterialInterface* Shard = SKKBLoadBreakMaterial(TEXT("M_SKKBBreakShard"));
		if (!TestNotNull(TEXT("M_SKKBBreakShard (run build_break_burst.py, #69 Task 8)"), Shard))
		{
			return;
		}
		const UMaterial* Base = Shard->GetMaterial();
		if (!TestNotNull(TEXT("M_SKKBBreakShard's parent material"), Base))
		{
			return;
		}
#if WITH_EDITOR
		const UMaterialEditorOnlyData* EditorOnly = Base->GetEditorOnlyData();
		if (!TestNotNull(TEXT("M_SKKBBreakShard's editor data"), EditorOnly))
		{
			return;
		}
		const UMaterialExpression* Emissive = EditorOnly->EmissiveColor.Expression;
		if (!TestNotNull(TEXT("M_SKKBBreakShard's Emissive input is connected"), Emissive))
		{
			return;
		}
		const UMaterialExpressionMultiply* Multiply = Cast<UMaterialExpressionMultiply>(Emissive);
		if (!TestNotNull(TEXT("M_SKKBBreakShard's Emissive is the particle colour times a scalar"), Multiply))
		{
			return;
		}
		const UMaterialExpressionParticleColor* ParticleColour = nullptr;
		const UMaterialExpressionScalarParameter* Glow = nullptr;
		for (const FExpressionInput* Input : { &Multiply->A, &Multiply->B })
		{
			if (const UMaterialExpressionParticleColor* Colour = Cast<UMaterialExpressionParticleColor>(Input->Expression))
			{
				ParticleColour = Colour;
				TestEqual(TEXT("particle colour RGB output"), Input->OutputIndex, 0);
			}
			else if (const UMaterialExpressionScalarParameter* Scalar = Cast<UMaterialExpressionScalarParameter>(Input->Expression))
			{
				Glow = Scalar;
			}
		}
		TestNotNull(TEXT("M_SKKBBreakShard's glow multiplies the particle colour"), ParticleColour);
		if (TestNotNull(TEXT("M_SKKBBreakShard's glow multiplies a scalar parameter"), Glow))
		{
			TestEqual(TEXT("the glow parameter is named ShardGlow"),
				Glow->ParameterName.ToString(), FString(TEXT("ShardGlow")));
			TestEqual(TEXT("ShardGlow's default is 0.35"), Glow->DefaultValue, 0.35f);
		}
#else
		AddWarning(TEXT("the shard material's graph is editor-only; this run cannot check it"));
#endif
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

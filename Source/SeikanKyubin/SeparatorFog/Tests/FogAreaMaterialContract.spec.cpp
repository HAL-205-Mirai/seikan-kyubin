#if WITH_DEV_AUTOMATION_TESTS

#include "Materials/Material.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SeparatorFog/FogAreaMaterialContract.h"
#include "SeparatorFog/FogFlowMath.h"

BEGIN_DEFINE_SPEC(FFogAreaMaterialContractSpec, "SKKB.SeparatorFog.Material",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	static TSet<FName> NamesOf(const TArray<FMaterialParameterInfo>& Infos)
	{
		TSet<FName> Names;
		for (const FMaterialParameterInfo& Info : Infos) Names.Add(Info.Name);
		return Names;
	}

	void TestAllPresent(const TCHAR* Kind, TConstArrayView<const TCHAR*> Expected, const TSet<FName>& Present)
	{
		for (const TCHAR* Name : Expected)
		{
			TestTrue(FString::Printf(TEXT("%s parameter %s in M_FogArea"), Kind, Name), Present.Contains(FName(Name)));
		}
	}
END_DEFINE_SPEC(FFogAreaMaterialContractSpec)

void FFogAreaMaterialContractSpec::Define()
{
	It("finds every parameter a fog area writes in M_FogArea", [this]()
	{
		const UMaterial* Material = LoadObject<UMaterial>(nullptr, FogAreaMaterialContract::ParentMaterialPath);
		if (!TestNotNull(TEXT("M_FogArea"), Material)) return;
		TArray<FMaterialParameterInfo> Infos;
		TArray<FGuid> Ids;
		Material->GetAllScalarParameterInfo(Infos, Ids);
		TestAllPresent(TEXT("scalar"), FogAreaMaterialContract::ScalarNames, NamesOf(Infos));
		Material->GetAllVectorParameterInfo(Infos, Ids);
		TestAllPresent(TEXT("vector"), FogAreaMaterialContract::VectorNames, NamesOf(Infos));
		Material->GetAllTextureParameterInfo(Infos, Ids);
		TestAllPresent(TEXT("texture"), FogAreaMaterialContract::TextureNames, NamesOf(Infos));
	});

	It("finds the C++ constants hard-coded in FogArea.ush", [this]()
	{
		using namespace FogFlowMath;
		FString Shader;
		if (!TestTrue(TEXT("FogArea.ush read"), FFileHelper::LoadFileToString(Shader, *FPaths::Combine(FPaths::ProjectDir(), FogAreaMaterialContract::ShaderPath)))) return;
		const FString Expected[] = {
			FString::Printf(TEXT("FogFlowCells = float3(%d.0, %d.0, %d.0);"), CellsX, CellsY, CellsZ),
			FString::Printf(TEXT("FogFlowCellCm = %.1f;"), CellCm),
			FString::Printf(TEXT("FogFlowTilesPerRow = %d.0;"), TilesPerRow),
			FString::Printf(TEXT("FogAreaMaxCorridors = %d;"), FogAreaMaterialContract::MaxCorridors),
			FString::Printf(TEXT("FogAreaNoiseCells = %.1f;"), FogAreaMaterialContract::NoiseCells),
		};
		for (const FString& Line : Expected)
		{
			TestTrue(FString::Printf(TEXT("FogArea.ush has \"%s\""), *Line), Shader.Contains(Line, ESearchCase::CaseSensitive));
		}
	});
}

#endif

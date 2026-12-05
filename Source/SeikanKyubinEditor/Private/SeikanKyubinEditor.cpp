#include "SeikanKyubinEditor.h"

#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoSourceList.h"
#include "Cargo/ShipCargoTuning.h"
#include "CargoMap/CargoMapModel.h"
#include "CargoMap/SCargoMapEditor.h"
#include "Delivery/World/ShootingGateShapeComponent.h"
#include "Editor/UnrealEdEngine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Expressway/SKKBExpresswayShapeHandles.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "RenderDeferredCleanup.h"
#include "RenderingThread.h"
#include "SKKBExpresswayShapeVisualizer.h"
#include "SKKBExpresswayTuningCustomization.h"
#include "SKKBScoreTuningCustomization.h"
#include "SKKBShootingGateVisualizer.h"
#include "SKKBShipTuningCustomization.h"
#include "Slate/WidgetRenderer.h"
#include "TextureResource.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"
#include "UnrealEdGlobals.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"
#include "Widgets/Docking/SDockTab.h"

DEFINE_LOG_CATEGORY(LogSeikanKyubinEditor);

namespace
{
	const FName CargoMapTabId(TEXT("SKKBCargoMap"));
	const TCHAR* const OpenCargoMapCommand = TEXT("skkb.Editor.OpenCargoMap");
	const TCHAR* const CaptureCargoMapCommand = TEXT("skkb.Editor.CaptureCargoMap");
	const TCHAR* const CaptureCargoMapUsage = TEXT("<SystemAssetName> <AbsolutePngPath> [planet:<PlanetId> | area:<index> | kind:<area index> | shipcargo] [hide:<orbits|areas|labels>]...");
	const FVector2D CaptureSize(1280.0, 720.0);

	TSharedRef<SDockTab> SpawnCargoMapTab(const FSpawnTabArgs& Args)
	{
		return SNew(SDockTab).TabRole(ETabRole::NomadTab)
		[
			SNew(SCargoMapEditor)
		];
	}

	void OpenCargoMap()
	{
		FGlobalTabmanager::Get()->TryInvokeTab(CargoMapTabId);
	}

	void CaptureCargoMap(const TArray<FString>& Args)
	{
		if (Args.Num() < 2)
		{
			UE_LOG(LogSeikanKyubinEditor, Warning, TEXT("Usage: %s %s"), CaptureCargoMapCommand, CaptureCargoMapUsage);
			return;
		}
		if (!FSlateApplication::IsInitialized() || !FApp::CanEverRender())
		{
			UE_LOG(LogSeikanKyubinEditor, Warning, TEXT("%s needs a rendering editor."), CaptureCargoMapCommand);
			return;
		}

		const TSharedRef<SCargoMapEditor> Editor = SNew(SCargoMapEditor);
		if (!Editor->ShowSystem(FName(*Args[0])))
		{
			UE_LOG(LogSeikanKyubinEditor, Warning, TEXT("%s: no stellar system asset named '%s'."), CaptureCargoMapCommand, *Args[0]);
			return;
		}
		const FCargoMapModel& Model = Editor->GetModel();
		FCargoMapLayers Layers;
		for (int32 ArgIndex = 2; ArgIndex < Args.Num(); ++ArgIndex)
		{
			FString Value = Args[ArgIndex];
			if (Value.RemoveFromStart(TEXT("hide:")))
			{
				Layers.bOrbits &= Value != TEXT("orbits");
				Layers.bAreas &= Value != TEXT("areas");
				Layers.bLabels &= Value != TEXT("labels");
				continue;
			}
			FCargoMapSelection Selection;
			if (Value.RemoveFromStart(TEXT("planet:")))
			{
				const FCargoMapSelection Planet = FCargoMapSelection::OfPlanet(FName(*Value));
				if (Model.Planets.ContainsByPredicate([&Planet](const FCargoMapPlanet& Entry) { return Planet.Selects(Entry); }))
				{
					Selection = Planet;
				}
			}
			else if (Value.RemoveFromStart(TEXT("area:")))
			{
				const int32 AreaIndex = FCString::Atoi(*Value);
				Selection = FCargoMapSelection::OfAsset(Model.Areas.IsValidIndex(AreaIndex) ? Model.Areas[AreaIndex].Source.Get() : nullptr);
			}
			else if (Value.RemoveFromStart(TEXT("kind:")))
			{
				const int32 AreaIndex = FCString::Atoi(*Value);
				Selection = FCargoMapSelection::OfAsset(Model.Areas.IsValidIndex(AreaIndex) ? Model.Areas[AreaIndex].Cargo.Get() : nullptr);
			}
			else if (Value == TEXT("shipcargo"))
			{
				const UShipCargoTuning* Tuning = FindShipCargo().Tuning;
				if (!Tuning->HasAnyFlags(RF_ClassDefaultObject))
				{
					Selection = FCargoMapSelection::OfAsset(const_cast<UShipCargoTuning*>(Tuning));
				}
			}
			if (Selection.IsNone())
			{
				UE_LOG(LogSeikanKyubinEditor, Warning, TEXT("%s: '%s' names no item. Usage: %s"), CaptureCargoMapCommand, *Args[ArgIndex], CaptureCargoMapUsage);
				return;
			}
			Editor->Select(Selection);
		}
		Editor->SetLayers(Layers);

		// A linear surface: the renderer's shader already applies the display gamma, and an sRGB surface would apply it twice.
		const TStrongObjectPtr<UTextureRenderTarget2D> Target(FWidgetRenderer::CreateTargetFor(CaptureSize, TF_Bilinear, false));
		FWidgetRenderer* Renderer = new FWidgetRenderer(true);
		Renderer->SetIsPrepassNeeded(true);
		// The first draw loads the font glyphs; only the second shows the text.
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			Renderer->DrawWidget(Target.Get(), Editor, CaptureSize, 0.f);
			FlushRenderingCommands();
		}
		BeginCleanup(Renderer);

		TArray<FColor> Pixels;
		if (!Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels))
		{
			UE_LOG(LogSeikanKyubinEditor, Warning, TEXT("%s: reading the render target failed."), CaptureCargoMapCommand);
			return;
		}
		for (FColor& Pixel : Pixels)
		{
			Pixel.A = 255;
		}
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(int32(CaptureSize.X), int32(CaptureSize.Y), Pixels, Png);
		if (FFileHelper::SaveArrayToFile(Png, *Args[1]))
		{
			UE_LOG(LogSeikanKyubinEditor, Display, TEXT("%s: wrote %s"), CaptureCargoMapCommand, *Args[1]);
		}
		else
		{
			UE_LOG(LogSeikanKyubinEditor, Warning, TEXT("%s: could not write %s"), CaptureCargoMapCommand, *Args[1]);
		}
	}
}

void FSeikanKyubinEditorModule::StartupModule()
{
	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	PropertyEditor.RegisterCustomClassLayout(TEXT("SKKBShipTuning"),
		FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBShipTuningCustomization::MakeInstance));
	PropertyEditor.RegisterCustomClassLayout(TEXT("SKKBScoreTuning"),
		FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBScoreTuningCustomization::MakeInstance));
	PropertyEditor.RegisterCustomClassLayout(TEXT("SKKBExpresswayTuning"),
		FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBExpresswayTuningCustomization::MakeInstance));

	// The expressway's shape drag handles: a component visualizer on the marker component its actor owns.
	if (GUnrealEd)
	{
		GUnrealEd->RegisterComponentVisualizer(USKKBExpresswayShapeHandles::StaticClass()->GetFName(),
			MakeShared<FSKKBExpresswayShapeVisualizer>());
		GUnrealEd->RegisterComponentVisualizer(UShootingGateShapeComponent::StaticClass()->GetFName(),
			MakeShared<FSKKBShootingGateVisualizer>());
	}

	if (FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->RegisterNomadTabSpawner(CargoMapTabId, FOnSpawnTab::CreateStatic(&SpawnCargoMapTab))
			.SetDisplayName(INVTEXT("Cargo Map"))
			.SetGroup(WorkspaceMenu::GetMenuStructure().GetToolsCategory());
	}
	IConsoleManager::Get().RegisterConsoleCommand(OpenCargoMapCommand, TEXT("Opens the Cargo Map tab."),
		FConsoleCommandDelegate::CreateStatic(&OpenCargoMap));
	IConsoleManager::Get().RegisterConsoleCommand(CaptureCargoMapCommand,
		*FString::Printf(TEXT("%s: renders the Cargo Map tab of a stellar system, with that item selected (kind: the cargo definition of that area) and those layers hidden, off screen at 1280x720 into a PNG."), CaptureCargoMapUsage),
		FConsoleCommandWithArgsDelegate::CreateStatic(&CaptureCargoMap));
}

void FSeikanKyubinEditorModule::ShutdownModule()
{
	IConsoleManager::Get().UnregisterConsoleObject(OpenCargoMapCommand, false);
	IConsoleManager::Get().UnregisterConsoleObject(CaptureCargoMapCommand, false);
	if (FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(CargoMapTabId);
	}

	// The visualizer class lives in this module, so it must go before the module unloads.
	if (GUnrealEd)
	{
		GUnrealEd->UnregisterComponentVisualizer(USKKBExpresswayShapeHandles::StaticClass()->GetFName());
		GUnrealEd->UnregisterComponentVisualizer(UShootingGateShapeComponent::StaticClass()->GetFName());
	}

	if (FModuleManager::Get().IsModuleLoaded(TEXT("PropertyEditor")))
	{
		FPropertyEditorModule& PropertyEditor = FModuleManager::GetModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		PropertyEditor.UnregisterCustomClassLayout(TEXT("SKKBShipTuning"));
		PropertyEditor.UnregisterCustomClassLayout(TEXT("SKKBScoreTuning"));
		PropertyEditor.UnregisterCustomClassLayout(TEXT("SKKBExpresswayTuning"));
	}
}

IMPLEMENT_MODULE(FSeikanKyubinEditorModule, SeikanKyubinEditor)

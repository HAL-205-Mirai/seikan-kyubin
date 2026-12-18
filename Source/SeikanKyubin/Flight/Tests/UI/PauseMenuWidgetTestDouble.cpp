#include "Flight/Tests/UI/PauseMenuWidgetTestDouble.h"

#include "Blueprint/WidgetTree.h"
#include "Components/VerticalBox.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Input/FlightInputSettings.h"
#include "UI/Button/Tests/SKKBButtonWidgetTestDouble.h"
#include "UI/Components/Tests/SKKBSettingRowWidgetTestDouble.h"

void UPauseMenuWidgetTestDouble::Assemble()
{
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Column;

	const TArray<FText> OnOff = { FText::FromString(TEXT("On")), FText::FromString(TEXT("Off")) };
	USKKBSettingRowWidgetTestDouble* InvertRow = WidgetTree->ConstructWidget<USKKBSettingRowWidgetTestDouble>(USKKBSettingRowWidgetTestDouble::StaticClass(), TEXT("Row_InvertY"));
	InvertRow->Assemble(OnOff);
	Row_InvertY = InvertRow;
	USKKBSettingRowWidgetTestDouble* FullscreenRow = WidgetTree->ConstructWidget<USKKBSettingRowWidgetTestDouble>(USKKBSettingRowWidgetTestDouble::StaticClass(), TEXT("Row_Fullscreen"));
	FullscreenRow->Assemble(OnOff);
	Row_Fullscreen = FullscreenRow;

	USKKBButtonWidgetTestDouble* Resume = WidgetTree->ConstructWidget<USKKBButtonWidgetTestDouble>(USKKBButtonWidgetTestDouble::StaticClass(), TEXT("Btn_Resume"));
	Resume->Assemble();
	Resume->RunInitialized();
	Btn_Resume = Resume;
	USKKBButtonWidgetTestDouble* Quit = WidgetTree->ConstructWidget<USKKBButtonWidgetTestDouble>(USKKBButtonWidgetTestDouble::StaticClass(), TEXT("Btn_Quit"));
	Quit->Assemble();
	Quit->RunInitialized();
	Btn_Quit = Quit;

	for (UWidget* Part : TArray<UWidget*>{ Row_InvertY, Row_Fullscreen, Btn_Resume, Btn_Quit })
	{
		Column->AddChild(Part);
	}

	ULocalPlayer* Player = NewObject<ULocalPlayer>(GEngine, ULocalPlayer::StaticClass());
	Settings = NewObject<UFlightInputSettings>(Player);
}

USKKBSettingRowWidgetTestDouble* UPauseMenuWidgetTestDouble::GetInvertRow() const
{
	return Cast<USKKBSettingRowWidgetTestDouble>(Row_InvertY);
}

USKKBSettingRowWidgetTestDouble* UPauseMenuWidgetTestDouble::GetFullscreenRow() const
{
	return Cast<USKKBSettingRowWidgetTestDouble>(Row_Fullscreen);
}

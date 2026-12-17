#include "UI/Hud/SKKBHudControlHintsWidget.h"

#include "Components/PanelWidget.h"

void USKKBHudControlHintsWidget::SetReveal(float Opacity)
{
	if (Rows)
	{
		Rows->SetRenderOpacity(Opacity);
	}
}

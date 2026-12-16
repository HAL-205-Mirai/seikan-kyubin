#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Record/SKKBRecordTypes.h"
#include "Styling/SlateBrush.h"
#include "SKKBOnlineBadgeWidget.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;
class USKKBRecordSubsystem;

/** The online badge of the main menu: shows whether the record server is reachable, from the record subsystem's online state. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBOnlineBadgeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Shown while the record server is online. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Badge")
	TObjectPtr<UTexture2D> OnlineIcon;

	/** Shown in every other state. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Badge")
	TObjectPtr<UTexture2D> OfflineIcon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Badge")
	FText OnlineText = NSLOCTEXT("SKKBOnlineBadge", "Online", "ONLINE");

	/** Offline and Misconfigured. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Badge")
	FText OfflineText = NSLOCTEXT("SKKBOnlineBadge", "Offline", "OFFLINE");

	/** Unknown: no answer from the server yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Badge")
	FText CheckingText = NSLOCTEXT("SKKBOnlineBadge", "Checking", "CHECKING\u2026");

	/** Disabled in a game build: Secrets.ini is missing or broken, and staff must see it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Badge")
	FText NoRecordText = NSLOCTEXT("SKKBOnlineBadge", "NoRecord", "NO RECORD");

	/** The theme palette name of the online icon and text. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Badge", meta=(GetOptions="GetThemeTokenOptions"))
	FName OnlineColorToken = TEXT("ink");

	/** The theme palette name of the icon and text in every state but Online. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Badge", meta=(GetOptions="GetThemeTokenOptions"))
	FName OfflineColorToken = TEXT("ink");

	/**
	 * Shows one state: the icon, the text and the colour of its row, and the designer's visibility.
	 * Disabled in the editor collapses the whole badge instead.
	 */
	UFUNCTION(BlueprintCallable, Category="Badge")
	void ApplyState(ESKKBOnlineState State);

protected:
	UPROPERTY(BlueprintReadOnly, Category="Badge", meta=(BindWidgetOptional))
	TObjectPtr<UImage> Img_Status;

	UPROPERTY(BlueprintReadOnly, Category="Badge", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Status;

	/** The owning game instance's record subsystem; null without one. The tests override this. */
	virtual USKKBRecordSubsystem* FindRecordSubsystem() const;

	/** Test seam for the Disabled rule: the editor hides the badge, a game build shows NO RECORD. */
	virtual bool IsEditorSession() const { return GIsEditor; }

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UFUNCTION()
	void HandleOnlineStateChanged(ESKKBOnlineState State);

	UFUNCTION()
	void HandlePaletteChanged();

private:
	UFUNCTION()
	TArray<FName> GetThemeTokenOptions() const;

	void ApplyTheme();
	void CaptureDesignerVisibility();
	void CaptureDesignerIcon();
	void UnbindRecordSubsystem();

	TWeakObjectPtr<USKKBRecordSubsystem> BoundSubsystem;

	/** The icon brush the widget blueprint set, taken before the first state overrides it; a state without an icon shows it. */
	UPROPERTY(Transient)
	FSlateBrush DesignerIconBrush;
	bool bDesignerIconCaptured = false;

	/** The state last shown (or hidden by the editor rule); the palette change colours by it. */
	ESKKBOnlineState ShownState = ESKKBOnlineState::Unknown;
	bool bHasShownState = false;

	/** What the widget blueprint set, restored by every shown state. */
	ESlateVisibility DesignerVisibility = ESlateVisibility::SelfHitTestInvisible;
	bool bHiddenByBadge = false;
};

#if !UE_BUILD_SHIPPING
namespace SKKBOnlineBadgePreview
{
	/** skkb.RecordUi.PreviewBadge <Online|Offline|Unknown|Misconfigured|Disabled>: ApplyState on every badge of the world. */
	void PreviewBadge(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out);
}
#endif

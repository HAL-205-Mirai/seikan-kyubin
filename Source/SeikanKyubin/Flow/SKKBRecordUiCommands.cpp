#include "Engine/World.h"
#include "Flow/SKKBResultCardWidget.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"

#if !UE_BUILD_SHIPPING

// Console commands of the record UI. One static handler per command, each with its own FAutoConsoleCommand below.
namespace
{
	/** skkb.RecordUi.PreviewCard <code> <url> [pending]: stamps a synthetic record on every result card of the world. */
	void SKKBRecordUiPreviewCard(const TArray<FString>& RecordUiArgs, UWorld* RecordUiWorld, FOutputDevice& RecordUiOut)
	{
		const bool bRecordUiPending = RecordUiArgs.Num() == 3 && RecordUiArgs[2].Equals(TEXT("pending"), ESearchCase::IgnoreCase);
		if (RecordUiArgs.Num() != 2 && !bRecordUiPending)
		{
			RecordUiOut.Log(TEXT("Usage: skkb.RecordUi.PreviewCard <code> <url> [pending]"));
			return;
		}

		int32 RecordUiStamped = 0;
		if (RecordUiWorld)
		{
			for (TObjectIterator<USKKBResultCardWidget> RecordUiIt; RecordUiIt; ++RecordUiIt)
			{
				if (RecordUiIt->GetWorld() == RecordUiWorld)
				{
					RecordUiIt->StampPreview(RecordUiArgs[0], RecordUiArgs[1], bRecordUiPending);
					++RecordUiStamped;
				}
			}
		}
		if (RecordUiStamped == 0)
		{
			RecordUiOut.Log(TEXT("No result card in this world. Open the result screen first."));
		}
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice SKKBRecordUiPreviewCardCommand(
		TEXT("skkb.RecordUi.PreviewCard"),
		TEXT("skkb.RecordUi.PreviewCard <code> <url> [pending] stamps a play code and its QR on every result card, without the server."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&SKKBRecordUiPreviewCard));
}

#endif

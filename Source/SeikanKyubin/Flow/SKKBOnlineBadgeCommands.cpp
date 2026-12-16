#include "Flow/SKKBOnlineBadgeWidget.h"

#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/OutputDevice.h"
#include "UObject/UObjectIterator.h"

#if !UE_BUILD_SHIPPING

namespace
{
	const TCHAR* SKKBOnlineBadgeUsage = TEXT("Usage: skkb.RecordUi.PreviewBadge <Online|Offline|Unknown|Misconfigured|Disabled>");

	struct FSKKBOnlineBadgeCommandName
	{
		const TCHAR* Name;
		ESKKBOnlineState State;
	};

	/** The documented states, as the usage text lists them. The reflected enum is not used: UE adds a synthetic _MAX entry to it. */
	const FSKKBOnlineBadgeCommandName SKKBOnlineBadgeCommandNames[] = {
		{ TEXT("Online"), ESKKBOnlineState::Online },
		{ TEXT("Offline"), ESKKBOnlineState::Offline },
		{ TEXT("Unknown"), ESKKBOnlineState::Unknown },
		{ TEXT("Misconfigured"), ESKKBOnlineState::Misconfigured },
		{ TEXT("Disabled"), ESKKBOnlineState::Disabled },
	};

	/** One of the five documented names, ignoring case; false for anything else. */
	bool ParseSKKBOnlineBadgeState(const FString& Name, ESKKBOnlineState& OutState)
	{
		for (const FSKKBOnlineBadgeCommandName& BadgeCommandName : SKKBOnlineBadgeCommandNames)
		{
			if (Name.Equals(BadgeCommandName.Name, ESearchCase::IgnoreCase))
			{
				OutState = BadgeCommandName.State;
				return true;
			}
		}
		return false;
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice SKKBOnlineBadgePreviewCommand(
		TEXT("skkb.RecordUi.PreviewBadge"),
		TEXT("skkb.RecordUi.PreviewBadge <Online|Offline|Unknown|Misconfigured|Disabled> shows that state on every online badge."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&SKKBOnlineBadgePreview::PreviewBadge));
}

void SKKBOnlineBadgePreview::PreviewBadge(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
{
	ESKKBOnlineState BadgeState;
	if (Args.Num() != 1 || !ParseSKKBOnlineBadgeState(Args[0], BadgeState))
	{
		Out.Log(SKKBOnlineBadgeUsage);
		return;
	}

	if (World == nullptr)
	{
		// A badge outside any world also has a null world; it must not count as being in this one.
		Out.Log(TEXT("skkb.RecordUi.PreviewBadge: no world to look in"));
		return;
	}

	int32 BadgeCount = 0;
	for (TObjectIterator<USKKBOnlineBadgeWidget> BadgeIt; BadgeIt; ++BadgeIt)
	{
		if (!BadgeIt->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && BadgeIt->GetWorld() == World)
		{
			BadgeIt->ApplyState(BadgeState);
			++BadgeCount;
		}
	}
	if (BadgeCount == 0)
	{
		Out.Log(TEXT("skkb.RecordUi.PreviewBadge: no online badge in this world"));
		return;
	}
	Out.Logf(TEXT("skkb.RecordUi.PreviewBadge: %s on %d badge(s)"), *Args[0], BadgeCount);
}

#endif

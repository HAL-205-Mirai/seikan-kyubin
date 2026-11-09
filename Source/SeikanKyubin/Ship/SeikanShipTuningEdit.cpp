#include "Ship/SeikanShipTuningEdit.h"

#include "Ship/SeikanShipTuning.h"
#include "UObject/Package.h"
#include "UObject/UObjectBaseUtility.h"

#if WITH_EDITOR
#include "CoreGlobals.h"
#include "Editor.h"
#include "Modules/ModuleManager.h"
#include "ScopedTransaction.h"
#endif

namespace
{
#if WITH_EDITOR
	/**
	 * Whether a Tune write may claim that Tuning's package can be saved: the object is not transient anywhere on its
	 * outer chain, its package is a real (not PIE, not /Script, not cooked) package, and the editor is not in one of
	 * the states MarkPackageDirty refuses (commandlet, loading, reloading, transacting). GIsPlayInEditorWorld is the
	 * one MarkPackageDirty condition deliberately not checked: a PIE console command always sets it (spec 4.7).
	 */
	bool IsSaveablePackage(const UFlightControlTuning& Tuning, UPackage*& OutPackage)
	{
		OutPackage = nullptr;
		bool bTransient = false;
		for (const UObjectBaseUtility* Object = &Tuning; Object && !bTransient; Object = Object->GetOuter())
		{
			bTransient = Object->HasAnyFlags(RF_Transient);
		}

		UPackage* Package = Tuning.GetPackage();
		if (!Package || bTransient
			|| Package->HasAnyPackageFlags(PKG_PlayInEditor)
			|| Package->GetName().StartsWith(TEXT("/Script"))
			|| IsRunningCommandlet()
			|| IsInAsyncLoadingThread()
			|| UE::GetIsEditorLoadingPackage()
			|| GIsCookerLoadingPackage
			|| IsReloadActive()
			|| GIsTransacting
			|| Package->bIsCookedForEditor)
		{
			return false;
		}

		OutPackage = Package;
		return true;
	}
#endif
}

SeikanShipTuningEdit::FScopedTuneTransaction::FScopedTuneTransaction(UFlightControlTuning& Tuning)
{
#if WITH_EDITOR
	UPackage* Package = nullptr;
	// FScopedTransaction ensures !GIsTransacting; check the same conditions first so a refusal never opens one.
	if (GIsEditor && GEditor && GEditor->CanTransact() && !GIsTransacting && IsSaveablePackage(Tuning, Package))
	{
		Transaction = MakeUnique<FScopedTransaction>(FText::FromString(TEXT("seikan.Tune")));
		// Record the asset as it is before the caller writes: that snapshot is what Ctrl+Z restores. false: the
		// dirty flag is CommitEdit's job, below.
		Tuning.Modify(false);
	}
#else
	(void)Tuning;
#endif
}

SeikanShipTuningEdit::FScopedTuneTransaction::~FScopedTuneTransaction() = default;

bool SeikanShipTuningEdit::CommitEdit(UFlightControlTuning& Tuning)
{
#if WITH_EDITOR
	if (GIsEditor)
	{
		// The engine's own dirtying path refuses a transient object anywhere on the outer chain, a PIE package's
		// dirty bit (which cannot be saved), a cooked package, and the loading/transacting states; none may claim
		// persistence (spec 4.7). Such an edit still normalises and counts below, but only in memory.
		UPackage* Package = nullptr;
		const bool bSaveablePackage = IsSaveablePackage(Tuning, Package);
		if (bSaveablePackage)
		{
			// MarkPackageDirty() would also refuse while GIsPlayInEditorWorld is set, and a PIE console command runs
			// in exactly that state. Set the flag directly and announce it the way MarkPackageDirty would.
			const bool bWasDirty = Package->IsDirty();
			Package->SetDirtyFlag(true);
			Package->PackageMarkedDirtyEvent.Broadcast(Package, bWasDirty);
		}

		// Refresh open details panels, and let PostEditChangeProperty normalise and count the edit on a
		// USeikanShipTuning. Calling NotifyEdited here as well would count one Tune as two edits.
		Tuning.PostEditChange();
		return bSaveablePackage && Package->IsDirty();
	}
#endif

	// A packaged Development build can run seikan.Tune but has no asset to save: bumping the edit version is what
	// makes the ships re-apply the numbers.
	if (USeikanShipTuning* Numbers = Cast<USeikanShipTuning>(&Tuning))
	{
		Numbers->NotifyEdited();
	}
	return false;
}

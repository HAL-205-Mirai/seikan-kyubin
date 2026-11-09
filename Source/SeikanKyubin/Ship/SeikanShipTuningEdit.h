#pragma once

#include "CoreMinimal.h"

class FScopedTransaction;
class UFlightControlTuning;

/**
 * Announces a write seikan.Tune made outside the editor's property system so the editor treats it like a
 * details-panel edit (spec 4.7). The editor's property system is not involved in the write, so nothing would
 * otherwise normalise the derived values, count the edit, refresh open details panels or mark the asset unsaved.
 */
namespace SeikanShipTuningEdit
{
	/**
	 * The undo step one seikan.Tune write runs in. In the editor it opens one transaction named "seikan.Tune" and
	 * records Tuning before the caller writes to it, so Ctrl+Z restores the value and the asset re-applies through
	 * PostEditUndo (one more edit, one more version bump). Only the tuning is modified; PIE actors never are (the PIE
	 * undo buffer is wiped at PIE end). A no-op outside the editor and for a tuning whose package cannot be saved.
	 */
	class SEIKANKYUBIN_API FScopedTuneTransaction
	{
	public:
		explicit FScopedTuneTransaction(UFlightControlTuning& Tuning);
		~FScopedTuneTransaction();

		FScopedTuneTransaction(const FScopedTuneTransaction&) = delete;
		FScopedTuneTransaction& operator=(const FScopedTuneTransaction&) = delete;

	private:
#if WITH_EDITOR
		TUniquePtr<FScopedTransaction> Transaction;
#endif
	};

	/**
	 * Commits an edit already written to Tuning: on a USeikanShipTuning, restores the derived values and counts one
	 * edit; in the editor, marks the asset's package unsaved and refreshes open details panels. The write itself runs
	 * inside FScopedTuneTransaction, so a Tune undoes like a details-panel edit.
	 *
	 * Returns whether the package is now unsaved. False in a packaged build, where there is no asset to save and the
	 * edit only lives in memory. An object that is transient anywhere on its outer chain, or whose package is a PIE
	 * package, inside /Script or cooked, is never marked dirty; nor is any package while a commandlet runs, during
	 * undo/redo replay (GIsTransacting), or while the editor is loading or reloading (the same conditions
	 * MarkPackageDirty checks, except GIsPlayInEditorWorld, which a PIE console command always sets and a Tune must
	 * bypass).
	 */
	SEIKANKYUBIN_API bool CommitEdit(UFlightControlTuning& Tuning);
}

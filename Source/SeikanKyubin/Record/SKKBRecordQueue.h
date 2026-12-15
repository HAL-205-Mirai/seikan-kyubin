#pragma once

#include "CoreMinimal.h"
#include "Record/SKKBRecordTypes.h"
#include "Templates/Function.h"

struct FSKKBRecordFileOps
{
	/** Create parents and write new UTF-8 via OpenWrite. Never truncate a name that the lookup sees: this
	 *  relies on a single writer and on a listing that reported the name. True requires write and Flush(true)
	 *  success. False can leave complete bytes. */
	TFunction<bool(const FString& Path, const FString& Text)> WriteText;
	/** Return the platform DeleteFile result. Report actual failures, even during cleanup. */
	TFunction<bool(const FString& Path)> Delete;
	/** List file names in Dir. Missing directories succeed with an empty list. False means the listing may be
	 *  incomplete: the Win64 default detects Windows enumeration failures, other platforms cannot. */
	TFunction<bool(const FString& Dir, TArray<FString>& OutFileNames)> List;
	/** Append a UTF-8 line with newline via FFileHelper. False means the append failed. */
	TFunction<bool(const FString& Path, const FString& Line)> AppendLine;
	/** LoadFileToString fills Text on success. False for a listed file means unknown contents, never absence. */
	TFunction<bool(const FString& Path, FString& Text)> ReadText;
};

enum class ESKKBRetireResult : uint8
{
	Retired,    // No pending versions remain.
	MarkerKept, // A terminal version protects any remaining siblings.
	AtRisk,     // No terminal version verified. A restart might upload the play again.
};

/** Single writer per Root/<dev|prod>. Empty operations take platform defaults. */
class SEIKANKYUBIN_API FSKKBRecordQueue
{
public:
	/** Use Root/<dev|prod>/{pending,dropped}/<canonical-guid>.<seq>.json and issued-codes.txt.
	 *  <id> is a lowercase hyphenated GUID; <seq> is 1-18 positive decimal digits with no leading zero and
	 *  is one more than the highest sequence seen for that ID in either folder or attempted in this process.
	 *  Legacy unnumbered names and their staging copies are warned about once per load and left alone; other
	 *  names are ignored. See Record/README.md "Files and recovery". Missing operations use the defaults above. */
	FSKKBRecordQueue(const FString& Root, ESKKBRecordEnvironment Environment, FSKKBRecordFileOps Ops = {});

	/** Return the per-user SeikanKyubin/RecordQueue root. */
	static FString DefaultRoot();

	/** Accept only valid submitting or queued plays for this environment without a valid terminal version.
	 *  False on refusal, incomplete scan, sequence exhaustion or write failure. Unknown files block pruning;
	 *  prune older valid copies only after success, stopping at the first failed delete. */
	bool SavePending(const FSKKBPlayData& Play);

	/** Scan, write the confirmed done copy, then rescan. Stop on unknown files or incomplete scans; a failed
	 *  scan before the write writes no marker and returns AtRisk, so a surviving submitting copy can upload
	 *  again after a restart. Stop without deleting on an unexpected pending sibling. An archive allows
	 *  clearing all pending copies. Otherwise delete live and invalid siblings in order, then older markers,
	 *  stopping at the first failed delete. Re-list before deleting the best done or, failing that, the
	 *  newest valid live copy. */
	ESKKBRetireResult RetireAcknowledged(const FSKKBPlayData& Play);

	/** Archive a rejected play with error and UTC time. Only a successful write allows pending cleanup and
	 *  returns true; cleanup continues after failed deletes. */
	bool MoveToDropped(const FSKKBPlayData& Play, const FString& ServerError);

	/** A reported incomplete scan returns nothing and deletes nothing; the Win64 default reports enumeration
	 *  failures, other platforms may not. For each ID, in priority order,
	 *  1. Defer unreadable versions and all siblings.
	 *  2. A valid archive clears pending versions.
	 *  3. A valid done triggers marker-last retirement.
	 *  4. Return the newest valid live copy and prune older valid copies, stopping at the first failed
	 *     delete. Unknown files block pruning; keep and log invalid files.
	 *  5. If all are invalid, log and keep each one. Invalid-file Errors cover only live and all-invalid
	 *     groups, after unknown and terminal handling. Sort results by creation time then ID. */
	TArray<FSKKBPlayData> LoadPending();

	/** Append Code on a fresh history line, returning false on append failure. */
	bool AppendIssuedCode(const FString& Code);

	/** Reserve history plus the codes of every valid version without cleanup. Missing history is empty.
	 *  Unreadable history or an incomplete listing returns false with one Error and leaves OutCodes partial.
	 *  The caller must then disable venue issuance for the session and ignore OutCodes. */
	bool LoadIssuedCodes(TSet<FString>& OutCodes) const;

	/** Return the environment directory under Root. */
	FString GetEnvironmentDir() const;

private:
	struct FRecordGroup;
	bool Scan(TMap<FString, FRecordGroup>& RecordGroups, const FString& RecordOnlyId = {},
		TArray<FString>* RecordLegacy = nullptr) const;
	bool Prepare(const FSKKBPlayData& RecordPlay, FRecordGroup& RecordGroup, FString& RecordName,
		bool bRecordAcknowledged = false);
	bool DeleteVersion(const FString& RecordPath) const;
	void CleanDropped(const FRecordGroup& RecordGroup) const;
	void CleanOlder(const FRecordGroup& RecordGroup, int64 RecordBefore) const;
	bool Retire(const FString& RecordId, const FRecordGroup& RecordGroup) const;

	FString GetPendingDir() const;
	FString GetDroppedDir() const;
	FString GetIssuedCodesPath() const;

	ESKKBRecordEnvironment Environment;
	FSKKBRecordFileOps Ops;
	FString EnvironmentDir;
	mutable TMap<FString, int64> RecordHighestSeen;
};

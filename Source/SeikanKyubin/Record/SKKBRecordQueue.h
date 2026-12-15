#pragma once

#include "CoreMinimal.h"
#include "Record/SKKBRecordTypes.h"
#include "Templates/Function.h"

/** File operations the queue uses; tests replace them to make a step fail. */
struct FSKKBRecordFileOps
{
	/** Writes Text to Path, replacing the whole file. Default: SaveStringToFile, ForceUTF8WithoutBOM. */
	TFunction<bool(const FString& Path, const FString& Text)> WriteText;

	/** Replaces From with To. Default: MoveFileExW on Win64, IFileManager::Move elsewhere. */
	TFunction<bool(const FString& From, const FString& To)> Replace;

	/** Deletes Path; missing files may make it fail. Default: IFileManager::Delete(quiet). */
	TFunction<bool(const FString& Path)> Delete;

	/** Appends Line and a newline. Default: SaveStringToFile(Line + "\n", ForceUTF8WithoutBOM, append). */
	TFunction<bool(const FString& Path, const FString& Line)> AppendLine;

	/** Reads Path for the issued-history tail check. Default: FFileHelper::LoadFileToString. */
	TFunction<bool(const FString& Path, FString& Text)> ReadText;
};

/**
 * The on-disk copy of the offline queue: Root/<dev|prod>/ holds pending/, dropped/ and issued-codes.txt.
 * Every write goes to a .tmp file first and is then replaced, so a crash leaves the last complete file.
 * The queue never sleeps, never retries a failed disk operation and never touches another environment's folder.
 */
class SEIKANKYUBIN_API FSKKBRecordQueue
{
public:
	/** Root/<dev|prod>/ holds pending/, dropped/ and issued-codes.txt. Empty members of Ops take the defaults. */
	FSKKBRecordQueue(const FString& Root, ESKKBRecordEnvironment Environment, FSKKBRecordFileOps Ops = {});

	/** %LOCALAPPDATA%\SeikanKyubin\RecordQueue: the per-user copy survives a new game build. */
	static FString DefaultRoot();

	/**
	 * pending/<id>.json: writes <id>.json.tmp, then replaces. When a complete tmp from an earlier failed save
	 * already exists, the new copy is staged under <id>.json.new first and the old tmp is retired only after the
	 * new copy is complete. On failure the previous final file stays and a complete tmp is kept for the next
	 * LoadPending to promote.
	 */
	bool SavePending(const FSKKBPlayData& Play);

	bool RemovePending(const FString& RequestId);

	/**
	 * Writes dropped/<id>.json (with server_error and dropped_utc) the same way, then removes the pending
	 * file. False when the dropped file could not be written; the pending file then stays.
	 */
	bool MoveToDropped(const FSKKBPlayData& Play, const FString& ServerError);

	/** Recovers and loads pending/, oldest created_utc first, then request_id. Skips bad files with an Error. */
	TArray<FSKKBPlayData> LoadPending();

	bool AppendIssuedCode(const FString& Code);

	/** issued-codes.txt plus every player_id found in pending/ and dropped/. */
	TSet<FString> LoadIssuedCodes() const;

	FString GetEnvironmentDir() const;

private:
	/** True, with one Error, when Play belongs to an environment other than this queue's. */
	bool IsWrongEnvironment(const FSKKBPlayData& Play) const;

	/** Deletes pending/<id>.json.tmp when it exists; false when it exists and cannot be deleted. */
	bool RetirePendingTemp(const FString& RequestId);

	FString GetPendingDir() const;
	FString GetDroppedDir() const;
	FString GetIssuedCodesPath() const;
	FString GetPendingPath(const FString& RequestId) const;
	FString GetPendingTempPath(const FString& RequestId) const;
	FString GetPendingStagingPath(const FString& RequestId) const;
	FString GetDroppedPath(const FString& RequestId) const;
	FString GetDroppedTempPath(const FString& RequestId) const;

	ESKKBRecordEnvironment Environment;
	FSKKBRecordFileOps Ops;
	FString EnvironmentDir;
};

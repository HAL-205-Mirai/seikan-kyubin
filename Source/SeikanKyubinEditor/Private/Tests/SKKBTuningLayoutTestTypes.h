#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Score/SKKBScoreTuning.h"
#include "Ship/SKKBShipTuning.h"
#include "SKKBTuningLayoutTestTypes.generated.h"

/**
 * Test-only fields: categories neither tuning struct uses at this base yet. The #40 camera and speed-effect
 * fields are the first real ones; these pin the classification rules until they land.
 */
USTRUCT()
struct FSKKBTuningLayoutTestParams
{
	GENERATED_BODY()

	/** Speed effects: goes to Effects / Trail. */
	UPROPERTY(EditAnywhere, Category = "Ship|Speed Effects")
	float TrailWidthM = 1.f;

	/** Speed effects: goes to Effects / Speed Lines. */
	UPROPERTY(EditAnywhere, Category = "Ship|Speed Effects")
	float DustWidthM = 1.f;

	/** Speed effects without a known subgroup prefix: goes to Effects / Other. */
	UPROPERTY(EditAnywhere, Category = "Ship|Speed Effects")
	float SparkleValue = 1.f;

	/** A category the layout does not know: goes to Other in its struct's group. */
	UPROPERTY(EditAnywhere, Category = "Unlisted")
	float UnlistedValue = 1.f;

	/** The scout model's wings: goes to ModelMotion / Wings. */
	UPROPERTY(EditAnywhere, Category = "Ship|Model Motion")
	float WingSwingTestValue = 1.f;

	/** The scout radar: goes to ModelMotion / Radar. */
	UPROPERTY(EditAnywhere, Category = "Ship|Model Motion")
	float DishTestValue = 1.f;

	/** Ship|Model Motion without a known subgroup prefix: goes to ModelMotion / Other. */
	UPROPERTY(EditAnywhere, Category = "Ship|Model Motion")
	float ModelMotionUnlistedValue = 1.f;

	/** The scout model's glow: goes to Effects / Glow. */
	UPROPERTY(EditAnywhere, Category = "Ship|Glow")
	float GlowTestValue = 1.f;

	/** The exhaust flame (#74): goes to Effects / Exhaust. */
	UPROPERTY(EditAnywhere, Category = "Ship|Exhaust")
	float ExhaustTestValue = 1.f;

	/** The drift boost's flame tint (#74): goes to Effects / DriftBoost. */
	UPROPERTY(EditAnywhere, Category = "Ship|DriftBoost")
	float DriftBoostTestValue = 1.f;

	/** The drift charge's sphere (#74): goes to Effects / DriftCharge. */
	UPROPERTY(EditAnywhere, Category = "Ship|DriftCharge")
	float DriftChargeTestValue = 1.f;
};

/**
 * Test-only ship tuning with a field whose original Category is the layout's own output category Size. The
 * details layout must keep Size visible: the three ship fields once, and this field once in Size/Other.
 */
UCLASS()
class USKKBTuningLayoutSizeCollisionTuning : public USKKBShipTuning
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Size")
	float CollidingSizeValue = 1.f;

	/** Not editable: the details view makes no row, so the layout must neither ask for a handle nor report it. */
	UPROPERTY()
	int32 NotEditableValue = 1;

	/** EditDefaultsOnly is hidden on an instance, and the asset is an instance: no row. */
	UPROPERTY(EditDefaultsOnly, Category = "Ship")
	float HiddenOnInstanceValue = 1.f;

	/** An inline edit condition is a checkbox for another row, not a row of its own: no row. */
	UPROPERTY(EditAnywhere, meta = (InlineEditConditionToggle))
	bool bEnableSomething = false;
};

/** Test-only score tuning with a field whose original Category is the score layout's output group Combo. */
UCLASS()
class USKKBTuningLayoutScoreCollisionTuning : public USKKBScoreTuning
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Combo")
	float CollidingComboValue = 1.f;
};

/**
 * Test-only tuning that lacks the Score struct: the score customization's required handle is invalid. The
 * customization must log and leave the default layout alone, so this field keeps its default row.
 */
UCLASS()
class USKKBTuningLayoutNoScoreTuning : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The default row the score layout must not hide when its required handle is invalid. */
	UPROPERTY(EditAnywhere, Category = "TestDefault")
	float DefaultValue = 1.f;
};

/**
 * Test-only tuning that lacks the Control and Body structs: the ship customization's required handles are invalid.
 * The customization must log and leave the default layout alone, so this field keeps its default row.
 */
UCLASS()
class USKKBTuningLayoutNoStructsTuning : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The default row the ship layout must not hide when its required handles are invalid. */
	UPROPERTY(EditAnywhere, Category = "TestDefault")
	float DefaultValue = 1.f;
};

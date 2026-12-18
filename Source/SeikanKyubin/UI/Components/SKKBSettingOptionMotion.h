#pragma once

#include "CoreMinimal.h"
#include "SKKBSettingOptionMotion.generated.h"

/** The scale of one setting option: compressed while pressed, a rebound after the release. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBSettingOptionMotion
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Press")
	float PressScale = 0.94f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Press")
	float PressSeconds = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rebound")
	float ReboundScale = 1.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rebound")
	float ReboundSeconds = 0.07f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rebound")
	float SettleSeconds = 0.10f;

	/** Shrinks from the current scale to the press scale, then holds. */
	void Press();

	/** Rebounds from the press scale to 1. */
	void Release();

	/** Scale 1 at once. */
	void Cancel();

	/** Steps the motion; false when nothing changed. */
	bool Advance(float DeltaSeconds);

	float GetScale() const { return Scale; }
	bool IsPressed() const { return Mode == EMode::Pressing; }

private:
	enum class EMode : uint8 { Idle, Pressing, Releasing };

	EMode Mode = EMode::Idle;
	float ElapsedSeconds = 0.f;
	float StartScale = 1.f;
	float Scale = 1.f;
};

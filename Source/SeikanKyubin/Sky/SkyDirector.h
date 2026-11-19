#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sky/SkyBlendMath.h"
#include "SkyDirector.generated.h"

class AExponentialHeightFog;
class AStellarSystemActor;
class APlayerController;
class UCanvas;
class UMaterialParameterCollection;

/** What the editor viewport shows; play ignores it. */
UENUM(BlueprintType)
enum class ESkyEditorPreview : uint8
{
	FollowViewportCamera UMETA(DisplayName="Follow viewport camera"),
	CollectionDefaults UMETA(DisplayName="Collection defaults"),
	Slot0 UMETA(DisplayName="Slot 0 (Systems[0])"),
	Slot1 UMETA(DisplayName="Slot 1 (Systems[1])"),
	Slot2 UMETA(DisplayName="Slot 2 (Systems[2])"),
};

/**
 * Blends the space sky between stellar systems: writes MPC_Sky's SkyWeight0..2 from the camera's distance to each system.
 * Selected in the editor, it draws each system's origin, the blend points between each pair, and a weight and distance label per system.
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ASkyDirector : public AActor
{
	GENERATED_BODY()

public:
	ASkyDirector();

	/** The collection that MF_SpaceSky reads; needs the scalars SkyWeight0..2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sky") TObjectPtr<UMaterialParameterCollection> Collection;
	/** Systems in sky slot order: Systems[i] drives SkyWeight<i>. One to three; slots without a system get 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sky") TArray<TObjectPtr<AStellarSystemActor>> Systems;
	/** How far, in cm, the sky of a farther system reaches past the nearest one; 0 switches skies at the midpoint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sky", meta=(ClampMin="0")) float TransitionLengthCm = 15000.f;
	/** Time constant, in seconds, for the sky to follow a change of weights, so a warp fades the sky instead of cutting it; 0 follows at once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sky", meta=(ClampMin="0")) float BlendTimeS = 0.f;
	/** The colour each sky lends to the fog areas, in sky slot order; only its hue counts. White lends none. */
	UPROPERTY(EditAnywhere, Category="Sky") FLinearColor FogTints[SkyBlendMath::SlotCount] = { FLinearColor::White, FLinearColor::White, FLinearColor::White };
	/** The level's height fog, used as distance fog: far bodies fade toward the fog tint of the sky around the camera. Empty leaves the fog alone. */
	UPROPERTY(EditAnywhere, Category="Sky") TObjectPtr<AExponentialHeightFog> DistanceFog;
	/** Luminance of the distance fog's colour; its hue is the fog tint. */
	UPROPERTY(EditAnywhere, Category="Sky", meta=(ClampMin="0")) float DistanceFogBrightness = 0.01f;
	/** Follow viewport camera blends as play does, from the active viewport's camera; any other choice fixes the sky for tuning MPC_Sky. Writes the editor world's collection instance only. */
	UPROPERTY(EditAnywhere, Category="Sky|Editor") ESkyEditorPreview EditorPreviewSlot = ESkyEditorPreview::FollowViewportCamera;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual bool ShouldTickIfViewportsOnly() const override;

	/** The hues of FogTints mixed by the sky weights last written, at luminance 1. */
	FLinearColor GetFogTint() const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
#if WITH_EDITOR
	virtual void PostRegisterAllComponents() override;
	virtual void UnregisterAllComponents(bool bForReregister = false) override;
#endif

private:
	/** Empty when the director can blend; otherwise why it cannot. */
	FString FindSetupProblem() const;
	TArray<float> TargetWeightsAt(const FVector& CameraLocation) const;
	void WriteWeights(TConstArrayView<float> Weights);
	void WriteDistanceFogColour() const;
	void TickPlay(float DeltaSeconds);
	void WriteEditorPreviewWeights();
#if WITH_EDITOR
	void TickEditor();
	void DrawBlendPoints() const;
	void DrawSystemLabels(UCanvas* Canvas, APlayerController* PlayerController) const;

	FDelegateHandle SystemLabelsHandle;
#endif

	TArray<float> CurrentWeights;
	TArray<float> WrittenWeights;
};

#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "Blueprint/UserWidget.h"
#include "Delivery/OrbitSession.h"
#include "DeliveryPrototype.generated.h"
class UStaticMesh;
class UMaterialInterface;
class AShipPawn;
class UDeliveryDistrictPalette;
class APlanetDeliveryDistrict;
struct FStreamableHandle;
class USoundBase;
class UAudioComponent;
class UStaticMeshComponent;
class ADeliveryPrototype;
class USphereComponent;
class UInstancedStaticMeshComponent;

UENUM(BlueprintType)
enum class EDeliveryCargoType : uint8 { Parcel, Food, Fuel, Missile };
UENUM(BlueprintType)
enum class EFlightSkillEvent : uint8 { HighSpeed, Drift, HighSpeedDrift, PrecisionAim, HighSpeedAim, Destruction, NearMiss };

UCLASS()
class FCS_OUTERWILDS_API UDeliveryChallengeSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 BestScore = 0;
};

USTRUCT(BlueprintType)
struct FDeliveryDestination
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<AActor> Planet;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Radius=1000.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Name;
};

UCLASS()
class FCS_OUTERWILDS_API UDeliveryCampaignSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 CompletedMask=0;
};

UCLASS()
class FCS_OUTERWILDS_API UDeliveryUpgradeSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Parts=0;
    UPROPERTY() int32 Engine=0;
    UPROPERTY() int32 Fuel=0;
    UPROPERTY() int32 Cannon=0;
};

UCLASS()
class FCS_OUTERWILDS_API UDeliveryOverlay : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient) TObjectPtr<ADeliveryPrototype> Delivery;
protected:
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
};

UCLASS(Blueprintable)
class FCS_OUTERWILDS_API ADeliveryPrototype : public AActor
{
    GENERATED_BODY()
public:
    ADeliveryPrototype();
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Delivery|Approach") bool bAutoEnterDelivery=true;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Delivery|Approach",meta=(ClampMin="1",ClampMax="2.8")) float AutoDeliveryRangeMultiplier=2.2f;
    bool bAutoDeliverySuppressed=false;

    UFUNCTION(BlueprintPure,Category="Delivery|Progression") int32 GetPlanetBuildingStages(int32 Index) const;
    UFUNCTION(BlueprintPure,Category="Delivery|Progression") bool IsCargoDistrictFull(int32 Index,EDeliveryCargoType Type) const;
    UFUNCTION(BlueprintPure,Category="Delivery|Progression") bool IsPlanetBuiltOut(int32 Index) const { return GetPlanetBuildingStages(Index)>=9; }
    UFUNCTION(BlueprintPure,Category="Delivery|Aim") float GetCargoSpreadRadius() const;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Adventure") bool bEnableAdventure=true;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Adventure") bool bShowMainMenuOnStart=true;
    // Tests use a separate prefix and never overwrite the player's saves.
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Adventure") FString SessionSavePrefix=TEXT("OrbitExpressSession");
    UPROPERTY(BlueprintReadOnly,Category="Adventure") bool bSessionMenuOpen=false;
    UPROPERTY(BlueprintReadOnly,Category="Adventure") bool bSessionStarted=false;
    UPROPERTY(BlueprintReadOnly,Category="Adventure") FString EnvironmentWarning;
    UPROPERTY(BlueprintReadOnly,Category="Adventure") FString NearbyPickupHint;
    UPROPERTY(BlueprintReadOnly,Category="Adventure") float BlackHoleInfluence=0;
    UPROPERTY(BlueprintReadOnly,Category="Adventure") FVector BlackHoleCenter=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly,Category="Adventure") FVector StarCenter=FVector::ZeroVector;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Adventure") float BlackHoleDangerRadius=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Adventure") float BlackHoleCaptureRadius=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Adventure") float StarWarningRadius=0;
    UPROPERTY(BlueprintReadOnly,Category="Adventure") int32 BlackHoleRescues=0;
    UPROPERTY(Transient,BlueprintReadOnly,Category="Adventure") TArray<TObjectPtr<AActor>> ExplorationPickups;
    UPROPERTY(Transient,BlueprintReadOnly,Category="Adventure") TArray<TObjectPtr<AActor>> TrafficShips;
    UFUNCTION(BlueprintCallable,Category="Adventure") void OpenSessionMenu();
    UFUNCTION(BlueprintCallable,Category="Adventure") void CloseSessionMenu();
    UFUNCTION(BlueprintCallable,Category="Adventure") void StartNewSession();
    UFUNCTION(BlueprintCallable,Category="Adventure") bool SaveSession(int32 Slot=0);
    UFUNCTION(BlueprintCallable,Category="Adventure") bool LoadSession(int32 Slot=0);
    UFUNCTION(BlueprintCallable,Category="Adventure") bool ContinueSession();
    UFUNCTION(BlueprintPure,Category="Adventure") bool HasSession(int32 Slot=0) const;
    UFUNCTION(BlueprintPure,Category="Adventure") FString GetSessionDescription(int32 Slot) const;
    UFUNCTION(BlueprintCallable,Category="Adventure") void HandleSessionAction(int32 Action);
    void InitializeAdventure();
    bool TickAdventure(float Dt);
    void RebuildExploration();
    void RespawnAtStation();
    void WriteLegacyProgress();
    bool bAdventureInitialized=false,bSettingsFromSession=false,bNewGameConfirm=false;
    bool bSessionKeyWasDown=false,bQuickSaveWasDown=false;
    float SessionAutosaveClock=0;
    TArray<int32> CollectedPickupIds;
    TArray<FVector> PickupLocations,TrafficStarts,TrafficEnds;
    TArray<float> TrafficPhases;
    UPROPERTY(Transient,BlueprintReadOnly,Category="Adventure") TObjectPtr<UOrbitSessionMenu> SessionMenu;
    UPROPERTY(Transient) TObjectPtr<AActor> SessionCamera;
    UPROPERTY(Transient) TObjectPtr<UOrbitSessionSave> LatestSession;

    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Ship Upgrades") int32 UpgradeParts=0;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Ship Upgrades") int32 EngineLevel=0;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Ship Upgrades") int32 FuelLevel=0;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Ship Upgrades") int32 CannonLevel=0;
    UPROPERTY(BlueprintReadOnly,Category="Ship Upgrades") bool bShowShipyard=false;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ship Upgrades") FString UpgradeSaveSlot=TEXT("OrbitExpressShipUpgrades");
    UFUNCTION(BlueprintCallable,Category="Ship Upgrades") void LoadShipUpgrades();
    UFUNCTION(BlueprintCallable,Category="Ship Upgrades") bool SaveShipUpgrades();
    UFUNCTION(BlueprintCallable,Category="Ship Upgrades") void ToggleShipyard();
    UFUNCTION(BlueprintCallable,Category="Ship Upgrades") bool BuyShipUpgrade(int32 Type);
    UFUNCTION(BlueprintPure,Category="Ship Upgrades") int32 GetShipUpgradeCost(int32 Type) const;
    UFUNCTION(BlueprintPure,Category="Ship Upgrades") int32 GetShipUpgradeLevel(int32 Type) const;
    UFUNCTION(BlueprintCallable,Category="Ship Upgrades") bool FireMiningCannon();
    UFUNCTION(BlueprintCallable,Category="Ship Upgrades") bool ProcessMiningWeaponInput(bool PrimaryHeld,bool PadAimHeld,float PadTrigger);
    UFUNCTION(BlueprintPure,Category="Ship Upgrades") bool CanFireMiningCannon() const;
    UFUNCTION(BlueprintPure,Category="Ship Upgrades") float GetMiningCannonRangeM() const { return CannonLevel>0 ? 200.0f+CannonLevel*200.0f : 0.0f; }
    UPROPERTY(BlueprintReadOnly,Category="Ship Upgrades") int32 CannonShotsFired=0;
    UFUNCTION(BlueprintCallable,Category="Ship Upgrades") void AwardUpgradeParts(int32 Amount);
    void UpdateShipUpgrades(float Dt);
    bool bShipyardKeyWasDown=false;
    bool bWeaponWasInOrbit=false,bPadDeliveryFireWasDown=false,bPadTriggerNeedsRelease=false,bPrimaryNeedsRelease=false;
    float NextMiningCannonTime=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ship Upgrades",meta=(ClampMin="8",ClampMax="100")) float CannonBeamWidthCm=28;
    UPROPERTY(Transient) TObjectPtr<USoundBase> CannonAudio;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Appearance") bool bUsePolygonScene=false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Appearance") TArray<TObjectPtr<UStaticMesh>> StyleAsteroidMeshes;
    bool bPolygonSceneApplied=false;
    void ApplyPolygonScene();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cargo Appearance") TObjectPtr<UStaticMesh> FoodCargoMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cargo Appearance") TObjectPtr<UStaticMesh> FuelCargoMesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cargo Appearance") TObjectPtr<UStaticMesh> MissileCargoMesh;
    // Optional per-level material experiment. Empty fields keep the original planet appearance.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Planet Style Test") TObjectPtr<AActor> StyleTestPlanet;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Planet Style Test") TObjectPtr<UMaterialInterface> StyleTestMaterial;
    bool bPlanetStyleApplied=false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Planet Development") bool bEnablePlanetDevelopment=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Planet Development") TSoftObjectPtr<UDeliveryDistrictPalette> DistrictPalette;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Planet Development", meta=(ClampMin="0.4",ClampMax="5")) float DistrictRiseSeconds=1.8f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Planet Development", meta=(ClampMin="0.7",ClampMax="2")) float DistrictBuildingSize=1.45f;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Planet Development") TArray<TObjectPtr<APlanetDeliveryDistrict>> PlanetDistricts;
    UPROPERTY(BlueprintReadOnly, Category="Planet Development") FString LastDevelopmentMessage;

    UPROPERTY(BlueprintReadOnly, Category="Challenge") bool bResultDismissed=false;
    UFUNCTION(BlueprintCallable, Category="Delivery") void InteractDelivery();
    // F6 compares the new free-flight throwing loop with the original orbit prototype.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Throw Prototype") bool bFreeThrowPrototype=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Throw Prototype", meta=(ClampMin="0.5")) float AimCycleSeconds=1.6f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Throw Prototype", meta=(ClampMin="100")) float ProjectileSpeed=18000.0f;
    UPROPERTY(BlueprintReadOnly, Category="Throw Prototype") float AimCycleTime=0;
    UPROPERTY(BlueprintReadOnly, Category="Throw Prototype") float LastTimingQuality=0;
    UPROPERTY(BlueprintReadOnly, Category="Throw Prototype") int32 TrajectoryMode=0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assist Aim") bool bUseAssistAiming=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assist Aim",meta=(ClampMin="5",ClampMax="40")) float AssistAimConeDeg=18;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assist Aim",meta=(ClampMin="100",ClampMax="5000")) float AssistAimRangeM=2000;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Assist Aim") TArray<TObjectPtr<AActor>> AdditionalAimTargets;
    UPROPERTY(Transient,BlueprintReadOnly,Category="Assist Aim") TObjectPtr<AActor> AssistAimTarget;
    UPROPERTY(BlueprintReadOnly,Category="Assist Aim") FVector AssistAimPoint=FVector::ZeroVector;
    UFUNCTION(BlueprintPure,Category="Assist Aim") bool IsAssistAimLocked() const { return IsValid(AssistAimTarget); }
    UFUNCTION(BlueprintCallable,Category="Assist Aim") void UpdateAssistAim();
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Assist Aim|Rhythm") bool bUseRhythmicAim=true;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Assist Aim|Rhythm",meta=(ClampMin="0.5",ClampMax="8")) float AssistAimPulseSeconds=3.0f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Assist Aim|Rhythm",meta=(ClampMin="1",ClampMax="2")) float AssistAimPulseMaxScale=1.5f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Assist Aim|Rhythm",meta=(ClampMin="0",ClampMax="3")) float AssistAimMaxSpreadRadius=1.5f;
    UPROPERTY(Transient,VisibleAnywhere,BlueprintReadOnly,Category="Assist Aim|Rhythm") float AssistAimCycleStartTime=0;
    UPROPERTY(Transient,VisibleAnywhere,BlueprintReadOnly,Category="Assist Aim|Rhythm") float LastShotAimScale=1;
    UPROPERTY(Transient,VisibleAnywhere,BlueprintReadOnly,Category="Assist Aim|Rhythm") float LastShotSpreadMeters=0;
    UFUNCTION(BlueprintPure,Category="Assist Aim|Rhythm") float GetAssistAimScale() const;
    UFUNCTION(BlueprintPure,Category="Assist Aim|Rhythm") float GetAssistAimSpreadAlpha() const;
    UFUNCTION(BlueprintPure,Category="Assist Aim") float GetAssistAimTargetRadius() const;
    float NextAimTargetScan=0;
    TArray<TWeakObjectPtr<AActor>> TaggedAimTargets;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Forward Cargo", meta=(ClampMin="10",ClampMax="1000")) float ForwardCargoSpeedMs=180;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Forward Cargo", meta=(ClampMin="0",ClampMax="500")) float ForwardCargoAccelerationMs=80;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Forward Cargo", meta=(ClampMin="0.2",ClampMax="10")) float ForwardCargoSizeM=1.2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Forward Cargo", meta=(ClampMin="0",ClampMax="720")) float ForwardCargoSpinDeg=180;
    UPROPERTY(BlueprintReadOnly, Category="Forward Cargo") int32 ForwardCargoMode=0;
    UFUNCTION(BlueprintCallable, Category="Forward Cargo") void SelectForwardCargoMode(int32 Mode);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Forward Cargo",meta=(ClampMin="1",ClampMax="8")) float CargoVisualMultiplier=4.0f;
    UFUNCTION(BlueprintPure,Category="Forward Cargo") bool CanLaunchCargo() const;
    UFUNCTION(BlueprintPure,Category="Forward Cargo") FVector GetForwardCargoMuzzle() const;
    UFUNCTION(BlueprintCallable, Category="Forward Cargo") void FireForwardCargo();
    UFUNCTION(BlueprintPure,Category="Forward Cargo") FVector GetLastCargoImpactPoint() const { return ThrowEnd; }
    void OnForwardCargoFinished(int32 Generation,bool Hit,FVector Point,bool Precise=false,bool Fast=false);
    int32 ForwardCargoGeneration=0,ForwardCargoPending=0;
    float LastForwardCargoFire=-1000;
    UFUNCTION(BlueprintPure, Category="Throw Prototype") bool CanFreeAim() const;
    UFUNCTION(BlueprintPure, Category="Throw Prototype") float GetTimingQuality() const;
    UFUNCTION(BlueprintCallable, Category="Throw Prototype") void SetFreeAimHeld(bool Held);
    UFUNCTION(BlueprintCallable, Category="Throw Prototype") void SetFreeThrowMode(bool Enabled);
    UFUNCTION(BlueprintCallable, Category="Throw Prototype") void CycleTrajectory();
    UFUNCTION(BlueprintPure, Category="Throw Prototype") FString GetTrajectoryName() const;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Campaign") bool bUseStationCampaign=false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Campaign") bool bSaveProgress=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Campaign") TObjectPtr<AActor> MissionStation;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Campaign") FVector StationDockOffset=FVector(30000,0,0);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Campaign") float StationInteractionRadius=5000.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Campaign") TArray<FDeliveryDestination> Destinations;
    UPROPERTY(BlueprintReadOnly, Category="Campaign") int32 UnlockedPlanetCount=1;
    UPROPERTY(BlueprintReadOnly, Category="Campaign") int32 CompletedDestinationMask=0;
    UPROPERTY(BlueprintReadOnly, Category="Campaign") int32 ActiveDestinationIndex=0;
    UPROPERTY(BlueprintReadOnly, Category="Campaign") int32 BoardDestinationIndex=0;
    UFUNCTION(BlueprintPure, Category="Campaign") FVector GetStationPoint() const;
    UFUNCTION(BlueprintPure, Category="Campaign") bool IsNearStation() const;
    UFUNCTION(BlueprintCallable, Category="Campaign") bool RefillAtStation();
    UFUNCTION(BlueprintPure, Category="Campaign") bool IsNavigatingToStation() const;
    UFUNCTION(BlueprintPure, Category="Campaign") FVector GetNavigationPoint() const;
    UFUNCTION(BlueprintPure, Category="Campaign") FString GetNavigationName() const;
    UFUNCTION(BlueprintPure, Category="Campaign") bool IsDestinationUnlocked(int32 Index) const;
    UFUNCTION(BlueprintPure, Category="Campaign") float GetBarrierRadius(int32 Index) const;
    UFUNCTION(BlueprintCallable, Category="Campaign") void CycleDestination(int32 Direction);
    UPROPERTY(Transient, BlueprintReadOnly, Category="Campaign") TArray<TObjectPtr<USphereComponent>> PlanetBarriers;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Campaign") TArray<TObjectPtr<UStaticMeshComponent>> PlanetDust;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Campaign") TArray<TObjectPtr<UInstancedStaticMeshComponent>> BarrierRocks;

    UPROPERTY(Transient, BlueprintReadOnly, Category="Delivery|Audio") TObjectPtr<USoundBase> MissileFlightAudio;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Delivery|Audio") TObjectPtr<USoundBase> FuelHitAudio;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Delivery|Audio") TObjectPtr<USoundBase> FuelLeakAudio;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Delivery|Audio") TObjectPtr<USoundBase> FuelReceiveAudio;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Delivery|Audio") TObjectPtr<USoundBase> FoodThrowAudio;

    UPROPERTY(BlueprintReadOnly, Category="Delivery|Cargo") EDeliveryCargoType CargoType=EDeliveryCargoType::Food;
    UPROPERTY(BlueprintReadOnly, Category="Delivery|Cargo") bool bOrderAccepted=false;
    UPROPERTY(BlueprintReadOnly, Category="Delivery|Cargo") bool bShowOrderBoard=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Delivery|Cargo", meta=(ClampMin="1")) float FoodFreshDuration=135.0f;
    UPROPERTY(BlueprintReadOnly, Category="Delivery|Cargo") float OrderElapsed=0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Delivery|Cargo") float FuelIntegrity=100.0f;
    UPROPERTY(BlueprintReadOnly, Category="Delivery|Cargo") int32 CargoBonusScore=0;
    UFUNCTION(BlueprintCallable, Category="Delivery|Cargo") bool SelectOrder(EDeliveryCargoType Type);
    UFUNCTION(BlueprintCallable, Category="Delivery|Cargo") void ToggleOrderBoard();
    UFUNCTION(BlueprintPure, Category="Delivery|Cargo") FString GetCargoName() const;
    UFUNCTION(BlueprintPure, Category="Delivery|Cargo") FString GetCargoStatus() const;
    UFUNCTION(BlueprintPure, Category="Delivery|Cargo") float GetCargoHitTolerance() const;
    UFUNCTION(BlueprintPure, Category="Delivery|Cargo") float GetCargoPerfectTolerance() const;
    UFUNCTION(BlueprintPure, Category="Delivery|Cargo") float GetParcelFlightDuration() const;
    UFUNCTION(BlueprintPure, Category="Delivery|Cargo") int32 GetCargoRewardBonus() const;
    UFUNCTION(BlueprintPure, Category="Delivery|Cargo") float GetFoodFreshnessRemaining() const;
    UFUNCTION(BlueprintPure, Category="Delivery|Cargo") FVector GetParcelPosition() const { return ParcelPath(FMath::Clamp(FlightTime/ThrowDuration,0.0f,1.0f)); }
    UFUNCTION() void OnCargoHullDamage(float Damage);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Delivery|Orbit", meta=(ClampMin="100")) float OrbitTrimSpeed=2500.0f;
    UPROPERTY(BlueprintReadOnly, Category="Delivery|Orbit") FVector2D OrbitTrimOffset=FVector2D::ZeroVector;
    UFUNCTION(BlueprintCallable, Category="Delivery|Debug") void SetOrbitTrimInputOverride(bool bEnabled,FVector2D Input) { bOrbitTrimOverride=bEnabled; OrbitTrimInputOverride=Input; }
    UFUNCTION(BlueprintPure, Category="Delivery|Orbit") FVector GetOrbitCameraAnchor() const;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Audio") TObjectPtr<USoundBase> ParcelAudio;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Audio") TObjectPtr<USoundBase> SuccessAudio;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Delivery") TObjectPtr<AActor> Planet;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Delivery") float PlanetRadius = 1000.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Delivery") float OrbitRadius = 3000.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Delivery") float AngularSpeed = 0.12f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Delivery") int32 DeliveryGoal = 3;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Delivery") int32 StartingCargo = 6;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Challenge", meta=(ClampMin="1")) float ChallengeDuration = 180.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Challenge", meta=(ClampMin="0")) float TargetAngularSpeed = 0.065f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Challenge") bool bSaveRecords = true;
    UPROPERTY(BlueprintReadOnly, Category="Challenge") float ChallengeElapsed = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Challenge") bool bChallengeStarted = false;
    UPROPERTY(BlueprintReadOnly, Category="Challenge") bool bRunFinished = false;
    UPROPERTY(BlueprintReadOnly, Category="Challenge") bool bChallengeComplete = false;
    UPROPERTY(BlueprintReadOnly, Category="Challenge") int32 PerfectDeliveries = 0;
    UPROPERTY(BlueprintReadOnly, Category="Challenge") int32 WindowHits = 0;
    UPROPERTY(BlueprintReadOnly, Category="Challenge") int32 ThrowsAttempted = 0;
    UPROPERTY(BlueprintReadOnly, Category="Challenge") int32 TimeBonus = 0;
    UPROPERTY(BlueprintReadOnly, Category="Challenge") int32 BestScore = 0;
    UPROPERTY(BlueprintReadOnly, Category="Challenge") int32 LastRunScore = 0;
    UPROPERTY(BlueprintReadOnly, Category="Delivery") int32 Delivered = 0;
    UPROPERTY(BlueprintReadOnly, Category="Delivery") int32 Score = 0;
    UPROPERTY(BlueprintReadOnly, Category="Delivery") int32 Combo = 0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight Skills") bool bUseSkillScoring=true;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight Skills",meta=(ClampMin="1",ClampMax="30")) float SkillChainTimeout=8;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight Skills",meta=(ClampMin="20",ClampMax="500")) float SkillHighSpeedMs=100;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight Skills",meta=(ClampMin="10",ClampMax="70")) float SkillDriftAngleDeg=20;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight Skills",meta=(ClampMin="2",ClampMax="30")) float SkillNearMissGapM=12;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Flight Skills") int32 SkillCombo=0;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Flight Skills") int32 SkillChainBasePoints=0;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Flight Skills") int32 SkillScore=0;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Flight Skills") int32 LastSkillBank=0;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Flight Skills") float SkillChainTimeLeft=0;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Flight Skills") float SkillFeedbackSeconds=0;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Flight Skills") FString SkillEventText;
    UFUNCTION(BlueprintPure,Category="Flight Skills") float GetSkillMultiplier() const;
    UFUNCTION(BlueprintCallable,Category="Flight Skills") void AwardFlightSkill(EFlightSkillEvent Event);
    UFUNCTION(BlueprintCallable,Category="Flight Skills") void BankFlightSkillChain();
    UFUNCTION(BlueprintCallable,Category="Flight Skills") void BreakFlightSkillChain();
    void NotifySkillDestruction(FVector Position);
    UPROPERTY(BlueprintReadOnly, Category="Delivery") int32 Cargo = 6;
    UPROPERTY(BlueprintReadOnly, Category="Delivery") bool bOrbiting = false;
    UFUNCTION(BlueprintCallable, Category="Delivery") void ToggleOrbit();
    UFUNCTION(BlueprintCallable, Category="Delivery") void ThrowPackage();
    UFUNCTION(BlueprintCallable, Category="Delivery") void RestartRoute();
    UFUNCTION(BlueprintCallable, Category="Delivery|Debug") void AimAtTarget();
    UFUNCTION(BlueprintCallable, Category="Delivery|Debug") void SetAimOffset(float Longitude, float Latitude);
    UFUNCTION(BlueprintPure, Category="Delivery") bool IsPackageInFlight() const { return Parcel != nullptr; }
    // Small playtest: only food orders on the first campaign planet use the receiver.
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Delivery|Moving Receiver") bool bUseMovingReceiver=true;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Delivery|Moving Receiver",meta=(ClampMin="6",ClampMax="25")) float ReceiverRadiusDegrees=12;
    UFUNCTION(BlueprintPure,Category="Delivery|Moving Receiver") bool IsMovingReceiverActive() const;
    UFUNCTION(BlueprintPure,Category="Delivery|Moving Receiver") FVector GetReceiverLeadPoint() const;
    UFUNCTION(BlueprintPure,Category="Delivery|Moving Receiver") bool IsReceiverRushSpeed() const;
    UFUNCTION(BlueprintPure, Category="Delivery") FVector TargetPoint() const;
    UFUNCTION(BlueprintPure, Category="Delivery") FVector PredictedTargetPoint() const;
    UFUNCTION(BlueprintPure, Category="Challenge") float GetTimeRemaining() const;
    UFUNCTION(BlueprintPure, Category="Challenge") bool IsBonusWindowOpen() const;
    UFUNCTION(BlueprintPure, Category="Challenge") float GetWindowSeconds() const;
    UFUNCTION(BlueprintPure, Category="Challenge") float GetAimErrorDegrees() const;
    UFUNCTION(BlueprintPure, Category="Challenge") FString GetResultRank() const;
    UFUNCTION(BlueprintPure,Category="Delivery|Aim") FVector AimPoint() const;
    UFUNCTION(BlueprintCallable,Category="Delivery|Aim") void AdjustDeliveryAim(float Right,float Up);
    UFUNCTION(BlueprintPure,Category="Delivery|Aim") bool IsDeliveryAimAligned() const;
    UFUNCTION(BlueprintPure,Category="Delivery|Aim") float GetReceiverTolerance() const;
    float DeliveryHoldRadius=3000,DeliveryHoldLatitude=0;
    FVector Center() const;
    UFUNCTION(BlueprintPure, Category="Delivery") float GetApproachDistanceM() const;
    UFUNCTION(BlueprintPure, Category="Delivery") float GetApproachSeconds() const;
    UFUNCTION(BlueprintPure, Category="Delivery") FString GetNavigationHint() const;
    FVector ParcelPath(float T) const;
    FVector PreviewPath(float T) const;
    FString Message = TEXT("3 PARCEL CHALLENGE | Approach the planet, then press E to start.");
    bool bAiming = false;
    float LastMissAngle = 0.0f;
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY(Transient) TObjectPtr<AShipPawn> Ship;
    UPROPERTY(Transient) TObjectPtr<UDeliveryOverlay> Overlay;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Beacon;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Parcel;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> AimMarker;
    FVector2D OrbitTrimVelocity=FVector2D::ZeroVector;
    FVector2D OrbitTrimInputOverride=FVector2D::ZeroVector;
    bool bOrbitTrimOverride=false;
    bool bBoardLeftWasDown=false, bBoardRightWasDown=false;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StationBeacon;
    void InitializeCampaign();
    void RefreshBarriers();
    void CompleteCampaignDestination();
    void ActivateDestination(int32 Index);
    void UpdateWarpApproach();
    float GetNavigationRange() const;
    void UpdateFlightSkills(float Dt);
    void ResetFlightSkills();
    float SkillSpeedHold=0,SkillDriftHold=0,SkillDriftRelease=0,SkillNearScanClock=0;
    bool bSkillSpeedAwarded=false,bSkillDriftAwarded=false,bSkillHavePosition=false;
    int32 SkillObservedCollisionCount=0;
    FVector SkillNearSweepStart=FVector::ZeroVector;
    TWeakObjectPtr<AActor> SkillNearActor,SkillLastNearActor;
    FVector SkillNearCenter=FVector::ZeroVector;
    float SkillNearRadius=0,SkillNearStarted=0,SkillLastNearTime=-1000;
    int32 SkillNearInstance=INDEX_NONE,SkillLastNearInstance=INDEX_NONE;
    float Angle = 0.0f;
    float AimYaw = 0.0f;
    float AimLatitude = 0.0f;
    float TargetAngle = 0.65f;
    float TargetLatitude = 0.10f;
    float TargetStartTime = 0.0f;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Delivery|Visual", meta=(AllowPrivateAccess="true")) TObjectPtr<UStaticMeshComponent> MissileNose;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Delivery|Visual", meta=(AllowPrivateAccess="true")) TObjectPtr<UStaticMeshComponent> MissileFlame;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Delivery|Visual", meta=(AllowPrivateAccess="true")) TObjectPtr<UStaticMeshComponent> ImpactPulse;
    UPROPERTY(Transient) TObjectPtr<USoundBase> MissileAudio;
    UPROPERTY(Transient) TObjectPtr<USoundBase> ImpactAudio;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Delivery|Audio", meta=(AllowPrivateAccess="true")) TObjectPtr<UAudioComponent> MissilePlayback;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Delivery|Audio", meta=(AllowPrivateAccess="true")) TObjectPtr<UAudioComponent> MissileFlightPlayback;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Delivery|Audio", meta=(AllowPrivateAccess="true")) TArray<TObjectPtr<UAudioComponent>> CargoEffectPlaybacks;
    TArray<float> CargoEffectStopTimes;
    UAudioComponent* PlayCargoClip(USoundBase* Sound,float Volume,float MaxDuration);
    void UpdateCargoAudio();
    void StopCargoAudio();
    float ImpactPulseTime=0.0f;
    int32 ThrowCargoBonus=0;
    float ThrowDuration=1.8f;
    bool bTabWasDown=false;
    bool bOrderKeyWasDown[3]={false,false,false};
    bool bFreeProjectile=false;
    bool bModeWasDown=false, bFireWasDown=false, bTrajectoryWasDown=false;
    int32 LaunchTrajectory=0;
    FVector LaunchGravity=FVector::ZeroVector;
    void LaunchFreePackage();
    float FlightTime = 0.0f;
    float MessageTime = 0.0f;
    FVector ThrowStart, ThrowControl, ThrowEnd;
    bool bThrowHit = false;
    bool bThrowPerfect = false;
    bool bThrowWindow = false;
    bool bEWasDown = false;
    bool bSpaceWasDown = false;
    bool bRWasDown = false;
    bool bPlanetGravityConfigured = false;
    FVector TargetPointAt(float Time) const;
    void NextTarget();
    void DestroyParcel();
    UStaticMeshComponent* CreateCargoMesh(const TCHAR* MeshPath,const TCHAR* MaterialPath);
    TSharedPtr<FStreamableHandle> DistrictLoadHandle;
    void DevelopPlanetAtImpact();
    void CompleteThrow();
    void FinishChallenge(bool bSuccess);
};



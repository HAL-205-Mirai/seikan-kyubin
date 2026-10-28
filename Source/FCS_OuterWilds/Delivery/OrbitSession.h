#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "OrbitSession.generated.h"
class ADeliveryPrototype;
class UVerticalBox;
class UTextBlock;
USTRUCT()
struct FOrbitDistrictSave {
 GENERATED_BODY()
 UPROPERTY() int32 Planet=0;
 UPROPERTY() int32 Type=1;
 UPROPERTY() int32 Stage=0;
 UPROPERTY() FVector Normal=FVector::UpVector;
};
UCLASS()
class FCS_OUTERWILDS_API UOrbitSessionSave : public USaveGame {
 GENERATED_BODY()
public:
 UPROPERTY() int32 Version=1;
 UPROPERTY() FDateTime Written;
 UPROPERTY() int32 CompletedMask=0;
 UPROPERTY() int32 Parts=0;
 UPROPERTY() int32 Engine=0;
 UPROPERTY() int32 Fuel=0;
 UPROPERTY() int32 Cannon=0;
 UPROPERTY() int32 Destination=0;
 UPROPERTY() int32 CargoType=1;
 UPROPERTY() int32 Cargo=6;
 UPROPERTY() int32 Delivered=0;
 UPROPERTY() int32 Score=0;
 UPROPERTY() int32 Combo=0;
 UPROPERTY() bool Order=false;
 UPROPERTY() bool Finished=false;
 UPROPERTY() bool Success=false;
 UPROPERTY() float Elapsed=0;
 UPROPERTY() float Integrity=100;
 UPROPERTY() float FuelAmount=100;
 UPROPERTY() float Health=100;
 UPROPERTY() FVector Position=FVector::ZeroVector;
 UPROPERTY() FRotator Rotation=FRotator::ZeroRotator;
 UPROPERTY() TArray<int32> Pickups;
 UPROPERTY() TArray<FOrbitDistrictSave> Districts;
};
UCLASS()
class FCS_OUTERWILDS_API UOrbitMenuButton : public UButton {
 GENERATED_BODY()
public:
 UPROPERTY(Transient) TObjectPtr<ADeliveryPrototype> Director;
 int32 Action=0;
 UFUNCTION() void Activate();
};
UCLASS()
class FCS_OUTERWILDS_API UOrbitSessionMenu : public UUserWidget {
 GENERATED_BODY()
public:
 UPROPERTY(Transient) TObjectPtr<ADeliveryPrototype> Director;
 void Rebuild(int32 Page=0);
 UPROPERTY(Transient) TObjectPtr<UVerticalBox> Rows;
 UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
 UPROPERTY(Transient) TObjectPtr<UOrbitMenuButton> First;
 void AddAction(const FString& Label,int32 Action,bool Enabled=true);
};

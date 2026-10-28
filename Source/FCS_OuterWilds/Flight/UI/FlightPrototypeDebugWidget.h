#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FlightPrototypeDebugWidget.generated.h"
class USpinBox;
class UTextBlock;

/** Live prototype tuning. No third-party debug UI dependency and no material edits. */
UCLASS()
class FCS_OUTERWILDS_API UFlightPrototypeDebugWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable) void RefreshValues();
    UFUNCTION(BlueprintCallable) void SetDebugValue(int32 Index,float Value);
    UFUNCTION(BlueprintPure) float GetDebugValue(int32 Index) const;
protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeTick(const FGeometry& Geometry,float Dt) override;
private:
    UPROPERTY(Transient) TArray<TObjectPtr<USpinBox>> Fields;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Status;
    bool bRefreshing=false;
    UFUNCTION() void Change0(float V) { SetDebugValue(0,V); }
    UFUNCTION() void Change1(float V) { SetDebugValue(1,V); }
    UFUNCTION() void Change2(float V) { SetDebugValue(2,V); }
    UFUNCTION() void Change3(float V) { SetDebugValue(3,V); }
    UFUNCTION() void Change4(float V) { SetDebugValue(4,V); }
    UFUNCTION() void Change5(float V) { SetDebugValue(5,V); }
    UFUNCTION() void Change6(float V) { SetDebugValue(6,V); }
    UFUNCTION() void Change7(float V) { SetDebugValue(7,V); }
    UFUNCTION() void ClosePanel();
    UFUNCTION() void ResetDefaults();
};

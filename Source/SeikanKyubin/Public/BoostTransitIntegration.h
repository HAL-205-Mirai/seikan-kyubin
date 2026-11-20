#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "UObject/UnrealType.h"

// Header-only adapter for the Blueprint assets in /Game/FX/Fx_Boost.
// Call Attach from the existing ship's BeginPlay after Super::BeginPlay.
namespace BoostTransit
{
    inline bool BindCamera(UActorComponent* Effect, UCameraComponent* Camera)
    {
        if (!IsValid(Effect) || !IsValid(Camera))
        {
            return false;
        }
        UFunction* Function = Effect->FindFunction(TEXT("BindCamera"));
        struct FParameters { UCameraComponent* NewCamera; } Parameters{Camera};
        if (!Function || Function->ParmsSize != sizeof(Parameters))
        {
            return false;
        }
        Effect->ProcessEvent(Function, &Parameters);
        return true;
    }

    inline UActorComponent* Attach(AActor* Ship, UCameraComponent* Camera = nullptr)
    {
        if (!IsValid(Ship) || !Ship->GetWorld())
        {
            return nullptr;
        }
        UClass* EffectClass = LoadClass<UActorComponent>(nullptr,
            TEXT("/Game/FX/Fx_Boost/Blueprints/BP_BoostEffectComponent.BP_BoostEffectComponent_C"));
        if (!EffectClass)
        {
            UE_LOG(LogTemp, Error, TEXT("BoostTransit: migrate /Game/FX/Fx_Boost before attaching the effect."));
            return nullptr;
        }
        UActorComponent* Effect = Ship->GetComponentByClass(EffectClass);
        if (!IsValid(Effect))
        {
            Effect = NewObject<UActorComponent>(Ship, EffectClass, NAME_None, RF_Transient);
            Ship->AddInstanceComponent(Effect);
        }
        if (!Effect->IsRegistered())
        {
            Effect->RegisterComponent();
        }
        if (Camera)
        {
            BindCamera(Effect, Camera);
        }
        return Effect;
    }

    inline float GetSpeedMultiplier(const UActorComponent* Effect)
    {
        if (!IsValid(Effect))
        {
            return 1.0f;
        }
        const FFloatProperty* Property = FindFProperty<FFloatProperty>(Effect->GetClass(), TEXT("SpeedMultiplier"));
        return Property ? Property->GetPropertyValue_InContainer(Effect) : 1.0f;
    }

    inline bool IsActive(const UActorComponent* Effect)
    {
        if (!IsValid(Effect))
        {
            return false;
        }
        const FBoolProperty* Property = FindFProperty<FBoolProperty>(Effect->GetClass(), TEXT("IsInTransit"));
        return Property && Property->GetPropertyValue_InContainer(Effect);
    }

    namespace Detail
    {
        inline bool InvokeRoute(UActorComponent* Effect, FName FunctionName, FName RouteId)
        {
            if (!IsValid(Effect))
            {
                return false;
            }
            UFunction* Function = Effect->FindFunction(FunctionName);
            struct FParameters { FName RouteId; } Parameters{RouteId};
            if (!Function || Function->ParmsSize != sizeof(Parameters))
            {
                return false;
            }
            Effect->ProcessEvent(Function, &Parameters);
            return true;
        }
    }

    // Return values indicate that the Blueprint API was invoked.
    // The component applies its active-route and repeated-trigger guards.
    inline bool EnterBoost(UActorComponent* Effect, FName RouteId)
    {
        return Detail::InvokeRoute(Effect, TEXT("EnterBoost"), RouteId);
    }

    inline bool ExitBoost(UActorComponent* Effect, FName RouteId)
    {
        return Detail::InvokeRoute(Effect, TEXT("ExitBoost"), RouteId);
    }

    inline bool ResetBoost(UActorComponent* Effect)
    {
        UFunction* Function = IsValid(Effect) ? Effect->FindFunction(TEXT("ResetBoost")) : nullptr;
        if (!Function || Function->ParmsSize != 0)
        {
            return false;
        }
        Effect->ProcessEvent(Function, nullptr);
        return true;
    }

    // Handler must be a UFUNCTION with the matching dispatcher signature.
    // OnSpeedMultiplierChanged takes one float. Started/Finished take no arguments.
    inline bool BindEvent(UActorComponent* Effect, FName EventName, UObject* Receiver, FName HandlerName)
    {
        if (!IsValid(Effect) || !IsValid(Receiver))
        {
            return false;
        }
        FMulticastDelegateProperty* Property = FindFProperty<FMulticastDelegateProperty>(Effect->GetClass(), EventName);
        UFunction* Handler = Receiver->FindFunction(HandlerName);
        if (!Property || !Handler || !Property->SignatureFunction->IsSignatureCompatibleWith(Handler))
        {
            return false;
        }
        FScriptDelegate Delegate;
        Delegate.BindUFunction(Receiver, HandlerName);
        const FMulticastScriptDelegate* Existing = Property->GetMulticastDelegate(Property->ContainerPtrToValuePtr<void>(Effect));
        if (!Existing || !Existing->Contains(Delegate))
        {
            Property->AddDelegate(Delegate, Effect);
        }
        return true;
    }
}

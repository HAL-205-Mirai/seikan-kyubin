#include "Misc/AutomationTest.h"

#include "Breakable/SKKBBreakableComponent.h"
#include "Breakable/Tests/SKKBBreakableTestListener.h"
#include "Components/SphereComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBBreakableComponentSpec, "SKKB.Breakable.Component",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AActor* Owner = nullptr;
	USphereComponent* RootSphere = nullptr;
	USKKBBreakableComponent* Breakable = nullptr;

	/** The owner, its 100 cm sphere root and the component, registered; BeginPlay comes when the test is ready. */
	void MakeOwner()
	{
		Owner = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity) : nullptr;
		if (!Owner)
		{
			return;
		}
		RootSphere = NewObject<USphereComponent>(Owner, TEXT("RootSphere"));
		RootSphere->InitSphereRadius(100.f);
		Owner->SetRootComponent(RootSphere);
		RootSphere->RegisterComponent();
		Breakable = NewObject<USKKBBreakableComponent>(Owner, TEXT("Breakable"));
		Breakable->RegisterComponent();
	}

	/** One more sphere on the owner, registered so its bounds are real; a test picks the largest by radius. */
	USphereComponent* AddSphere(FName Name, float RadiusCm)
	{
		if (!Owner || !Owner->GetRootComponent())
		{
			return nullptr;
		}
		USphereComponent* Sphere = NewObject<USphereComponent>(Owner, Name);
		Sphere->InitSphereRadius(RadiusCm);
		Sphere->SetupAttachment(Owner->GetRootComponent());
		Sphere->RegisterComponent();
		return Sphere;
	}

	void BeginOwnerPlay()
	{
		if (Owner)
		{
			Owner->DispatchBeginPlay();
		}
	}

	/** Binds OnBroken to a fresh listener owned by the actor. */
	USKKBBreakableTestListener* Listen()
	{
		if (!Breakable || !Owner)
		{
			return nullptr;
		}
		USKKBBreakableTestListener* Listener = NewObject<USKKBBreakableTestListener>(Owner);
		Breakable->OnBroken.AddDynamic(Listener, &USKKBBreakableTestListener::HandleBroken);
		return Listener;
	}

	FSKKBBreakContext MakeContext() const
	{
		FSKKBBreakContext Context;
		Context.PointCm = FVector(100.0, 200.0, 300.0);
		Context.BreakerVelocityCmS = FVector(4000.0, 0.0, 0.0);
		return Context;
	}

	void Tick(float DeltaSeconds)
	{
		if (Breakable)
		{
			Breakable->TickComponent(DeltaSeconds, LEVELTICK_All, nullptr);
		}
	}

	/** The value a user parameter of Type has been given; Fallback when it has none. */
	template <typename T>
	static T Param(const UNiagaraComponent* Component, const FNiagaraTypeDefinition& Type, const FName Name, const T& Fallback)
	{
		const uint8* Data = Component ? Component->GetOverrideParameters().GetParameterData(FNiagaraVariable(Type, Name)) : nullptr;
		return Data ? *reinterpret_cast<const T*>(Data) : Fallback;
	}

	static float FloatParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<float>(Component, FNiagaraTypeDefinition::GetFloatDef(), Name, -1.f);
	}

	static FVector3f VectorParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<FVector3f>(Component, FNiagaraTypeDefinition::GetVec3Def(), Name, FVector3f(-1.f));
	}

	static FLinearColor ColorParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<FLinearColor>(Component, FNiagaraTypeDefinition::GetColorDef(), Name,
			FLinearColor(-1.f, -1.f, -1.f, -1.f));
	}

END_DEFINE_SPEC(FSKKBBreakableComponentSpec)

void FSKKBBreakableComponentSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		World->InitializeActorsForPlay(FURL());
		MakeOwner();
		TestNotNull(TEXT("breakable owner"), Owner);
		TestNotNull(TEXT("root sphere"), RootSphere);
		TestNotNull(TEXT("breakable component"), Breakable);
	});

	AfterEach([this]()
	{
		if (Breakable && IsValid(Breakable->GetLastBurst()))
		{
			Breakable->GetLastBurst()->DestroyComponent();
		}
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Owner = nullptr;
		RootSphere = nullptr;
		Breakable = nullptr;
	});

	It("pins the breakable start values", [this]()
	{
		if (!Breakable)
		{
			return;
		}
		TestEqual(TEXT("the fade seconds"), Breakable->FadeSeconds, 0.f, 1e-6f);
		TestTrue(TEXT("the collision channel"), USKKBBreakableComponent::CollisionChannel == ECC_GameTraceChannel2);
		TestEqual(TEXT("the profile name"), USKKBBreakableComponent::ProfileName.ToString(),
			FString(TEXT("SKKBBreakable")));
	});

	It("pins the burst start values", [this]()
	{
		if (!Breakable)
		{
			return;
		}
		TestTrue(TEXT("the burst system"), Breakable->BurstSystem != nullptr);
		TestEqualSensitive(TEXT("the burst system's path"),
			Breakable->BurstSystem ? Breakable->BurstSystem->GetPathName() : FString(),
			FString(TEXT("/Game/FX/Break/NS_SKKBBreakBurst.NS_SKKBBreakBurst")));
		TestEqual(TEXT("the inherit velocity scale"), Breakable->InheritVelocityScale, 0.3f, 1e-6f);
		TestEqual(TEXT("the chunk size scale"), Breakable->ChunkSizeScale, 0.4f, 1e-6f);
		TestEqual(TEXT("the minimum chunk count"), Breakable->ChunkCountRange.Min, 3);
		TestEqual(TEXT("the maximum chunk count"), Breakable->ChunkCountRange.Max, 5);
		TestTrue(TEXT("the burst colour is the medium rock's mean"),
			Breakable->BurstColor.Equals(FLinearColor(0.222f, 0.174f, 0.155f, 1.f), 1e-6f));
	});

	It("spawns the burst with the rock's look", [this]()
	{
		if (!Breakable)
		{
			return;
		}
		Breakable->BurstColor = FLinearColor(0.5f, 0.4f, 0.3f, 1.f);
		Breakable->SetBurstSetupOnlyForTest(true);
		Breakable->FadeSeconds = 0.15f;
		BeginOwnerPlay();
		FSKKBBreakContext Context;
		Context.PointCm = FVector(100.0, 200.0, 300.0);
		Context.BreakerVelocityCmS = FVector(6000.0, 0.0, 0.0);
		if (!TestTrue(TEXT("the break"), Breakable->Break(Context)))
		{
			return;
		}
		UNiagaraComponent* Burst = Breakable->GetLastBurst();
		if (!TestNotNull(TEXT("the burst"), Burst))
		{
			return;
		}
		TestFalse(TEXT("not auto-activated before the parameters"), Burst->bAutoActivate);
		TestTrue(*FString::Printf(TEXT("at the break point: %s"), *Burst->GetComponentLocation().ToString()),
			Burst->GetComponentLocation().Equals(Context.PointCm, 0.01));
		TestEqual(TEXT("the rock radius is the collider's bounds sphere"), FloatParam(Burst, TEXT("User.RockRadius")),
			100.f, 1e-3f);
		TestTrue(*FString::Printf(TEXT("the inherited velocity is 0.3 x the breaker: %s"),
				*VectorParam(Burst, TEXT("User.InheritVelocity")).ToString()),
			VectorParam(Burst, TEXT("User.InheritVelocity")).Equals(FVector3f(1800.f, 0.f, 0.f), 1e-3f));
		TestTrue(TEXT("the burst colour is the component's"),
			ColorParam(Burst, TEXT("User.RockColor")).Equals(FLinearColor(0.5f, 0.4f, 0.3f, 1.f)));

		// The burst is world-owned, so the rock hiding at the end of its fade does not take it along.
		// ShouldRender() needs a render state, which -nullrhi does not create; registration and the absent
		// owner are what a headless run can check (the fix's "IsRegistered() + not owner-hidden").
		Tick(0.2f);
		TestTrue(TEXT("the rock is hidden once the fade is over"), Owner && Owner->IsHidden());
		TestNull(TEXT("the burst is not owned by the rock"), Burst->GetOwner());
		TestTrue(TEXT("the burst is still registered after the rock is hidden"), Burst->IsRegistered());
	});

	It("spawns a full-size burst with a zero fade", [this]()
	{
		if (!Breakable)
		{
			return;
		}
		Breakable->FadeSeconds = 0.f;
		Breakable->SetBurstSetupOnlyForTest(true);
		Breakable->ChunkSizeScale = 0.4f;
		Breakable->ChunkCountRange = FInt32Interval(3, 5);
		BeginOwnerPlay();
		FSKKBBreakContext Context;
		Context.PointCm = FVector(100.0, 200.0, 300.0);
		Context.BreakerVelocityCmS = FVector(6000.0, 0.0, 0.0);
		if (!TestTrue(TEXT("the break"), Breakable->Break(Context)))
		{
			return;
		}
		TestTrue(TEXT("the rock is hidden at once"), Owner && Owner->IsHidden());
		UNiagaraComponent* Burst = Breakable->GetLastBurst();
		if (!TestNotNull(TEXT("the burst"), Burst))
		{
			return;
		}
		TestNull(TEXT("the burst is not owned by the hidden rock"), Burst->GetOwner());
		TestTrue(TEXT("the burst is still registered"), Burst->IsRegistered());
		TestEqual(TEXT("the radius is preserved when the owner is hidden"),
			FloatParam(Burst, TEXT("User.RockRadius")), 100.f, 1e-3f);
		TestEqual(TEXT("the chunk size derives from the radius"), FloatParam(Burst, TEXT("User.ChunkSize")), 40.f, 1e-3f);
		const int32 ChunkCount = Param<int32>(Burst, FNiagaraTypeDefinition::GetIntDef(), TEXT("User.ChunkCount"), -1);
		TestTrue(*FString::Printf(TEXT("the chunk count is 3..5 (%d)"), ChunkCount), ChunkCount >= 3 && ChunkCount <= 5);
		TestEqual(TEXT("the shard size derives from the radius"), FloatParam(Burst, TEXT("User.ShardSize")), 15.f, 1e-3f);
		TestEqual(TEXT("the dust size derives from the radius"), FloatParam(Burst, TEXT("User.DustSizeStart")), 50.f, 1e-3f);
		const int32 ShardCount = Param<int32>(Burst, FNiagaraTypeDefinition::GetIntDef(),
			TEXT("User.ShardCount"), -1);
		TestTrue(*FString::Printf(TEXT("the shard count is 8..12 (%d)"), ShardCount),
			ShardCount >= 8 && ShardCount <= 12);
	});

	It("spawns nothing without a system", [this]()
	{
		if (!Breakable)
		{
			return;
		}
		Breakable->BurstSystem = nullptr;
		BeginOwnerPlay();
		if (!TestTrue(TEXT("the break"), Breakable->Break(MakeContext())))
		{
			return;
		}
		TestNull(TEXT("no burst"), Breakable->GetLastBurst());
	});

	It("handles the burst the renderer accepts or rejects", [this]()
	{
		if (!Breakable) return;
		BeginOwnerPlay();
		TestTrue(TEXT("the break"), Breakable->Break(MakeContext()));
		if (FApp::CanEverRender())
		{
			// A real RHI accepts the activation. The component's self-destroy needs the Niagara tick, which
			// this test world does not run, so only the retained, registered component is asserted.
			UNiagaraComponent* Burst = Breakable->GetLastBurst();
			if (TestNotNull(TEXT("the accepted burst is retained"), Burst))
			{
				TestTrue(TEXT("the accepted burst is registered"), Burst->IsRegistered());
			}
			AddInfo(TEXT("rendering: the burst's self-destroy is not ticked in this test world"));
		}
		else
		{
			TestFalse(TEXT("no rejected component is retained"), IsValid(Breakable->GetLastBurst()));
		}
	});

	It("does not retain a burst denied by Niagara settings", [this]()
	{
		if (!Breakable || !Breakable->BurstSystem) return;
		IConsoleVariable* Deny = IConsoleManager::Get().FindConsoleVariable(TEXT("fx.Niagara.SetSystemDenyList"));
		if (!TestNotNull(TEXT("Niagara deny list"), Deny)) return;
		const FString Previous = Deny->GetString();
		Deny->Set(*Breakable->BurstSystem->GetName(), ECVF_SetByConsole);
		Breakable->SetBurstSetupOnlyForTest(true);
		BeginOwnerPlay();
		TestTrue(TEXT("the break"), Breakable->Break(MakeContext()));
		TestNull(TEXT("denied burst is not retained"), Breakable->GetLastBurst());
		Deny->Set(*Previous, ECVF_SetByConsole);
	});

	It("loads the SKKBBreakable profile", [this]()
	{
		FCollisionResponseTemplate Template;
		if (!TestTrue(TEXT("the profile loads"),
			UCollisionProfile::Get()->GetProfileTemplate(USKKBBreakableComponent::ProfileName, Template)))
		{
			return;
		}
		TestEqual(TEXT("the object type"), static_cast<int32>(Template.ObjectType.GetValue()),
			static_cast<int32>(ECC_GameTraceChannel2));
		TestEqual(TEXT("the collision enabled"), static_cast<int32>(Template.CollisionEnabled.GetValue()),
			static_cast<int32>(ECollisionEnabled::QueryOnly));
		// ECC_OverlapAll_Deprecated is index 32, one past the 32-entry response array.
		for (int32 Channel = 0; Channel < static_cast<int32>(ECC_OverlapAll_Deprecated); ++Channel)
		{
			TestEqual(*FString::Printf(TEXT("channel %d ignored"), Channel),
				static_cast<int32>(Template.ResponseToChannels.GetResponse(static_cast<ECollisionChannel>(Channel))),
				static_cast<int32>(ECR_Ignore));
		}
		TestEqual(TEXT("WorldStatic is ignored"),
			static_cast<int32>(Template.ResponseToChannels.GetResponse(ECC_WorldStatic)), static_cast<int32>(ECR_Ignore));
		TestEqual(TEXT("WorldDynamic is ignored"),
			static_cast<int32>(Template.ResponseToChannels.GetResponse(ECC_WorldDynamic)), static_cast<int32>(ECR_Ignore));
		TestEqual(TEXT("Pawn is ignored"),
			static_cast<int32>(Template.ResponseToChannels.GetResponse(ECC_Pawn)), static_cast<int32>(ECR_Ignore));
		TestEqual(TEXT("Visibility is ignored"),
			static_cast<int32>(Template.ResponseToChannels.GetResponse(ECC_Visibility)), static_cast<int32>(ECR_Ignore));
		TestEqual(TEXT("PhysicsBody is ignored"),
			static_cast<int32>(Template.ResponseToChannels.GetResponse(ECC_PhysicsBody)), static_cast<int32>(ECR_Ignore));
		TestEqual(TEXT("the Cargo channel is ignored"),
			static_cast<int32>(Template.ResponseToChannels.GetResponse(ECC_GameTraceChannel1)), static_cast<int32>(ECR_Ignore));
		TestEqual(TEXT("the Breakable channel is ignored"),
			static_cast<int32>(Template.ResponseToChannels.GetResponse(ECC_GameTraceChannel2)), static_cast<int32>(ECR_Ignore));
	});

	It("configures the collider for queries on Breakable only", [this]()
	{
		if (!Breakable || !RootSphere)
		{
			return;
		}
		BeginOwnerPlay();
		if (!TestNotNull(TEXT("the resolved collider"), Breakable->GetCollider()))
		{
			return;
		}
		TestTrue(TEXT("the root sphere is the collider"), Breakable->GetCollider() == RootSphere);
		TestEqual(TEXT("the collider's profile"), RootSphere->GetCollisionProfileName().ToString(),
			FString(TEXT("SKKBBreakable")));
		TestEqual(TEXT("query only"), static_cast<int32>(RootSphere->GetCollisionEnabled()),
			static_cast<int32>(ECollisionEnabled::QueryOnly));
		TestFalse(TEXT("no overlap events"), RootSphere->GetGenerateOverlapEvents());
		TestEqual(TEXT("the Breakable object type"), static_cast<int32>(RootSphere->GetCollisionObjectType()),
			static_cast<int32>(ECC_GameTraceChannel2));
	});

	It("resolves the largest primitive when Collider is unset", [this]()
	{
		if (!Breakable)
		{
			return;
		}
		AddSphere(TEXT("FiftyCmSphere"), 50.f);
		USphereComponent* Large = AddSphere(TEXT("TwoHundredCmSphere"), 200.f);
		BeginOwnerPlay();
		if (!TestNotNull(TEXT("the large sphere"), Large) || !TestNotNull(TEXT("the resolved collider"), Breakable->GetCollider()))
		{
			return;
		}
		TestTrue(TEXT("the largest sphere is the collider"), Breakable->GetCollider() == Large);
		TestTrue(TEXT("its bounds radius"), FMath::IsNearlyEqual(Breakable->GetCollider()->Bounds.SphereRadius, 200.f, 0.1f));
	});

	It("uses the named Collider when set", [this]()
	{
		if (!Breakable)
		{
			return;
		}
		USphereComponent* Small = AddSphere(TEXT("NamedSmallSphere"), 50.f);
		AddSphere(TEXT("NamedLargeSphere"), 200.f);
		if (!TestNotNull(TEXT("the small sphere"), Small))
		{
			return;
		}
		Breakable->Collider.PathToComponent = TEXT("NamedSmallSphere");
		BeginOwnerPlay();
		if (!TestNotNull(TEXT("the resolved collider"), Breakable->GetCollider()))
		{
			return;
		}
		TestTrue(TEXT("the named sphere is the collider"), Breakable->GetCollider() == Small);
		TestTrue(TEXT("its bounds radius"), FMath::IsNearlyEqual(Breakable->GetCollider()->Bounds.SphereRadius, 50.f, 0.1f));
	});

	It("leaves the collider null when the reference resolves to nothing", [this]()
	{
		USKKBBreakableTestListener* Listener = Listen();
		if (!Breakable || !Listener)
		{
			return;
		}
		Breakable->Collider.PathToComponent = TEXT("DoesNotExist");
		AddExpectedMessage(TEXT("found no primitive collider"), ELogVerbosity::Warning,
			EAutomationExpectedMessageFlags::Contains, 1);
		BeginOwnerPlay();
		TestTrue(TEXT("no collider"), Breakable->GetCollider() == nullptr);
		TestTrue(TEXT("the break still marks it broken"), Breakable->Break(MakeContext()));
		TestTrue(TEXT("it is broken"), Breakable->IsBroken());
		TestEqual(TEXT("one broadcast"), Listener->BrokenCount, 1);
	});

	It("turns the collider off on break", [this]()
	{
		if (!Breakable || !RootSphere)
		{
			return;
		}
		BeginOwnerPlay();
		if (!TestTrue(TEXT("the break"), Breakable->Break(MakeContext())))
		{
			return;
		}
		TestEqual(TEXT("the collider is off"), static_cast<int32>(RootSphere->GetCollisionEnabled()),
			static_cast<int32>(ECollisionEnabled::NoCollision));
	});

	It("keeps a pre-BeginPlay break unqueryable after BeginPlay", [this]()
	{
		if (!Breakable || !RootSphere) return;
		Breakable->BurstSystem = nullptr;
		TestTrue(TEXT("break before BeginPlay"), Breakable->Break(MakeContext()));
		BeginOwnerPlay();
		TestEqual(TEXT("broken collider stays off"), static_cast<int32>(RootSphere->GetCollisionEnabled()),
			static_cast<int32>(ECollisionEnabled::NoCollision));
		Breakable->Restore();
		TestEqual(TEXT("restore enables queries"), static_cast<int32>(RootSphere->GetCollisionEnabled()),
			static_cast<int32>(ECollisionEnabled::QueryOnly));
	});

	It("rejects a collider belonging to another actor", [this]()
	{
		if (!Breakable || !World) return;
		AActor* Other = World->SpawnActor<AActor>();
		USphereComponent* Foreign = NewObject<USphereComponent>(Other);
		Other->SetRootComponent(Foreign);
		Foreign->RegisterComponent();
		const FName OriginalProfile = Foreign->GetCollisionProfileName();
		Breakable->Collider.OverrideComponent = Foreign;
		AddExpectedMessage(TEXT("belongs to another actor"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		AddExpectedMessage(TEXT("found no primitive collider"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		BeginOwnerPlay();
		TestNull(TEXT("foreign collider rejected"), Breakable->GetCollider());
		TestEqual(TEXT("foreign profile unchanged"), Foreign->GetCollisionProfileName(), OriginalProfile);
	});

	It("broadcasts OnBroken once with the context", [this]()
	{
		USKKBBreakableTestListener* Listener = Listen();
		if (!Breakable || !Listener)
		{
			return;
		}
		BeginOwnerPlay();
		AActor* Breaker = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("the breaker"), Breaker))
		{
			return;
		}
		FSKKBBreakContext Context = MakeContext();
		Context.Breaker = Breaker;

		if (!TestTrue(TEXT("the break"), Breakable->Break(Context)))
		{
			return;
		}
		TestEqual(TEXT("one broadcast"), Listener->BrokenCount, 1);
		TestTrue(TEXT("the breakable"), Listener->LastBreakable == Breakable);
		TestTrue(TEXT("the breaker"), Listener->LastContext.Breaker.Get() == Breaker);
		TestTrue(TEXT("the point"), Listener->LastContext.PointCm.Equals(Context.PointCm, UE_KINDA_SMALL_NUMBER));
		TestTrue(TEXT("the velocity"),
			Listener->LastContext.BreakerVelocityCmS.Equals(Context.BreakerVelocityCmS, UE_KINDA_SMALL_NUMBER));
	});

	It("breaks only once", [this]()
	{
		USKKBBreakableTestListener* Listener = Listen();
		if (!Breakable || !Listener)
		{
			return;
		}
		BeginOwnerPlay();
		TestTrue(TEXT("the first break"), Breakable->Break(MakeContext()));
		TestFalse(TEXT("the second break"), Breakable->Break(MakeContext()));
		TestEqual(TEXT("still one broadcast"), Listener->BrokenCount, 1);
	});

	It("fades the owner out over FadeSeconds", [this]()
	{
		if (!Breakable || !Owner)
		{
			return;
		}
		Breakable->FadeSeconds = 0.2f;
		BeginOwnerPlay();
		const FVector StartScale = Owner->GetActorScale3D();
		if (!TestTrue(TEXT("the break"), Breakable->Break(MakeContext())))
		{
			return;
		}
		TestTrue(TEXT("fade enables tick"), Breakable->IsComponentTickEnabled());
		Tick(0.1f);
		TestTrue(TEXT("half way the scale is half"), Owner->GetActorScale3D().Equals(StartScale * 0.5f, 0.01f));
		TestFalse(TEXT("still visible half way"), Owner->IsHidden());
		Tick(0.11f);
		TestTrue(TEXT("hidden once the fade is over"), Owner->IsHidden());
		TestFalse(TEXT("completed fade disables tick"), Breakable->IsComponentTickEnabled());
	});

	It("hides at once with a zero fade", [this]()
	{
		if (!Breakable || !Owner)
		{
			return;
		}
		Breakable->FadeSeconds = 0.f;
		BeginOwnerPlay();
		if (!TestTrue(TEXT("the break"), Breakable->Break(MakeContext())))
		{
			return;
		}
		TestTrue(TEXT("hidden at once"), Owner->IsHidden());
		TestTrue(TEXT("scale is unchanged"), Owner->GetActorScale3D().Equals(FVector::OneVector));
		TestFalse(TEXT("no fade to tick"), Breakable->IsComponentTickEnabled());
	});

	It("restores mid-fade", [this]()
	{
		if (!Breakable || !Owner)
		{
			return;
		}
		Breakable->FadeSeconds = 0.2f;
		BeginOwnerPlay();
		const FVector StartScale = Owner->GetActorScale3D();
		if (!TestTrue(TEXT("the break"), Breakable->Break(MakeContext())))
		{
			return;
		}
		Tick(0.05f);
		Breakable->Restore();
		TestFalse(TEXT("restore disables tick"), Breakable->IsComponentTickEnabled());
		Tick(0.2f);
		TestFalse(TEXT("not broken any more"), Breakable->IsBroken());
		TestTrue(TEXT("the scale is back"), Owner->GetActorScale3D().Equals(StartScale, UE_KINDA_SMALL_NUMBER));
		TestFalse(TEXT("visible again"), Owner->IsHidden());
	});

	It("restores scale, visibility and the collider", [this]()
	{
		USKKBBreakableTestListener* Listener = Listen();
		if (!Breakable || !Owner || !RootSphere || !Listener)
		{
			return;
		}
		Breakable->FadeSeconds = 0.2f;
		BeginOwnerPlay();
		const FVector StartScale = Owner->GetActorScale3D();
		if (!TestTrue(TEXT("the first break"), Breakable->Break(MakeContext())))
		{
			return;
		}
		Tick(0.2f);
		TestTrue(TEXT("hidden after the fade"), Owner->IsHidden());

		Breakable->Restore();
		TestFalse(TEXT("not broken any more"), Breakable->IsBroken());
		TestTrue(TEXT("the scale is back"), Owner->GetActorScale3D().Equals(StartScale, UE_KINDA_SMALL_NUMBER));
		TestFalse(TEXT("visible again"), Owner->IsHidden());
		TestEqual(TEXT("the collider's profile"), RootSphere->GetCollisionProfileName().ToString(),
			FString(TEXT("SKKBBreakable")));
		TestEqual(TEXT("query only again"), static_cast<int32>(RootSphere->GetCollisionEnabled()),
			static_cast<int32>(ECollisionEnabled::QueryOnly));

		TestTrue(TEXT("the second break works"), Breakable->Break(MakeContext()));
		TestEqual(TEXT("it broadcasts again"), Listener->BrokenCount, 2);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

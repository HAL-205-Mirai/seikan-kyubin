#include "Delivery/DeliveryPrototype.h"
#include "Delivery/PlanetDeliveryDistrict.h"
#include "Flight/Ship/ShipPawn.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "InputCoreTypes.h"
#include "Components/TextBlock.h"

namespace {
 FString SlotName(const FString& Prefix,int32 Slot) { return Prefix+(Slot<0 ? TEXT("_Latest") : FString::Printf(TEXT("_%d"),Slot)); }
 UOrbitSessionSave* ReadSlot(const FString& Prefix,int32 Slot) {
   if (!UGameplayStatics::DoesSaveGameExist(SlotName(Prefix,Slot),0)) return nullptr;
   auto* S=Cast<UOrbitSessionSave>(UGameplayStatics::LoadGameFromSlot(SlotName(Prefix,Slot),0));
   return S && S->Version==1 ? S : nullptr;
 }
 AStaticMeshActor* SpawnVisual(UWorld* W,UStaticMesh* Mesh,FVector Position,float Size,const FName Tag) {
   if (!Mesh) return nullptr;
   auto* A=W->SpawnActor<AStaticMeshActor>(Position,FRotator::ZeroRotator);
   if (!A) return nullptr;
   auto* C=A->GetStaticMeshComponent();C->SetMobility(EComponentMobility::Movable);C->SetStaticMesh(Mesh);
   C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCastShadow(false);
   const float Length=FMath::Max3(Mesh->GetBoundingBox().GetSize().X,Mesh->GetBoundingBox().GetSize().Y,Mesh->GetBoundingBox().GetSize().Z);
   A->SetActorScale3D(FVector(Size/FMath::Max(Length,1.f)));A->Tags.Add(Tag);return A;
 }
 float CoreRadius(AActor* A,const TCHAR* Match,float Fallback) {
   TArray<UStaticMeshComponent*> C;A->GetComponents(C);
   for (auto* M:C) if (M->GetName().Contains(Match) && M->GetStaticMesh()) {
     const FVector E=M->Bounds.BoxExtent;return FMath::Max(500.f,static_cast<float>(FMath::Min3(E.X,E.Y,E.Z)));
   }
   return Fallback;
 }
}
bool ADeliveryPrototype::HasSession(int32 Slot) const {
 if (UGameplayStatics::DoesSaveGameExist(SlotName(SessionSavePrefix,Slot),0)) return ReadSlot(SessionSavePrefix,Slot)!=nullptr;
 return Slot==-1 && SessionSavePrefix==TEXT("OrbitExpressSession") && (UGameplayStatics::DoesSaveGameExist(TEXT("OrbitExpressProgress"),0) || UGameplayStatics::DoesSaveGameExist(UpgradeSaveSlot,0));
}
FString ADeliveryPrototype::GetSessionDescription(int32 Slot) const {
 const FString Label=Slot==0 ? TEXT("AUTO") : FString::Printf(TEXT("SLOT %d"),Slot);
 if (const auto* S=ReadSlot(SessionSavePrefix,Slot)) return FString::Printf(TEXT("%s | %s | PARTS %d | CANNON %d"),*Label,*S->Written.ToString(TEXT("%m/%d %H:%M")),S->Parts,S->Cannon);
 return Label+TEXT(" | EMPTY / 空");
}
void ADeliveryPrototype::WriteLegacyProgress() {
 if (!bSaveProgress || !bSaveRecords || SessionSavePrefix!=TEXT("OrbitExpressSession")) return;
 auto* P=Cast<UDeliveryCampaignSave>(UGameplayStatics::CreateSaveGameObject(UDeliveryCampaignSave::StaticClass()));P->CompletedMask=CompletedDestinationMask;
 UGameplayStatics::SaveGameToSlot(P,TEXT("OrbitExpressProgress"),0);
 auto* U=Cast<UDeliveryUpgradeSave>(UGameplayStatics::CreateSaveGameObject(UDeliveryUpgradeSave::StaticClass()));
 U->Parts=UpgradeParts;U->Engine=EngineLevel;U->Fuel=FuelLevel;U->Cannon=CannonLevel;
 UGameplayStatics::SaveGameToSlot(U,UpgradeSaveSlot,0);
}
bool ADeliveryPrototype::SaveSession(int32 Slot) {
 if (!Ship || !bSessionStarted || !bSaveProgress || !bSaveRecords || Slot<0 || Slot>3) return false;
 auto* S=Cast<UOrbitSessionSave>(UGameplayStatics::CreateSaveGameObject(UOrbitSessionSave::StaticClass()));
 S->Written=FDateTime::Now();S->CompletedMask=CompletedDestinationMask;
 S->Parts=UpgradeParts;S->Engine=EngineLevel;S->Fuel=FuelLevel;S->Cannon=CannonLevel;
 S->Destination=ActiveDestinationIndex;S->CargoType=static_cast<int32>(CargoType);
 S->Order=bOrderAccepted;S->Finished=bRunFinished;S->Success=bChallengeComplete;
 // Save in-flight parcels back into inventory; never lose cargo by saving mid-shot.
 S->Cargo=Cargo+ForwardCargoPending+(Parcel ? 1 : 0);S->Delivered=Delivered;S->Score=Score;S->Combo=Combo;
 S->Elapsed=OrderElapsed;S->Integrity=FuelIntegrity;S->FuelAmount=Ship->ShipFuel;S->Health=Ship->HullHealth;
 S->Position=Ship->GetActorLocation();S->Rotation=Ship->GetActorRotation();S->Pickups=CollectedPickupIds;
 for (APlanetDeliveryDistrict* D:PlanetDistricts) if (IsValid(D)) {
   const int32 I=Destinations.IndexOfByPredicate([&](const FDeliveryDestination& X){return X.Planet==D->HostPlanet;});
   if (I==INDEX_NONE) continue;
   FOrbitDistrictSave Entry;Entry.Planet=I;Entry.Type=static_cast<int32>(D->DistrictType);Entry.Stage=D->DevelopmentStage;
   Entry.Normal=D->GetActorTransform().TransformVectorNoScale(D->AnchorNormal).GetSafeNormal();S->Districts.Add(Entry);
 }
 const bool Ok=UGameplayStatics::SaveGameToSlot(S,SlotName(SessionSavePrefix,Slot),0);
 if (Ok) { LatestSession=S;UGameplayStatics::SaveGameToSlot(S,SlotName(SessionSavePrefix,-1),0);SessionAutosaveClock=0; }
 else { Message=TEXT("SAVE FAILED | Check disk space and write access");MessageTime=6; }
 return Ok;
}
void ADeliveryPrototype::RespawnAtStation() {
 if (!Ship) return;
 ++ForwardCargoGeneration;ForwardCargoPending=0;DestroyParcel();StopCargoAudio();
 bOrbiting=bAiming=false;Ship->SetDeliveryOrbit(false,FVector::ZeroVector,FVector::ZeroVector,Center());
 Ship->EnvironmentAcceleration=FVector::ZeroVector;Ship->EnvironmentControlScale=1;Ship->EnvironmentShake=0;
 Ship->RespawnNow();Ship->SetActorLocation(GetStationPoint()+FVector(2500,0,0),false,nullptr,ETeleportType::TeleportPhysics);
 Ship->RefuelShip(25);bShowOrderBoard=bShowShipyard=false;
}
void ADeliveryPrototype::StartNewSession() {
 if (!Ship) return;
 CompletedDestinationMask=0;UnlockedPlanetCount=1;BoardDestinationIndex=0;ActivateDestination(0);RefreshBarriers();
 UpgradeParts=EngineLevel=FuelLevel=CannonLevel=0;Ship->SetPartsUpgrades(0,0,0);
 bOrderAccepted=false;RestartRoute();bOrderAccepted=false;bShowOrderBoard=false;bRunFinished=false;
 CollectedPickupIds.Empty();for (APlanetDeliveryDistrict* D:PlanetDistricts) if (IsValid(D)) D->Destroy();PlanetDistricts.Empty();
 RespawnAtStation();Ship->RefuelShip();bSessionStarted=true;bNewGameConfirm=false;
 RebuildExploration();WriteLegacyProgress();CloseSessionMenu();SaveSession();
 Message=TEXT("NEW COURIER | E: dispatch order | Deliver to 01 first | No cannon: buy at station U");MessageTime=9;
}
bool ADeliveryPrototype::LoadSession(int32 Slot) {
 if (!Ship) return false;
 auto* S=ReadSlot(SessionSavePrefix,Slot);if (!S) return false;
 // Only the completed prefix unlocks progression, even if a corrupt/old mask has later bits set.
 CompletedDestinationMask=0;
 for (int32 I=0;I<Destinations.Num();++I) { if (!(S->CompletedMask&(1<<I))) break;CompletedDestinationMask|=1<<I; }
 UnlockedPlanetCount=1;while (UnlockedPlanetCount<Destinations.Num() && (CompletedDestinationMask&(1<<(UnlockedPlanetCount-1)))) ++UnlockedPlanetCount;
 UpgradeParts=FMath::Clamp(S->Parts,0,999999);EngineLevel=FMath::Clamp(S->Engine,0,3);FuelLevel=FMath::Clamp(S->Fuel,0,3);CannonLevel=FMath::Clamp(S->Cannon,0,3);
 ActivateDestination(FMath::Clamp(S->Destination,0,FMath::Max(0,UnlockedPlanetCount-1)));BoardDestinationIndex=ActiveDestinationIndex;RefreshBarriers();
 Ship->SetPartsUpgrades(EngineLevel,FuelLevel,CannonLevel);RespawnAtStation();
 // Load at rest; a saved warp never replays into a collision.
 if (!S->Position.ContainsNaN() && S->Position.Size()<1.e9 && !S->Rotation.ContainsNaN()) Ship->SetActorLocationAndRotation(S->Position,S->Rotation,false,nullptr,ETeleportType::TeleportPhysics);
 Ship->ShipFuel=FMath::Clamp(S->FuelAmount,0.f,Ship->MaxShipFuel);Ship->HullHealth=FMath::Clamp(S->Health,1.f,Ship->MaxHullHealth);
 CargoType=static_cast<EDeliveryCargoType>(FMath::Clamp(S->CargoType,1,3));bOrderAccepted=S->Order;
 bRunFinished=S->Finished;bChallengeComplete=S->Success;bResultDismissed=true;
 Cargo=FMath::Clamp(S->Cargo,0,StartingCargo);Delivered=FMath::Clamp(S->Delivered,0,DeliveryGoal);Score=FMath::Max(0,S->Score);Combo=FMath::Max(0,S->Combo);
 OrderElapsed=FMath::Max(0.f,S->Elapsed);ChallengeElapsed=OrderElapsed;FuelIntegrity=FMath::Clamp(S->Integrity,0.f,100.f);bChallengeStarted=bOrderAccepted;
 CollectedPickupIds=S->Pickups;RebuildExploration();
 for (APlanetDeliveryDistrict* D:PlanetDistricts) if (IsValid(D)) D->Destroy();PlanetDistricts.Empty();
 if (auto* Palette=DistrictPalette.LoadSynchronous()) for (const auto& Entry:S->Districts) {
   if (!Destinations.IsValidIndex(Entry.Planet) || Entry.Type<1 || Entry.Type>3) continue;
   auto& Destination=Destinations[Entry.Planet];const auto Type=static_cast<EDeliveryCargoType>(Entry.Type);
   const auto& Meshes=Type==EDeliveryCargoType::Fuel ? Palette->FactoryMeshes : Type==EDeliveryCargoType::Missile ? Palette->BaseMeshes : Palette->HousingMeshes;
   auto* D=GetWorld()->SpawnActor<APlanetDeliveryDistrict>();if (!D) continue;
   D->Initialize(Destination.Planet,Destination.Planet->GetActorLocation(),Destination.Radius,Entry.Normal,Type,Meshes,.1f,Palette,DistrictBuildingSize);
   for (int32 I=0;I<FMath::Clamp(Entry.Stage,0,3);++I) D->AddDeliveryStage();PlanetDistricts.Add(D);
 }
 LatestSession=S;bSessionStarted=true;bNewGameConfirm=false;CloseSessionMenu();WriteLegacyProgress();
 Message=TEXT("SAVE LOADED | Progress, upgrades, cargo and exploration restored | Flight resumes at rest");MessageTime=6;
 return true;
}
bool ADeliveryPrototype::ContinueSession() {
 if (bSessionStarted) { CloseSessionMenu();return true; }
 if (LoadSession(-1) || LoadSession(0)) return true;
 if (!HasSession(-1)) return false;
 // Legacy migration uses values already loaded by InitializeCampaign / LoadShipUpgrades.
 bSessionStarted=true;RespawnAtStation();Ship->RefuelShip();CloseSessionMenu();SaveSession();
 Message=TEXT("LEGACY SAVE IMPORTED | Planet unlocks and purchased upgrades preserved");MessageTime=7;return true;
}
void ADeliveryPrototype::OpenSessionMenu() {
 if (!Ship) return;
 auto* PC=UGameplayStatics::GetPlayerController(this,0);if (!PC) return;
 if (auto* F=Cast<AFCSPlayerController>(PC)) { F->ClosePauseMenu();if(F->IsPrototypeDebugOpen())F->TogglePrototypeDebug(); }
 bSessionMenuOpen=true;bNewGameConfirm=false;Ship->bSessionFrozen=true;Ship->bFlightControlsBlocked=true;
 Ship->ReturnToNormalFlight(0,true);Ship->EnvironmentShake=0;
 if (!SessionMenu) { SessionMenu=CreateWidget<UOrbitSessionMenu>(PC);SessionMenu->Director=this; }
 SessionMenu->Rebuild();
 if (!SessionMenu->IsInViewport()) SessionMenu->AddToViewport(90);PC->SetViewTarget(SessionCamera ? SessionCamera.Get() : Ship.Get());
 if (Overlay) Overlay->SetVisibility(ESlateVisibility::Hidden);
 FInputModeUIOnly Mode;if(SessionMenu->First)Mode.SetWidgetToFocus(SessionMenu->First->TakeWidget());Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
 PC->SetInputMode(Mode);PC->SetShowMouseCursor(true);
}
void ADeliveryPrototype::CloseSessionMenu() {
 if (!bSessionStarted) return;
 bSessionMenuOpen=false;if (SessionMenu)SessionMenu->RemoveFromParent();
 if (Ship) {Ship->bSessionFrozen=false;Ship->bFlightControlsBlocked=false;}
 if (Overlay)Overlay->SetVisibility(ESlateVisibility::HitTestInvisible);
 if (auto* PC=UGameplayStatics::GetPlayerController(this,0)) { PC->SetViewTarget(Ship);PC->SetInputMode(FInputModeGameOnly());PC->SetShowMouseCursor(false);PC->FlushPressedKeys(); }
}
void ADeliveryPrototype::HandleSessionAction(int32 Action) {
 if (!SessionMenu) return;
 if (Action==1) { if (!ContinueSession()) SessionMenu->Status->SetText(FText::FromString(TEXT("No valid save / 没有可用存档"))); }
 else if (Action==2) {if (!bNewGameConfirm) {bNewGameConfirm=true;SessionMenu->Rebuild();} else StartNewSession();}
 else if (Action==3 || Action==4) {bNewGameConfirm=false;SessionMenu->Rebuild(Action==3 ? 1 : 2);}
 else if (Action==5) { if (auto* PC=Cast<AFCSPlayerController>(UGameplayStatics::GetPlayerController(this,0))) {bSettingsFromSession=true;PC->OpenPauseMenu();} }
 else if (Action==6) { if (bSessionStarted && !SaveSession()) {SessionMenu->Status->SetText(FText::FromString(TEXT("SAVE FAILED. F10 to resume; check disk space.")));return;} UKismetSystemLibrary::QuitGame(this,UGameplayStatics::GetPlayerController(this,0),EQuitPreference::Quit,false); }
 else if (Action==9) SessionMenu->Rebuild();
 else if (Action>=100 && Action<=103) { if (!LoadSession(Action-100))SessionMenu->Status->SetText(FText::FromString(TEXT("Unable to load this save."))); }
 else if (Action>=201 && Action<=203) {const bool Ok=SaveSession(Action-200);SessionMenu->Rebuild(2);SessionMenu->Status->SetText(FText::FromString(Ok ? TEXT("SAVED / 已保存") : TEXT("SAVE FAILED / 保存失败")));}
}
void ADeliveryPrototype::InitializeAdventure() {
 bAdventureInitialized=true;
 // Select the luminous core, never the enormous sky/atmosphere bounds.
 for (TActorIterator<AActor> It(GetWorld());It;++It) {
   const FString Class=It->GetClass()->GetName();
   if (Class.Contains(TEXT("BP_BlackHole"))) {
     BlackHoleCenter=It->GetActorLocation();const float R=CoreRadius(*It,TEXT("BlackHole"),3000);
     if (BlackHoleCaptureRadius<=0)BlackHoleCaptureRadius=FMath::Clamp(R,1000.f,15000.f);
     if (BlackHoleDangerRadius<=0)BlackHoleDangerRadius=BlackHoleCaptureRadius*12;
   }
   if (Class==TEXT("BP_Star_C")) {StarCenter=It->GetActorLocation();if(StarWarningRadius<=0)StarWarningRadius=CoreRadius(*It,TEXT("Star"),15000)*2.2f;}
 }
 auto* C=GetWorld()->SpawnActor<ACameraActor>();SessionCamera=C;
 if (C) {FVector Offset(BlackHoleDangerRadius*2,-BlackHoleDangerRadius,BlackHoleDangerRadius*.5f);C->SetActorLocation(BlackHoleCenter+Offset);C->SetActorRotation((-Offset).Rotation());C->GetCameraComponent()->SetFieldOfView(65);}
 RebuildExploration();
 // Existing automation explicitly disables persistence, so gameplay tests remain isolated.
 if (bShowMainMenuOnStart && bSaveProgress && bSaveRecords) OpenSessionMenu();else bSessionStarted=true;
}
void ADeliveryPrototype::RebuildExploration() {
 for (AActor* A:ExplorationPickups)if(IsValid(A))A->Destroy();ExplorationPickups.Empty();PickupLocations.Empty();
 for (AActor* A:TrafficShips)if(IsValid(A))A->Destroy();TrafficShips.Empty();TrafficStarts.Empty();TrafficEnds.Empty();TrafficPhases.Empty();
 auto* Parts=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/SFCrates/StaticMeshes/SM_Crate_03.SM_Crate_03"));
 auto* Fuel=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/SFCrates/StaticMeshes/SM_Crate_16.SM_Crate_16"));
 auto* Transport=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/PolygonSciFiSpace/Meshes/Vehicles/SM_Ship_Transport_01.SM_Ship_Transport_01"));
 for (int32 I=0;I<Destinations.Num();++I) {
   const FVector End=Destinations[I].Planet->GetActorLocation();const FVector Delta=End-GetStationPoint();
   const FVector Side=FVector::CrossProduct(Delta.GetSafeNormal(),FVector::UpVector).GetSafeNormal();
   for (int32 J=0;J<6;++J) {
     const int32 Id=I*6+J;
     const FVector Location=FMath::Lerp(GetStationPoint(),End,.12f+J*.11f)+Side*(J%2 ? 4500 : -4500)+FVector(0,0,2000);
     auto* A=CollectedPickupIds.Contains(Id) ? nullptr : SpawnVisual(GetWorld(),J%2 ? Fuel : Parts,Location,500,TEXT("ExplorationCargo"));
     ExplorationPickups.Add(A);PickupLocations.Add(Location);
     if (A) A->SetActorHiddenInGame(!IsDestinationUnlocked(I));
   }
   // Arrival arc stays outside the planet; NPCs are scenery and never block the player.
   for (int32 J=0;J<2;++J) {
     auto* A=SpawnVisual(GetWorld(),Transport,GetStationPoint(),1800,TEXT("CivilianTransport"));TrafficShips.Add(A);
     TrafficStarts.Add(GetStationPoint()+Side*(10000+J*5000)+FVector(0,0,7000));
     TrafficEnds.Add(End-Delta.GetSafeNormal()*(Destinations[I].Radius*4+15000)+Side*10000);
     TrafficPhases.Add(J*.5f+I*.13f);
   }
 }
}
bool ADeliveryPrototype::TickAdventure(float Dt) {
 if (!bAdventureInitialized)InitializeAdventure();
 auto* PC=UGameplayStatics::GetPlayerController(this,0);if (!PC) return true;
 if (bSessionMenuOpen) {
   Ship->bSessionFrozen=true;
   if (bSettingsFromSession) {const auto* F=Cast<AFCSPlayerController>(PC);if(F && !F->IsPauseMenuOpen()){bSettingsFromSession=false;OpenSessionMenu();}}
   return true;
 }
 Ship->bSessionFrozen=false;
 const bool Menu=PC->IsInputKeyDown(EKeys::F10),Quick=PC->IsInputKeyDown(EKeys::F5);
 if(Menu && !bSessionKeyWasDown){SaveSession();OpenSessionMenu();bSessionKeyWasDown=true;return true;}bSessionKeyWasDown=Menu;
 if(Quick && !bQuickSaveWasDown){Message=SaveSession() ? TEXT("AUTOSAVE UPDATED") : TEXT("SAVE FAILED");MessageTime=3;}bQuickSaveWasDown=Quick;
 SessionAutosaveClock+=Dt;if(SessionAutosaveClock>=30 && !bOrbiting && ForwardCargoPending==0)SaveSession();
 const float T=GetWorld()->GetTimeSeconds();
 NearbyPickupHint.Reset();float Nearest=60000;
 for(int32 I=0;I<ExplorationPickups.Num();++I)if(auto* A=ExplorationPickups[I].Get()) {
   const bool Available=IsDestinationUnlocked(I/6);A->SetActorHiddenInGame(!Available);if(!Available)continue;
   A->SetActorRotation(FRotator(0,T*22+I*31,0));
   const float D=FVector::Distance(Ship->GetActorLocation(),PickupLocations[I]);
   const bool IsFuel=I%2!=0;
   if (D<Nearest) {Nearest=D;NearbyPickupHint=FString::Printf(TEXT("SALVAGE: %s %.0f m | Fly within 30 m"),IsFuel ? TEXT("FUEL") : TEXT("PARTS +2"),D/100);}
   if(D<3000 && !bOrbiting && (!IsFuel || Ship->ShipFuel<Ship->MaxShipFuel-1)) {
     CollectedPickupIds.AddUnique(I);A->Destroy();ExplorationPickups[I]=nullptr;
     if(IsFuel)Ship->RefuelShip(30);else AwardUpgradeParts(2);
     PlayCargoClip(SuccessAudio,.45f,1);SaveSession();Message=IsFuel ? TEXT("SALVAGED FUEL +30") : TEXT("SALVAGED +2 PARTS | U at station: upgrades");MessageTime=4;
   }
 }
 for(int32 I=0;I<TrafficShips.Num();++I)if(auto* A=TrafficShips[I].Get()) {
   const bool Available=IsDestinationUnlocked(I/2);A->SetActorHiddenInGame(!Available);if(!Available)continue;
   const FVector Start=TrafficStarts[I],End=TrafficEnds[I];const float Duration=FMath::Max(20.,FVector::Distance(Start,End)/18000.);
   const float Phase=FMath::Fmod(T/Duration+TrafficPhases[I],2.f);const float U=Phase<1 ? Phase : 2-Phase;
   const FVector Side=FVector::CrossProduct((End-Start).GetSafeNormal(),FVector::UpVector).GetSafeNormal();
   const FVector P=FMath::Lerp(Start,End,U)+Side*FMath::Sin(U*PI)*20000+FVector(0,0,FMath::Sin(U*PI)*15000);
   FVector Tangent=(End-Start)+Side*FMath::Cos(U*PI)*PI*20000+FVector(0,0,FMath::Cos(U*PI)*PI*15000);if(Phase>=1)Tangent=-Tangent;
   A->SetActorLocationAndRotation(P,FRotationMatrix::MakeFromYZ(Tangent.GetSafeNormal(),FVector::UpVector).Rotator());
 }
 EnvironmentWarning.Reset();BlackHoleInfluence=0;Ship->EnvironmentAcceleration=FVector::ZeroVector;Ship->EnvironmentControlScale=1;Ship->EnvironmentShake=0;
 if(StarWarningRadius>0 && FVector::Distance(Ship->GetActorLocation(),StarCenter)<StarWarningRadius)EnvironmentWarning=TEXT("HIGH TEMPERATURE | TOO CLOSE TO STAR! / 高温：离恒星太近！");
 const FVector ToHole=BlackHoleCenter-Ship->GetActorLocation();const float Distance=ToHole.Size();
 if(BlackHoleDangerRadius>0 && Distance<BlackHoleDangerRadius && !bOrbiting) {
   if(Distance<=BlackHoleCaptureRadius) {
     ++BlackHoleRescues;RespawnAtStation();SaveSession();Message=TEXT("BLACK HOLE CAPTURE | Emergency recovery at mining station | Progress preserved");MessageTime=8;return false;
   }
   BlackHoleInfluence=FMath::Clamp(1-Distance/BlackHoleDangerRadius,0.f,1.f);
   // Game-scaled inverse-square attraction, not a relativistic simulation.
   const float Ratio=BlackHoleDangerRadius/FMath::Max(Distance,BlackHoleCaptureRadius);
   const float Acceleration=FMath::Min(12000.f,100.f*Ratio*Ratio)*FMath::SmoothStep(0.f,.15f,BlackHoleInfluence);
   Ship->EnvironmentAcceleration=ToHole.GetSafeNormal()*Acceleration;
   Ship->EnvironmentControlScale=FMath::Lerp(1.f,.35f,BlackHoleInfluence);Ship->EnvironmentShake=BlackHoleInfluence*2;
   EnvironmentWarning=TEXT("BLACK HOLE GRAVITY | ACCELERATE AWAY! / 黑洞引力：加速远离！");
 }
 return false;
}

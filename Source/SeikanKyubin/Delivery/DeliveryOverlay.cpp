#include "Delivery/DeliveryPrototype.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Flight/Ship/ShipPawn.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"

int32 UDeliveryOverlay::NativePaint(const FPaintArgs& Args,const FGeometry& G,const FSlateRect& Culling,
    FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool bEnabled) const
{
    int32 L=Super::NativePaint(Args,G,Culling,Out,Layer,Style,bEnabled)+1;
    if (!Delivery) return L;
    const FVector2D Size=G.GetLocalSize();
    static const FSlateFontInfo Large=FCoreStyle::GetDefaultFontStyle("Bold",20);
    static const FSlateFontInfo Small=FCoreStyle::GetDefaultFontStyle("Regular",13);
    const FLinearColor Cyan(0.2f,0.85f,1.0f),Orange(1.0f,0.55f,0.14f),White(0.9f,0.95f,1.0f);
    auto Box=[&](FVector2D P,FVector2D S,FLinearColor Color)
    {
        FSlateDrawElement::MakeBox(Out,L,G.ToPaintGeometry(S,FSlateLayoutTransform(P)),FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,Color);
    };
    auto Text=[&](FVector2D P,const FString& S,const FSlateFontInfo& Font,FLinearColor Color)
    {
        FSlateDrawElement::MakeText(Out,L+1,G.ToPaintGeometry(FVector2D(1,1),FSlateLayoutTransform(P)),S,Font,ESlateDrawEffect::None,Color);
    };
    APlayerController* HullPC=UGameplayStatics::GetPlayerController(this,0);
    // The damage flash reads the old ship's LastHullDamageTime, AShipPawn state the plugin ship does not have.
    const AShipPawn* HullShip=HullPC ? Cast<AShipPawn>(HullPC->GetPawn()) : nullptr;
    if (HullShip)
    {
        const float Age=GetWorld()->GetTimeSeconds()-HullShip->LastHullDamageTime;
        if (Age>=0.0f && Age<0.75f)
            Box(FVector2D::ZeroVector,Size,FLinearColor(0.9f,0.015f,0.015f,0.35f*(1.0f-Age/0.75f)));
    }
    static const FSlateFontInfo Hud=FCoreStyle::GetDefaultFontStyle("Regular",18);
    static const FSlateFontInfo Tiny=FCoreStyle::GetDefaultFontStyle("Regular",15);
    static const FSlateFontInfo Title=FCoreStyle::GetDefaultFontStyle("Bold",22);
    if (!Delivery->EnvironmentWarning.IsEmpty()) {
        Box(FVector2D(Size.X*.22f,Size.Y*.18f),FVector2D(Size.X*.56f,62),FLinearColor(.18f,.015f,.01f,.85f));
        Text(FVector2D(Size.X*.24f,Size.Y*.19f),Delivery->EnvironmentWarning,Hud,FLinearColor(1,.25f,.2f));
    }
    if (!Delivery->NearbyPickupHint.IsEmpty()) Text(FVector2D(Size.X*.32f,Size.Y*.72f),Delivery->NearbyPickupHint,Hud,FLinearColor(.35f,.95f,.55f));
    if (Delivery->bEnableAdventure) Text(FVector2D(20,Size.Y-105),TEXT("F5 SAVE | F10 MENU | SCATTERED CARGO: PARTS / FUEL"),Small,Cyan);
    const bool Bonus=Delivery->IsBonusWindowOpen();
    const FLinearColor Green(0.35f,0.95f,0.55f),Red(1.0f,0.25f,0.2f),Panel(0.015f,0.035f,0.052f,0.72f);
    const int32 Remaining=FMath::CeilToInt(Delivery->GetTimeRemaining());
    const bool Food=Delivery->CargoType==EDeliveryCargoType::Food;
    const FLinearColor CargoColor=Delivery->CargoType==EDeliveryCargoType::Fuel ? Green : Delivery->CargoType==EDeliveryCargoType::Missile ? Orange : Cyan;
    const float Margin=22.0f,PanelW=FMath::Clamp(static_cast<float>(Size.X*0.255f),190.0f,285.0f);
    auto Short=[](const FString& Value,int32 Length) { return Value.Len()>Length ? Value.Left(Length-3)+TEXT("...") : Value; };
    auto Card=[&](FVector2D P,FVector2D Dimensions,FLinearColor Accent) {
        Box(P,Dimensions,Panel); Box(P,FVector2D(Dimensions.X,2),Accent.CopyWithNewOpacity(0.85f));
    };
    Text(FVector2D(Margin,17),TEXT("ORBIT / EXPRESS"),Tiny,Cyan);
    // Objectives at top left; resource bars remain compact at top center.
    Card(FVector2D(Margin,44),FVector2D(PanelW,115),Orange);
    Text(FVector2D(Margin+12,56),TEXT("OBJECTIVE"),Title,Orange);
    const FString Objective=Delivery->IsNavigatingToStation() ? TEXT("RETURN TO DISPATCH") : FString::Printf(TEXT("DELIVER %s"),*Delivery->GetCargoName());
    Text(FVector2D(Margin+12,81),Objective,Hud,White);
    Text(FVector2D(Margin+12,102),Short(Delivery->GetNavigationName(),27),Tiny,Cyan);
    for (int32 I=0;I<FMath::Min(Delivery->DeliveryGoal,8);++I)
        Box(FVector2D(Margin+12+I*24,131),FVector2D(18,6),I<Delivery->Delivered ? Orange : FLinearColor(0.20f,0.27f,0.30f));
    Text(FVector2D(Margin+110,124),FString::Printf(TEXT("%d / %d"),Delivery->Delivered,Delivery->DeliveryGoal),Tiny,White);
    if (HullShip) {
        const float BarW=FMath::Min(205.0f,static_cast<float>(Size.X*0.24f));
        const float BX=(Size.X-BarW)*0.5f;
        const float Hull=FMath::Clamp(HullShip->HullHealth/FMath::Max(HullShip->MaxHullHealth,1.0f),0.0f,1.0f);
        const float Fuel=HullShip->GetShipFuelPercent();
        Text(FVector2D(BX,18),FString::Printf(TEXT("HULL %.0f%%"),Hull*100),Tiny,Hull<0.3f ? Orange : Cyan);
        Text(FVector2D(BX,49),FString::Printf(TEXT("FUEL %.0f%%"),Fuel*100),Tiny,Fuel<0.2f ? Orange : Green);
        for (int32 I=0;I<20;++I) {
            const float Segment=(BarW-38)/20;
            Box(FVector2D(BX+I*(Segment+2),35),FVector2D(Segment,7),I<Hull*20 ? Cyan : FLinearColor(0.14f,0.20f,0.24f,0.8f));
            Box(FVector2D(BX+I*(Segment+2),66),FVector2D(Segment,7),I<Fuel*20 ? (Fuel<0.2f ? Orange : Green) : FLinearColor(0.14f,0.20f,0.24f,0.8f));
        }
        const FString FlightState=HullShip->IsWarpRequested() || HullShip->GetWarpAmount()>0.1f ? Short(HullShip->GetWarpStatus(),24) : Delivery->bOrbiting ? TEXT("DELIVERY | GUN LOCKED") : HullShip->IsAutoNavigating() ? TEXT("AUTO NAV") : TEXT("FREE FLIGHT");
        Text(FVector2D(Size.X-Margin-195,20),FlightState,Tiny,Orange);
        if (Fuel<=0.2f) Text(FVector2D(Size.X-Margin-195,46),Fuel<=0 ? TEXT("FUEL EMPTY - REFUEL") : TEXT("LOW FUEL - RETURN"),Tiny,Orange);
    }
    // Cargo and navigation occupy separate lower corners, preserving the center view.
    const float LowerY=Size.Y-160;
    Card(FVector2D(Margin,LowerY),FVector2D(PanelW,112),CargoColor);
    Text(FVector2D(Margin+12,LowerY+12),TEXT("CARGO SYSTEM"),Tiny,CargoColor);
    Text(FVector2D(Margin+12,LowerY+32),Delivery->GetCargoName(),Title,White);
    const FString Condition=Food ? FString::Printf(TEXT("FRESH %.0fs"),Delivery->GetFoodFreshnessRemaining()) : Delivery->CargoType==EDeliveryCargoType::Fuel ? FString::Printf(TEXT("INTACT %.0f%%"),Delivery->FuelIntegrity) : TEXT("READY");
    Text(FVector2D(Margin+100,LowerY+36),Condition,Tiny,Food && Delivery->GetFoodFreshnessRemaining()<30 ? Orange : CargoColor);
    Text(FVector2D(Margin+12,LowerY+56),FString::Printf(TEXT("%d LEFT   SCORE %d"),Delivery->Cargo,Delivery->Score),Hud,White);
    Text(FVector2D(Margin+12,LowerY+79),Delivery->bFreeThrowPrototype ? (Delivery->bUseAssistAiming ? FString::Printf(TEXT("ASSIST AIM | %s"),Delivery->ForwardCargoMode ? TEXT("ACCELERATING") : TEXT("CONSTANT")) : Delivery->GetTrajectoryName()) : TEXT("ORBIT DELIVERY"),Tiny,Cyan);
    const float RX=Size.X-Margin-PanelW;
    Card(FVector2D(RX,LowerY),FVector2D(PanelW,112),Orange);
    Text(FVector2D(RX+12,LowerY+12),TEXT("DESTINATION"),Tiny,Orange);
    Text(FVector2D(RX+12,LowerY+34),Short(Delivery->GetNavigationName(),24),Hud,White);
    if (HullShip) {
        const float Distance=FVector::Dist(HullShip->GetActorLocation(),Delivery->GetNavigationPoint())/100;
        const FString Range=Distance>=1000 ? FString::Printf(TEXT("%.2f KM"),Distance/1000) : FString::Printf(TEXT("%.0f M"),Distance);
        Text(FVector2D(RX+12,LowerY+58),Range,Title,Cyan);
        Text(FVector2D(RX+110,LowerY+61),FString::Printf(TEXT("%.0f M/S"),HullShip->GetVelocity().Size()/100),Tiny,White);
        Text(FVector2D(RX+12,LowerY+84),HullShip->bWarpArrivalBraking ? TEXT("AUTO ARRIVAL") : HullShip->bComfortBraking ? TEXT("BRAKING") : TEXT("Q NAV   Z STOP   E INTERACT"),Tiny,Orange);
    }
    const FString Timer=Delivery->bRunFinished ? TEXT("ORDER FINISHED") : !Delivery->bChallengeStarted ? TEXT("READY") : Remaining<=0 ? TEXT("OVERTIME") : FString::Printf(TEXT("%02d:%02d"),Remaining/60,Remaining%60);
    Text(FVector2D(Size.X*0.5f-52,86),Timer,Tiny,Remaining<30 ? Orange : White);
    if (Delivery->bChallengeStarted && !Delivery->bRunFinished && Bonus)
        Text(FVector2D(Size.X*0.5f-75,104),TEXT("PERFECT WINDOW +200"),Tiny,Green);
    const FString Hint=Delivery->bRunFinished && !Delivery->bResultDismissed ? TEXT("E CLOSE RESULTS    R RETRY") : Delivery->bFreeThrowPrototype ? (HullShip && HullShip->IsArcadeGamepadActive() ? (Delivery->bOrbiting ? TEXT("RT / A DELIVER | WEAPONS LOCKED | E LEAVE ORBIT") : TEXT("LX TURN | RX VIEW | RT FLIGHT | AUTO DELIVERY NEAR PLANET | R3 TUNE")) : (Delivery->bOrbiting ? TEXT("MOUSE / RS AIM | WASD SMALL TRIM | LMB / RT / A DELIVER | E EXIT") : TEXT("W FLIGHT | SPACE WARP | Q NAV | Z STOP | AUTO DELIVERY NEAR PLANET / E DOCK | F2 TUNE"))) : TEXT("SPACE AIM / RELEASE   WASD MOVE   E LEAVE ORBIT   R RETRY   ESC PAUSE");
    Box(FVector2D(Margin,Size.Y-34),FVector2D(Size.X-Margin*2,25),Panel.CopyWithNewOpacity(0.58f));
    Text(FVector2D(Margin+10,Size.Y-29),Hint,Tiny,Cyan);
    const FString Notice=Short(Delivery->Message,static_cast<int32>(FMath::Clamp(Size.X/8.5,45.0,110.0)));
    Text(FVector2D(Margin,Size.Y-186),Notice,Tiny,Orange);
    APlayerController* PC=UGameplayStatics::GetPlayerController(this,0);
    if (!PC) return L+1;
    int32 W,H; PC->GetViewportSize(W,H);
    auto Project=[&](const FVector& World,FVector2D& Screen)
    {
        if (!PC->ProjectWorldLocationToScreen(World,Screen,true)) return false;
        Screen.X*=Size.X/FMath::Max(W,1); Screen.Y*=Size.Y/FMath::Max(H,1);
        return Screen.X>=0 && Screen.X<=Size.X && Screen.Y>=80 && Screen.Y<=Size.Y-60;
    };
    auto Ring=[&](FVector2D P,float Radius,FLinearColor Color)
    {
        TArray<FVector2D> Points; Points.Reserve(33);
        for(int32 I=0;I<=32;++I) { const float A=I*2*PI/32; Points.Add(P+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius); }
        FSlateDrawElement::MakeLines(Out,L+2,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,Color,true,2.0f);
    };
    if (HullShip && Delivery->CannonLevel>0 && !Delivery->bOrbiting && !Delivery->bShowOrderBoard) {
        FVector2D CannonAim;
        if (Project(HullShip->GetCannonMuzzlePoint(1)+HullShip->GetFlightForward()*Delivery->GetMiningCannonRangeM()*100,CannonAim)) {
            const FLinearColor C=Delivery->CanFireMiningCannon() ? Orange : White.CopyWithNewOpacity(.4f);
            Ring(CannonAim,7,C);
            Text(CannonAim+FVector2D(13,8),Delivery->CanFireMiningCannon() ? TEXT("LMB / LT+RT CANNON") : TEXT("CANNON OFFLINE"),Tiny,C);
        }
    }
    if (HullShip)
    {
        FVector2D ShipScreen;
        if (Project(HullShip->GetActorLocation(),ShipScreen))
        {
            const FLinearColor BracketColor=Cyan.CopyWithNewOpacity(0.48f);
            for (int32 Side : {-1,1}) {
                const FVector2D P=ShipScreen+FVector2D(Side*48,-28);
                TArray<FVector2D> Bracket={P+FVector2D(-Side*12,0),P,P+FVector2D(0,48),P+FVector2D(-Side*12,48)};
                FSlateDrawElement::MakeLines(Out,L+2,G.ToPaintGeometry(),Bracket,ESlateDrawEffect::None,BracketColor,true,1.5f);
            }
        }
    }
    if (Delivery->IsPackageInFlight())
    {
        FVector2D CargoScreen;
        if (Project(Delivery->GetParcelPosition(),CargoScreen))
        {
            Ring(CargoScreen,8,CargoColor);
            Box(CargoScreen+FVector2D(10,-40),FVector2D(90,25),FLinearColor(0.01f,0.025f,0.05f,0.85f));
            Text(CargoScreen+FVector2D(14,-35),Delivery->GetCargoName(),Small,CargoColor);
        }
    }
    FVector2D Target;
    if (Delivery->bOrbiting && !Delivery->bRunFinished && Project(Delivery->TargetPoint(),Target))
    {
        const FLinearColor ZoneColor=Bonus ? Green : Orange;
        Ring(Target,Bonus ? 27.0f : 22.0f,ZoneColor);
        {
            FVector2D Lead;
            if (Project(Delivery->GetReceiverLeadPoint(),Lead)) {
                Ring(Lead,9,Cyan);
                Text(Lead+FVector2D(-14,40),TEXT("LEAD"),Tiny,Cyan);
            }
            Text(FVector2D(32,174),TEXT("HOLD POSITION | MOUSE / RIGHT STICK AIM | WASD SMALL TRIM"),Tiny,Cyan);
        }

    }
    if (!Delivery->bOrbiting && HullShip && Delivery->Planet && !(Delivery->bUseAssistAiming && Delivery->IsAssistAimLocked()))
    {
        const float DistanceM=FMath::Max(0.0f,static_cast<float>(FVector::Dist(HullShip->GetActorLocation(),Delivery->GetNavigationPoint()))-(Delivery->IsNavigatingToStation() ? 0.0f : Delivery->PlanetRadius))/100.0f;
        const FString Distance=DistanceM>=1000.0f ? FString::Printf(TEXT("%.1f km"),DistanceM/1000.0f) : FString::Printf(TEXT("%.0f m"),DistanceM);
        const float ETA=Delivery->GetApproachSeconds();
        const FString Label=FString::Printf(TEXT("%s  %s"),*Delivery->GetNavigationName(),*Distance);
        FVector2D Nav;
        if (Project(Delivery->GetNavigationPoint(),Nav))
        {
            Ring(Nav,26,Orange);
            Nav.X=FMath::Clamp(Nav.X,32.0,Size.X-310.0);
            Text(Nav+FVector2D(34,-25),Label,Small,Orange);
            Text(Nav+FVector2D(34,-5),ETA==0.0f ? (Delivery->IsNavigatingToStation() ? TEXT("E  REFUEL / ORDERS") : TEXT("E  ENTER ORBIT")) : (ETA>0.0f ? FString::Printf(TEXT("TO INTERACTION RANGE  %.0f s"),ETA) : TEXT("FOLLOW THE MARKER")),Small,White);
        }
        else if (PC->PlayerCameraManager)
        {
            const FRotator View=PC->PlayerCameraManager->GetCameraRotation();
            const FVector Delta=Delivery->GetNavigationPoint()-PC->PlayerCameraManager->GetCameraLocation();
            FVector2D Direction(FVector::DotProduct(Delta,View.Quaternion().GetRightVector()),-FVector::DotProduct(Delta,View.Quaternion().GetUpVector()));
            if (Direction.SizeSquared()<1.0) Direction=FVector2D(0,-1);
            Direction.Normalize();
            const FVector2D Mid(Size.X*0.5f,Size.Y*0.5f);
            const FVector2D Half(FMath::Max(50.0,Size.X*0.5-80.0),FMath::Max(50.0,Size.Y*0.5-165.0));
            const double Scale=FMath::Min(Half.X/FMath::Max(FMath::Abs(Direction.X),0.001),Half.Y/FMath::Max(FMath::Abs(Direction.Y),0.001));
            Nav=Mid+Direction*Scale;
            const FVector2D Side(-Direction.Y,Direction.X);
            TArray<FVector2D> Arrow={Nav-Direction*16+Side*10,Nav+Direction*7,Nav-Direction*16-Side*10};
            FSlateDrawElement::MakeLines(Out,L+2,G.ToPaintGeometry(),Arrow,ESlateDrawEffect::None,Orange,true,3.0f);
            const FVector2D LabelPos(FMath::Clamp(Nav.X-110.0,32.0,Size.X-310.0),Nav.Y+20);
            Text(LabelPos,Label,Small,Orange);
        }
    }
    if (Delivery->bUseStationCampaign && !Delivery->bShowOrderBoard) {
        for (int32 I=0;I<Delivery->Destinations.Num();++I) {
            if (Delivery->IsDestinationUnlocked(I)) continue;
            const FVector Location=Delivery->Destinations[I].Planet->GetActorLocation();
            FVector2D Locked;
            if (Project(Location,Locked)) {
                Ring(Locked,18,Red);
                Text(Locked+FVector2D(22,0),FString::Printf(TEXT("%s - LOCKED"),*Delivery->Destinations[I].Name),Small,Red);
            }
            if (HullShip && FVector::Dist(HullShip->GetActorLocation(),Location)<Delivery->GetBarrierRadius(I)+15000.0f)
                Text(FVector2D(32,180),TEXT("STARDUST BARRIER | Complete the previous planet order to open this route"),Small,Orange);
        }
    }
    if (!Delivery->bFreeThrowPrototype && Delivery->bAiming && PC->GetPawn())
    {
        const float Error=Delivery->GetAimErrorDegrees();
        const bool Perfect=Error<=Delivery->GetCargoPerfectTolerance();
        const bool Hit=Error<=Delivery->GetCargoHitTolerance();
        const FLinearColor AimColor=!Hit ? Red : Perfect ? Green : Cyan;
        Text(FVector2D(32,Size.Y-142),Perfect && Bonus ? TEXT("PERFECT + BONUS! RELEASE NOW") : Perfect ? TEXT("PERFECT AIM | WAIT FOR BONUS WINDOW OR RELEASE") : Hit ? TEXT("DELIVERY READY | RELEASE TO SEND") : TEXT("MISS | AIM TOWARD THE LEAD MARKER"),Small,AimColor);
        FVector2D Lead;
        if (Project(Delivery->PredictedTargetPoint(),Lead))
        {
            Ring(Lead,10,White);
            Text(Lead+FVector2D(14,8),TEXT("LEAD"),Small,White);
        }
        FVector2D Aim;
        if (Project(Delivery->AimPoint(),Aim)) Ring(Aim,12,AimColor);
        const FVector Start=PC->GetPawn()->GetActorLocation(),End=Delivery->AimPoint();
        
        TArray<FVector2D> Points;
        for(int32 I=0;I<=20;++I)
        {
            const float T=I/20.0f;
            FVector2D P;
            if (Project(Delivery->PreviewPath(T),P)) Points.Add(P);
        }
        if(Points.Num()>1) FSlateDrawElement::MakeLines(Out,L+2,G.ToPaintGeometry(),Points,ESlateDrawEffect::None,AimColor,true,1.5f);
    }
    if (Delivery->bOrbiting && Delivery->bFreeThrowPrototype && !Delivery->bUseAssistAiming && !Delivery->bShowOrderBoard && !Delivery->bRunFinished) {

        FVector2D PlanetScreen;
        if (Delivery->CanFreeAim() && Project(Delivery->Center(),PlanetScreen)) {
            const float Quality=Delivery->GetTimingQuality();
            const FLinearColor Color=Delivery->bAiming ? (Quality>=0.92f ? Green : Quality>=0.55f ? Cyan : Orange) : White;
            Ring(PlanetScreen,24,White);
            if (Delivery->bAiming) Ring(PlanetScreen,24+48*(1-Quality),Color);
            Text(PlanetScreen+FVector2D(78,-12),Delivery->bAiming ? TEXT("LMB / A - THROW") : TEXT("RMB / LT - AIM"),Small,Color);
        }
    }
    if (Delivery->bOrbiting && Delivery->bUseAssistAiming && Delivery->bFreeThrowPrototype && !Delivery->bShowOrderBoard && (!Delivery->bRunFinished || Delivery->bResultDismissed) && HullShip && !HullShip->IsWarpRequested()) {
        const FVector2D Mid=Size*.5;
        const float FOV=PC->PlayerCameraManager ? PC->PlayerCameraManager->GetFOVAngle() : 90;
        const float Area=Size.X*.5f*FMath::Tan(FMath::DegreesToRadians(Delivery->AssistAimConeDeg))/FMath::Tan(FMath::DegreesToRadians(FOV*.5f));
        const FLinearColor AimColor=Delivery->IsAssistAimLocked() ? Green : Cyan.CopyWithNewOpacity(.55f);
        FVector2D Manual;
        if (Project(Delivery->AimPoint(),Manual)) {
            const FLinearColor C=Delivery->IsDeliveryAimAligned() ? Green : White;
            Ring(Manual,5,C);
            for (int Sign:{-1,1}) {
                TArray<FVector2D> Horizontal={Manual+FVector2D(Sign*9,0),Manual+FVector2D(Sign*18,0)};
                TArray<FVector2D> Vertical={Manual+FVector2D(0,Sign*9),Manual+FVector2D(0,Sign*18)};
                FSlateDrawElement::MakeLines(Out,L+5,G.ToPaintGeometry(),Horizontal,ESlateDrawEffect::None,C,true,2);
                FSlateDrawElement::MakeLines(Out,L+5,G.ToPaintGeometry(),Vertical,ESlateDrawEffect::None,C,true,2);
            }
            Text(Manual+FVector2D(-100,22),Delivery->IsDeliveryAimAligned() ? TEXT("AIM READY") : TEXT("YOUR AIM"),Tiny,C);
        }
        if (Delivery->IsAssistAimLocked()) {
            FVector2D AimScreen;
            if (Project(Delivery->AimPoint(),AimScreen)) {
                float Radius=32;
                FVector2D Edge;
                const float WorldRadius=Delivery->GetCargoSpreadRadius();
                const FVector CameraRight=PC->PlayerCameraManager->GetCameraRotation().RotateVector(FVector::RightVector);
                if (Project(Delivery->AimPoint()+CameraRight*WorldRadius,Edge)) Radius=FMath::Clamp(static_cast<float>((Edge-AimScreen).Size()),14.0f,Size.Y*.65f);
                // Radius is projected from the same world-space disk used by the projectile.
                const float Precision=1-Delivery->GetAssistAimSpreadAlpha();
                const FLinearColor PulseColor=FMath::Lerp(Orange,Green,Precision);
                Ring(AimScreen,Radius-1.5f,FLinearColor(0,0.03f,0.02f,1));
                Ring(AimScreen,Radius+1.5f,FLinearColor(0,0.03f,0.02f,1));
                Ring(AimScreen,Radius,PulseColor);
                for(int32 Sign:{-1,1}) {
                    TArray<FVector2D> Mark={AimScreen+FVector2D(Sign*(Radius-5),0),AimScreen+FVector2D(Sign*(Radius+7),0)};
                    FSlateDrawElement::MakeLines(Out,L+4,G.ToPaintGeometry(),Mark,ESlateDrawEffect::None,PulseColor,true,2);
                }
                const FString Label=TEXT("SURFACE RECEIVER");
                Box(AimScreen+FVector2D(Radius+8,-20),FVector2D(235,82),FLinearColor(.01f,.025f,.025f,.9f));
                Text(AimScreen+FVector2D(Radius+12,-15),TEXT("RECEIVER"),Tiny,Green);
                Text(AimScreen+FVector2D(Radius+12,3),Short(Label,24),Tiny,White);
                Text(AimScreen+FVector2D(Radius+12,20),FString::Printf(TEXT("ACCURACY %d%%"),FMath::RoundToInt(Precision*100)),Tiny,PulseColor);
                Text(AimScreen+FVector2D(Radius+12,38),Delivery->bUseRhythmicAim ? TEXT("SMALL: PRECISE + BONUS") : TEXT("LMB / A FIRE"),Tiny,Green);
            }
        } else Text(Mid+FVector2D(-94,Area+10),TEXT("NO LOCK / FORWARD SHOT"),Tiny,AimColor);
    }
    if (Delivery->bUseSkillScoring && !Delivery->bShowOrderBoard && (Delivery->SkillChainBasePoints>0 || Delivery->SkillFeedbackSeconds>0) && (!Delivery->bRunFinished || Delivery->bResultDismissed)) {
        const float Width=FMath::Min(320.0f,static_cast<float>(Size.X*.38f));
        const FVector2D SkillP(Size.X*.5f-Width*.5f,123);
        Card(SkillP,FVector2D(Width,86),Orange);
        const FString Points=Delivery->SkillChainBasePoints>0 ? FString::Printf(TEXT("%s  x%.1f"),*FText::AsNumber(Delivery->SkillChainBasePoints).ToString(),Delivery->GetSkillMultiplier()) : Delivery->LastSkillBank>0 ? FString::Printf(TEXT("+%s BANKED"),*FText::AsNumber(Delivery->LastSkillBank).ToString()) : TEXT("CHAIN LOST");
        Text(SkillP+FVector2D(12,8),Points,Title,Delivery->SkillChainBasePoints>0 ? Orange : Green);
        Text(SkillP+FVector2D(12,37),Short(Delivery->SkillEventText,32),Tiny,White);
        Text(SkillP+FVector2D(12,56),FString::Printf(TEXT("%d / 10 COMBO"),Delivery->SkillCombo),Tiny,Cyan);
        if (Delivery->SkillChainBasePoints>0) {
            const float Fraction=FMath::Clamp(Delivery->SkillChainTimeLeft/FMath::Max(Delivery->SkillChainTimeout,1.0f),0.0f,1.0f);
            Box(SkillP+FVector2D(12,77),FVector2D(Width-24,3),FLinearColor(.12f,.2f,.25f));
            Box(SkillP+FVector2D(12,77),FVector2D((Width-24)*Fraction,3),Orange);
        }
    }
    if (Delivery->bRunFinished && !Delivery->bResultDismissed && !Delivery->bShowOrderBoard && (!Delivery->bUseStationCampaign || Delivery->bOrbiting || Delivery->bFreeThrowPrototype))
    {
        L+=5;
        const FVector2D PanelSize(FMath::Min(Size.X-64.0,560.0),318.0);
        const FVector2D P((Size.X-PanelSize.X)*0.5,(Size.Y-PanelSize.Y)*0.5);
        Box(P,PanelSize,FLinearColor(0.01f,0.025f,0.06f,0.97f));
        Box(P,FVector2D(PanelSize.X,4),Delivery->bChallengeComplete ? Green : Orange);
        Text(P+FVector2D(24,22),Delivery->bChallengeComplete ? TEXT("CHALLENGE COMPLETE") : TEXT("OUT OF PARCELS"),Large,Delivery->bChallengeComplete ? Green : Orange);
        Text(P+FVector2D(24,66),FString::Printf(TEXT("RANK %s    %d POINTS"),*Delivery->GetResultRank(),Delivery->Score),Large,White);
        Text(P+FVector2D(24,112),FString::Printf(TEXT("DELIVERED %d / %d    PERFECT %d    BONUS HITS %d"),Delivery->Delivered,Delivery->DeliveryGoal,Delivery->PerfectDeliveries,Delivery->WindowHits),Small,Cyan);
        Text(P+FVector2D(24,146),FString::Printf(TEXT("DELIVERY SCORE %d   +   TIME BONUS %d"),Delivery->Score-Delivery->TimeBonus,Delivery->TimeBonus),Small,White);
        const int32 Seconds=FMath::FloorToInt(Delivery->ChallengeElapsed);
        Text(P+FVector2D(24,178),FString::Printf(TEXT("TIME %d:%02d    THROWS %d    BEST %d"),Seconds/60,Seconds%60,Delivery->ThrowsAttempted,Delivery->BestScore),Small,White);
        Text(P+FVector2D(24,226),TEXT("E CLOSE RESULTS  |  R RETRY"),Large,Orange);
        Text(P+FVector2D(24,273),FString::Printf(TEXT("%s CARGO BONUS %d | Green windows add +200"),*Delivery->GetCargoName(),Delivery->CargoBonusScore),Small,Cyan);
    }
    Text(FVector2D(Margin,Size.Y-208),(Delivery->bOrbiting ? FString::Printf(TEXT("PARTS %d | DELIVERY MODE | CANNON LOCKED"),Delivery->UpgradeParts) : FString::Printf(TEXT("PARTS %d | U SHIPYARD | LMB CANNON | PAD: LT AIM + RT FIRE"),Delivery->UpgradeParts)),Tiny,Cyan);
    if (Delivery->bShowOrderBoard && Delivery->bShowShipyard) {
        L+=10;
        Box(FVector2D::ZeroVector,Size,FLinearColor(.005f,.01f,.03f,.7f));
        const float Width=FMath::Min(840.0,Size.X-48);
        const FVector2D Yard((Size.X-Width)*.5,(Size.Y-360)*.5);
        Box(Yard,FVector2D(Width,360),FLinearColor(.01f,.025f,.06f,.98f));
        Text(Yard+FVector2D(22,20),TEXT("MINING STATION - SHIPYARD"),Large,Cyan);
        Text(Yard+FVector2D(22,58),FString::Printf(TEXT("PARTS %d | Orders +8 | Destroy asteroids +1"),Delivery->UpgradeParts),Small,White);
        const TCHAR* UpgradeNames[3]={TEXT("1 ENGINE"),TEXT("2 FUEL TANK"),TEXT("3 MINING CANNON")};
        const FString Effects[3]={FString::Printf(TEXT("ACCEL +%d%% | +20%% / LEVEL"),Delivery->EngineLevel*20),
            FString::Printf(TEXT("CAPACITY %d%% | +50%% / LEVEL"),100+Delivery->FuelLevel*50),
            Delivery->CannonLevel>0 ? FString::Printf(TEXT("%.0f M RANGE | %.1f SHOTS/S"),Delivery->GetMiningCannonRangeM(),1.0f/(.30f-.05f*Delivery->CannonLevel)) : TEXT("UNLOCK ASTEROID MINING")};
        for (int32 I=0;I<3;++I) {
            const FVector2D Row=Yard+FVector2D(22,100+I*70);
            const int32 Level=Delivery->GetShipUpgradeLevel(I),Cost=Delivery->GetShipUpgradeCost(I);
            Text(Row,FString::Printf(TEXT("%s  LV %d / 3"),UpgradeNames[I],Level),Small,Cyan);
            Text(Row+FVector2D(0,25),Effects[I],Tiny,White);
            Text(Row+FVector2D(Width-220,12),Level>=3 ? TEXT("MAX LEVEL") : FString::Printf(TEXT("%d PARTS"),Cost),Small,Level>=3 || Delivery->UpgradeParts>=Cost ? Green : Orange);
        }
        Text(Yard+FVector2D(22,294),Short(Delivery->Message,static_cast<int32>(Width/8.5f)),Tiny,Orange);
        Text(Yard+FVector2D(22,320),TEXT("1 / 2 / 3 BUY | U / E / TAB CLOSE | Changes saved"),Tiny,Cyan);
        return L+2;
    }
    if (Delivery->bShowOrderBoard)
    {
        L+=10;
        Box(FVector2D::ZeroVector,Size,FLinearColor(0.005f,0.01f,0.03f,0.6f));
        const double PanelWidth=FMath::Min(Size.X-48.0,940.0);
        const bool Narrow=PanelWidth<650;
        const double PanelHeight=(Narrow ? 490 : 310)+(Delivery->bUseStationCampaign ? 100 : 0);
        const FVector2D P((Size.X-PanelWidth)*0.5,(Size.Y-PanelHeight)*0.5);
        Box(P,FVector2D(PanelWidth,PanelHeight),FLinearColor(0.01f,0.025f,0.06f,0.98f));
        Text(P+FVector2D(22,20),(Delivery->bUseStationCampaign ? TEXT("MINING STATION - DISPATCH | U SHIPYARD") : TEXT("CHOOSE YOUR DELIVERY")),Large,Cyan);
        Text(P+FVector2D(22,62),(Delivery->bUseStationCampaign ? FString::Printf(TEXT("ROUTE: %s | LEFT / RIGHT select unlocked planets"),*Delivery->Destinations[Delivery->BoardDestinationIndex].Name) : TEXT("3 cargo to deliver | 6 attempts | Same planet, different priorities")),Small,White);
        if (Delivery->bUseStationCampaign) {
            for (int32 I=0;I<Delivery->Destinations.Num();++I) {
                const bool Open=Delivery->IsDestinationUnlocked(I);
                Text(P+FVector2D(22,90+I*23),FString::Printf(TEXT("%s %s   [%s] %d/9"),I==Delivery->BoardDestinationIndex ? TEXT(">") : TEXT(" "),*Delivery->Destinations[I].Name,Delivery->IsPlanetBuiltOut(I) ? TEXT("BUILT OUT") : Open ? TEXT("DELIVERIES AVAILABLE") : TEXT("LOCKED - STARDUST BARRIER"),Delivery->GetPlanetBuildingStages(I)),Small,Open ? Green : Orange);
            }
        }
        const TCHAR* Names[3]={TEXT("1  FOOD"),TEXT("2  FUEL"),TEXT("3  MISSILE")};
        const TCHAR* Destinations[3]={TEXT("DEST: COLONY KITCHEN"),TEXT("DEST: REFUEL DEPOT"),TEXT("DEST: DEFENSE BASE")};
        const TCHAR* Rules[3]={TEXT("135s freshness from acceptance"),TEXT("Asteroid hits damage containers"),TEXT("Hit within 5 deg; perfect 2 deg")};
        const TCHAR* Rewards[3]={TEXT("Fast delivery: up to +100 / hit"),TEXT("Complete order: +40 SHIP FUEL"),TEXT("Precision cargo: +100 / hit")};
        const FLinearColor Colors[3]={Cyan,Green,Orange};
        const double CardWidth=Narrow ? PanelWidth-44 : (PanelWidth-64)/3;
        for (int32 I=0;I<3;++I)
        {
            const FVector2D C=P+FVector2D(22+(Narrow ? 0 : I*(CardWidth+10)),100+(Delivery->bUseStationCampaign ? 100 : 0)+(Narrow ? I*114 : 0));
            Box(C,FVector2D(CardWidth,Narrow ? 104 : 158),FLinearColor(0.025f,0.055f,0.095f));
            Box(C,FVector2D(3,Narrow ? 104 : 158),Colors[I]);
            Text(C+FVector2D(12,10),Names[I],Large,Colors[I]);
            Text(C+FVector2D(12,44),Delivery->bUseStationCampaign && Delivery->IsCargoDistrictFull(Delivery->BoardDestinationIndex,static_cast<EDeliveryCargoType>(I+1)) ? TEXT("DISTRICT FULL / NO ORDERS") : Destinations[I],Small,White);
            Text(C+FVector2D(12,66),Rules[I],Small,White);
            Text(C+FVector2D(12,88),Rewards[I],Small,Colors[I]);
        }
        Text(P+FVector2D(22,PanelHeight-30),(Delivery->bUseStationCampaign ? TEXT("1 / 2 / 3 ACCEPT CARGO | Complete order to unlock next planet | TAB CLOSE") : TEXT("PRESS 1 / 2 / 3 TO ACCEPT | Fly near the planet for automatic delivery")),Small,Cyan);
    }
    return L+2;
}













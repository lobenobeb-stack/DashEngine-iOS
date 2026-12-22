#include "DashTouchViewport.h"
#include "DashDeckCore.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SLeafWidget.h"

#if PLATFORM_IOS
extern void DashDeckImpact();
#endif

namespace DashDeck
{
static const TCHAR* Section=TEXT("DashLauncher.Profile1");
static const TCHAR* Names[Count]={TEXT("Frames"),TEXT("Quality"),TEXT("StickMode"),
    TEXT("PadSize"),TEXT("Opacity"),TEXT("LookSpeed"),TEXT("Haptic"),TEXT("Touch")};
static void Read(State& D)
{
    D.resetLayout(); D.dirty=false;
    if (!GConfig) return;
    for(int i=0;i<Count;++i){
        int32 v;
        if(GConfig->GetInt(Section,Names[i],v,GGameUserSettingsIni) && v>=0 && v<State::choices(i)) D.cfg[i]=v;
    }
    for(int i=0;i<PartCount;++i){
        float x=0,y=0;
        if(GConfig->GetFloat(Section,*FString::Printf(TEXT("X%d"),i),x,GGameUserSettingsIni)
           && GConfig->GetFloat(Section,*FString::Printf(TEXT("Y%d"),i),y,GGameUserSettingsIni)
           && x>.02f && x<.98f && y>.02f && y<.98f) D.pos[i]={x,y};
    }
}
static void Write(State& D)
{
    if(!D.dirty || !GConfig)return;
    for(int i=0;i<Count;++i) GConfig->SetInt(Section,Names[i],D.cfg[i],GGameUserSettingsIni);
    for(int i=0;i<PartCount;++i){
        GConfig->SetFloat(Section,*FString::Printf(TEXT("X%d"),i),D.pos[i].x,GGameUserSettingsIni);
        GConfig->SetFloat(Section,*FString::Printf(TEXT("Y%d"),i),D.pos[i].y,GGameUserSettingsIni);
    }
    GConfig->Flush(false,GGameUserSettingsIni); D.dirty=false;
}
static void Apply(const State& D)
{
    auto SetValue=[](const TCHAR* N,int32 Value)
    {
        if(IConsoleVariable* C=IConsoleManager::Get().FindConsoleVariable(N)) C->Set(Value,ECVF_SetByCode);
    };
    const int q=D.cfg[Quality];
    SetValue(TEXT("t.MaxFPS"),D.cfg[Frames]?60:30);
    SetValue(TEXT("r.ShadowQuality"),q==0?0:q==1?2:4);
    SetValue(TEXT("r.BloomQuality"),q==0?0:q==1?2:4);
    SetValue(TEXT("r.MaxAnisotropy"),q==0?2:q==1?4:8);
}
static FKey Binding(int Part)
{
    // Keep the two dedicated keyboard bindings for sidestep. The stock left
    // gamepad shoulder also triggers ThirdAction. LeftAlt is discrete Drift.
    static const FKey Keys[Stick]={EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Left,
        EKeys::Gamepad_FaceButton_Right,EKeys::Gamepad_FaceButton_Top,EKeys::Q,EKeys::E,
        EKeys::LeftAlt,EKeys::Gamepad_Special_Right};
    return Keys[Part];
}

struct Surface
{
    const FGeometry& Geo;
    FSlateWindowElementList& Out;
    int32 Layer;
    float S;
    const FSlateBrush& ArtBrush;
    const FSlateBrush* WhiteBrush;
    FLinearColor color(Ink c,float a)const{
        FLinearColor v=FLinearColor::FromSRGBColor(FColor(uint8(c>>16),uint8(c>>8),uint8(c),255));
        v.A=a;return v;
    }
    void rect(Box b,Ink c,float a){
        FSlateDrawElement::MakeBox(Out,Layer,Geo.ToPaintGeometry(FVector2D(b.x,b.y)*S,
            FVector2D(b.w,b.h)*S),WhiteBrush,ESlateDrawEffect::None,color(c,a));
    }
    void art(){
        if(!ArtBrush.GetResourceObject())return;
        FVector2D frame=Geo.GetLocalSize(), raw=ArtBrush.ImageSize;
        float scale=FMath::Max(frame.X/raw.X,frame.Y/raw.Y);
        FVector2D sz=raw*scale;
        FSlateDrawElement::MakeBox(Out,++Layer,Geo.ToPaintGeometry((frame-sz)*.5f,sz),
            &ArtBrush,ESlateDrawEffect::None,FLinearColor::White);
        ++Layer;
    }
    void line(float x,float y,float x2,float y2,float weight,Ink c,float a){
        TArray<FVector2D> pts;pts.Reserve(2);pts.Add(FVector2D(x,y)*S);pts.Add(FVector2D(x2,y2)*S);
        FSlateDrawElement::MakeLines(Out,Layer,Geo.ToPaintGeometry(),pts,ESlateDrawEffect::None,color(c,a),true,S*weight);
    }
    void ring(float x,float y,float r,float weight,Ink c,float a){
        TArray<FVector2D> pts;pts.Reserve(49);
        for(int i=0;i<=48;i++){
            float sn,cs;FMath::SinCos(&sn,&cs,(2.f*PI*i)/48.f);
            pts.Add(FVector2D(x+cs*r,y+sn*r)*S);
        }
        FSlateDrawElement::MakeLines(Out,Layer,Geo.ToPaintGeometry(),pts,ESlateDrawEffect::None,color(c,a),true,weight*S);
    }
    void disc(float x,float y,float r,Ink c,float a){ring(x,y,r*.495f,r*1.01f,c,a);}
    void text(float x,float y,float size,const char* raw,Ink c,float a,bool mid){
        FString str(UTF8_TO_TCHAR(raw));
        FSlateFontInfo font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(7,FMath::RoundToInt(size*S*.75f)));
        FVector2D dims=FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(str,font);
        FVector2D xy(x*S-(mid?dims.X*.5f:0),y*S-dims.Y*.5f);
        FSlateDrawElement::MakeText(Out,++Layer,Geo.ToPaintGeometry(xy,dims),str,font,ESlateDrawEffect::None,color(c,a));
        ++Layer;
    }
};
}

class SDashDeck final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDashDeck) {}
    SLATE_END_ARGS()
    DashDeck::State Model;
    TWeakObjectPtr<APlayerController> Player;
    FSlateBrush ArtBrush;
    bool Sent[DashDeck::Stick]={};
    bool bSentMove=false,bSentLook=false;

    void Construct(const FArguments& Args){
        SetClipping(EWidgetClipping::ClipToBounds);
        DashDeck::Read(Model);
    }
    void Install(APlayerController* PC,UTexture2D* Texture,bool Level,bool First){
        Player=PC;
        Model.inLevel=Level;
        Model.go(First?DashDeck::Home:Level?DashDeck::Live:DashDeck::Original);
        if(Texture){
            ArtBrush.DrawAs=ESlateBrushDrawType::Image;
            ArtBrush.SetResourceObject(Texture);
            ArtBrush.ImageSize=FVector2D(Texture->GetSizeX(),Texture->GetSizeY());
        }
        if(Level)DashDeck::Apply(Model);
    }
    void FlushButtons(){
        APlayerController* PC=Player.Get();
        for(int i=0;i<DashDeck::Stick;i++){
            bool bDown=Model.page==DashDeck::Live&&Model.active(i)>=0;
            if(bDown==Sent[i])continue;
            Sent[i]=bDown;
            FKey Key=DashDeck::Binding(i);
            if(PC)PC->InputKey(Key,bDown?IE_Pressed:IE_Released,bDown?1.f:0.f,Key.IsGamepadKey());
        }
        if(Model.pulse){
            Model.pulse=false;
#if PLATFORM_IOS
            DashDeckImpact();
#endif
        }
    }
    void Axes(float dt){
        APlayerController* PC=Player.Get();if(!PC)return;
        bool bMoving=Model.active(DashDeck::Stick)>=0;
        bool bLooking=Model.look.x!=0||Model.look.y!=0;
        if(bMoving||bSentMove){
            PC->InputAxis(EKeys::Gamepad_LeftX,Model.move.x,dt,1,true);
            PC->InputAxis(EKeys::Gamepad_LeftY,Model.move.y,dt,1,true);
        }
        if(bLooking||bSentLook){
            const float mul=1.f/FMath::Max(.01f,dt*460.f);
            PC->InputAxis(EKeys::Gamepad_RightX,FMath::Clamp(Model.look.x*mul,-1.f,1.f),dt,1,true);
            PC->InputAxis(EKeys::Gamepad_RightY,FMath::Clamp(Model.look.y*mul,-1.f,1.f),dt,1,true);
        }
        Model.look={}; bSentMove=bMoving;bSentLook=bLooking;
    }
    void ClearInput(){
        Model.cancel();FlushButtons();Axes(.016f);DashDeck::Write(Model);
    }
    static float Unit(const FGeometry& g){
        FVector2D sz=g.GetLocalSize();return FMath::Max(.01f,FMath::Min(sz.X/800.f,sz.Y/414.f));
    }
    virtual void Tick(const FGeometry& g,const double now,const float dt) override{
        SLeafWidget::Tick(g,now,dt);
        const float scale=Unit(g);
        FVector2D sz=g.GetLocalSize()/scale;
        if(sz.X>1 && sz.Y>1 && (!FMath::IsNearlyEqual(sz.X,Model.w,.2f)||!FMath::IsNearlyEqual(sz.Y,Model.h,.2f))){
            ClearInput();Model.resize(sz.X,sz.Y);
        }
    }
    virtual FVector2D ComputeDesiredSize(float)const override{return FVector2D(800,414);}
    virtual int32 OnPaint(const FPaintArgs& Args,const FGeometry& Geo,const FSlateRect& Clip,
        FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool bEnabled)const override{
        DashDeck::Surface p{Geo,Out,Layer,Unit(Geo),ArtBrush,FCoreStyle::Get().GetBrush("WhiteBrush")};
        Model.paint(p);return p.Layer;
    }
    FReply Pointer(const FGeometry& g,const FPointerEvent& e,int Phase){
        FVector2D xy=g.AbsoluteToLocal(e.GetScreenSpacePosition())/Unit(g);
        DashDeck::Point at{xy.X,xy.Y};
        const int id=e.IsTouchEvent()?int(e.GetPointerIndex()):100;
        if(Phase==0){
            if(!Model.down(id,at))return FReply::Unhandled();
            FlushButtons();
            return FReply::Handled().CaptureMouse(SharedThis(this));
        }
        if(Model.find(id)<0&&Model.uiId!=id){
            if(Phase==2&&HasMouseCapture())return FReply::Handled().ReleaseMouseCapture();
            return FReply::Unhandled();
        }
        if(Phase==1){Model.motion(id,at);return FReply::Handled();}
        Model.up(id,at);FlushButtons();DashDeck::Write(Model);
        return FReply::Handled().ReleaseMouseCapture();
    }
    virtual FReply OnTouchStarted(const FGeometry& g,const FPointerEvent& e)override{return Pointer(g,e,0);}
    virtual FReply OnTouchMoved(const FGeometry& g,const FPointerEvent& e)override{return Pointer(g,e,1);}
    virtual FReply OnTouchEnded(const FGeometry& g,const FPointerEvent& e)override{return Pointer(g,e,2);}
    virtual FReply OnMouseButtonDown(const FGeometry& g,const FPointerEvent& e)override{
        return e.GetEffectingButton()==EKeys::LeftMouseButton?Pointer(g,e,0):FReply::Unhandled();
    }
    virtual FReply OnMouseMove(const FGeometry& g,const FPointerEvent& e)override{return Pointer(g,e,1);}
    virtual FReply OnMouseButtonUp(const FGeometry& g,const FPointerEvent& e)override{return Pointer(g,e,2);}
    virtual void OnMouseCaptureLost(const FCaptureLostEvent& ev)override{
        SLeafWidget::OnMouseCaptureLost(ev);
        if(Model.find(100)>=0||Model.uiId==100)ClearInput();
    }
    virtual bool SupportsKeyboardFocus() const override{return true;}
    virtual FReply OnKeyDown(const FGeometry&,const FKeyEvent& e)override{
        using namespace DashDeck;
        const FKey key=e.GetKey();
        if(Model.page==Live||Model.page==Original)return FReply::Unhandled();
        if(key==EKeys::Up||key==EKeys::Left||key==EKeys::Gamepad_DPad_Up||key==EKeys::Gamepad_DPad_Left)
            Model.navigate(-1);
        else if(key==EKeys::Down||key==EKeys::Right||key==EKeys::Gamepad_DPad_Down||key==EKeys::Gamepad_DPad_Right)
            Model.navigate(1);
        else if(key==EKeys::Escape||key==EKeys::Gamepad_FaceButton_Right)Model.go(Home);
        else if(!e.IsRepeat()&&(key==EKeys::Enter||key==EKeys::Gamepad_FaceButton_Bottom))
            Model.choose(Model.nav>=0?Model.nav:Model.page==Arrange?1:0);
        FlushButtons();Write(Model);return FReply::Handled();
    }
};

void UDashTouchViewport::OnAppInactive()
{
    if(Deck.IsValid())Deck->ClearInput();
}

void UDashTouchViewport::DetachDeck()
{
    if(Deck.IsValid()){
        Deck->ClearInput();
        RemoveViewportWidgetContent(Deck.ToSharedRef());
        Deck.Reset();
    }
    if(APlayerController* PC=DeckOwner.Get())PC->bShowMouseCursor=bPriorCursor;
    if(bPausedHere && DeckWorld.IsValid() && DeckWorld.Get()==GetWorld())
        UGameplayStatics::SetGamePaused(DeckWorld.Get(),false);
    bPausedHere=false; DeckOwner.Reset(); DeckWorld.Reset();
}

void UDashTouchViewport::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
#if !PLATFORM_IOS
    static const bool bPreview=FParse::Param(FCommandLine::Get(),TEXT("DashLauncher"));
    if(!bPreview)return;
#endif
    UWorld* WorldNow=GetWorld();
    APlayerController* PC=WorldNow&&WorldNow->IsGameWorld()?WorldNow->GetFirstPlayerController():nullptr;
    const FString Map=PC?WorldNow->GetMapName():FString();
    const bool bLevel=Map.EndsWith(TEXT("NewTestMap"));
    const bool bMain=Map.EndsWith(TEXT("MainMenu"));
    const bool bReady=PC&&PC->IsLocalController()&&(bLevel||bMain);
    if(Deck.IsValid()&&(!bReady||PC!=DeckOwner.Get()||WorldNow!=DeckWorld.Get()||bLevel!=bStartedInMap))DetachDeck();
    if(!bReady)return;
    if(!Deck.IsValid()){
        if(!bTriedArt){
            bTriedArt=true;
            const FString Path=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("DashLaunchArt/Backdrop.png"));
            LauncherArt=FImageUtils::ImportFileAsTexture2D(Path);
            if(!LauncherArt) UE_LOG(LogTemp,Warning,TEXT("Dash launcher artwork unavailable at %s"),*Path);
        }
        if(!DeactivateHandle.IsValid()){
            DeactivateHandle=FCoreDelegates::ApplicationWillDeactivateDelegate.AddUObject(
                    this,&UDashTouchViewport::OnAppInactive);
        }
        DeckOwner=PC;DeckWorld=WorldNow;bPriorCursor=PC->bShowMouseCursor;bStartedInMap=bLevel;
        SAssignNew(Deck,SDashDeck);
        Deck->Install(PC,LauncherArt,bLevel,!bVisited);
        AddViewportWidgetContent(Deck.ToSharedRef(),1000);
        if(!bVisited)Deck->Model.pending=DashDeck::ShowHome;
        bVisited=true;
    }

    DashDeck::State& D=Deck->Model;
    const DashDeck::Event Next=D.pending;
    D.pending=DashDeck::Nothing;
    if(Next==DashDeck::ShowHome){
        Deck->ClearInput();
        if(bLevel&&!UGameplayStatics::IsGamePaused(WorldNow))bPausedHere=UGameplayStatics::SetGamePaused(WorldNow,true);
        PC->bShowMouseCursor=true;
        FSlateApplication::Get().SetKeyboardFocus(Deck, EFocusCause::SetDirectly);
    }else if(Next!=DashDeck::Nothing){
        Deck->ClearInput();DashDeck::Apply(D);
        if(bPausedHere){UGameplayStatics::SetGamePaused(WorldNow,false);bPausedHere=false;}
        PC->bShowMouseCursor=bPriorCursor;
        if(Next==DashDeck::GoMenu&&bMain){
            D.go(DashDeck::Original);
            Deck->SetVisibility(EVisibility::Collapsed);
            FSlateApplication::Get().SetAllUserFocusToGameViewport();
            return;
        }
        if(Next==DashDeck::StartMap||Next==DashDeck::GoMenu){
            const FName Target(Next==DashDeck::StartMap
                ?TEXT("/Game/DashEngine/Levels/NewTestMap/NewTestMap")
                :TEXT("/Game/DashEngine/UI/Menus/MainMenu/MainMenu"));
            D.go(DashDeck::Original);
            Deck->SetVisibility(EVisibility::Collapsed);
            UGameplayStatics::OpenLevel(WorldNow,Target);
            return;
        }
        FSlateApplication::Get().SetAllUserFocusToGameViewport();
    }
    if(D.page==DashDeck::Original){
        Deck->SetVisibility(EVisibility::Collapsed);
        return;
    }
    if(bLevel)PC->SetVirtualJoystickVisibility(false);
    if(D.page==DashDeck::Live){
        if(!bLevel||!PC->GetPawn()||UGameplayStatics::IsGamePaused(WorldNow)){
            if(Deck->GetVisibility()!=EVisibility::Collapsed)Deck->ClearInput();
            Deck->SetVisibility(EVisibility::Collapsed);
            return;
        }
#if !PLATFORM_IOS
        PC->bShowMouseCursor=true;
#endif
        Deck->Axes(DeltaSeconds);
    }
    Deck->SetVisibility(EVisibility::Visible);
}

void UDashTouchViewport::BeginDestroy()
{
    FCoreDelegates::ApplicationWillDeactivateDelegate.Remove(DeactivateHandle);
    Deck.Reset();DeckOwner.Reset();DeckWorld.Reset();
    Super::BeginDestroy();
}

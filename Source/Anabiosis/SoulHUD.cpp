#include "SoulHUD.h"
#include "SoulQuests.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/TextRenderComponent.h"
#include "Fonts/FontMeasure.h"
#include "SoulLoadingScreen.h"
#include "MoviePlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "PortalSky.h"
#include "PortalEscape.h"
#include "Engine/Texture2D.h"
#include "Components/Button.h"
#include "Framework/Application/IInputProcessor.h"
#include "Widgets/SWindow.h"
#include "TimerManager.h"
#include "ElementalWeapons/ElementalFirstPersonCharacter.h"
#include "ElementalWeapons/ElementalWeaponComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Components/CanvasPanel.h"
#include "Blueprint/WidgetTree.h"

#if WITH_EDITOR
static bool GPortalSmokeEndingReached = false;
#endif

// The game viewport can consume clicks before the painted controls receive them.
class FSoulMenuPointer final : public IInputProcessor
{
public:
    explicit FSoulMenuPointer(USoulHUD* InMenu):Menu(InMenu){}
    virtual void Tick(float,FSlateApplication&,TSharedRef<ICursor>) override {}
    virtual bool HandleMouseButtonDownEvent(FSlateApplication& App,const FPointerEvent& Event) override
    {
        auto* UI=Menu.Get();
        if(!UI || !UI->IsInViewport() || !UI->IsVisible() || Event.GetEffectingButton()!=EKeys::LeftMouseButton)return false;
        const auto& Geometry=UI->GetCachedGeometry();
        if(!Geometry.IsUnderLocation(Event.GetScreenSpacePosition()))return false;
        auto Window=App.FindWidgetWindow(UI->TakeWidget());
        if(!Window || Window!=App.GetActiveTopLevelWindow())return false;
        return UI->NativeOnMouseButtonDown(Geometry,Event).IsEventHandled();
    }
private:
    TWeakObjectPtr<USoulHUD> Menu;
};

void USoulHUD::ShowTitle(APlayerController* PC)
{
    if(!PC || !PC->IsLocalController())return;
    // Let the level Blueprint finish constructing its original play/exit handlers.
    PC->GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(PC,[PC](){
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PC,Widgets,UUserWidget::StaticClass(),true);
        for(auto* Original:Widgets){
            if(Original->GetClass()->GetName()!=TEXT("Main_menu_C"))continue;
            auto* Play=Cast<UButton>(Original->GetWidgetFromName(TEXT("Button_Play")));
            auto* Exit=Cast<UButton>(Original->GetWidgetFromName(TEXT("Button_Exit")));
            if(!Play || !Exit)return;
            auto* UI=CreateWidget<USoulHUD>(PC,StaticClass());
            UI->WidgetTree->RootWidget=UI->WidgetTree->ConstructWidget<UCanvasPanel>();
            UI->PlayButton=Play;
            UI->ExitButton=Exit;
            UI->Backdrop.SetResourceObject(MakePortalSky());
            UI->Title=true;
            UI->Open=true;
            UI->SetIsFocusable(true);
            Original->SetVisibility(ESlateVisibility::Collapsed);
            if(auto* H=PC->GetHUD())H->bShowHUD=false;
            UI->AddToViewport(50);
            UI->SetVisibility(ESlateVisibility::Visible);
            PC->bShowMouseCursor=true;
            PC->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(UI->TakeWidget()).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
            UI->SetKeyboardFocus();
            UI->MenuPointer=MakeShared<FSoulMenuPointer>(UI);
            FSlateApplication::Get().RegisterInputPreProcessor(UI->MenuPointer);
            return;
        }
    }));
}

void USoulHUD::TitleAction(int32 Index)
{
    if(Leaving)return;
    if(Index==1 && !ConfirmExit){ConfirmExit=true;Selected=0;return;}
    if(ConfirmExit && Index==0){ConfirmExit=false;Selected=0;return;}
    Leaving=true;
    if(Index==1){
        ExitButton->OnClicked.Broadcast();
        return;
    }
    LoadStart=FPlatformTime::Seconds();
    GetOwningPlayer()->bShowMouseCursor=false;
}
void USoulHUD::Attach(APlayerController* PC)
{
    if(!PC || !PC->IsLocalController() || PC->GetWorld()->GetMapName().EndsWith(TEXT("L_Main_menu"))) return;
    TArray<UUserWidget*> Found;
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PC,Found,StaticClass(),true);
    for(auto* Widget:Found)
        if(Widget->GetOwningPlayer()==PC && Widget->GetWorld()==PC->GetWorld())return;
    auto* UI=CreateWidget<USoulHUD>(PC,StaticClass());
    UI->WidgetTree->RootWidget=UI->WidgetTree->ConstructWidget<UCanvasPanel>();
    UI->SetIsFocusable(true);
    UI->SetVisibility(ESlateVisibility::HitTestInvisible);
    UI->AddToViewport(30);
}
#include "InputKeyEventArgs.h"
#include "UObject/StructOnScope.h"
namespace
{
float UiScale(FVector2D Size) { return FMath::Min(Size.X/1280.,Size.Y/720.); }
const TCHAR* Names[]={TEXT("ОГНЕМЁТ"),TEXT("ВОДОМЁТ")};
constexpr float ShopRowY = 116, ShopRowSpacing = 121, ShopBuyX = 526, ShopBuyWidth = 184, ShopBuyHeight = 43;
constexpr float ShopTabX = 36, ShopTabY = 70, ShopTabWidth = 156, ShopTabHeight = 33, ShopTabSpacing = 167;
}
int32 USoulHUD::NativePaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 L,const FWidgetStyle&,bool) const
{
    if(LoadStart>0)return SSoulLoadingScreen::Draw(G,Out,L,LoadStart);
    if(!Title && !Player.IsValid()) return L;
    const float S=UiScale(G.GetLocalSize());
    if(S<=0) return L;
    FVector2D Size=G.GetLocalSize()/S;
    float W=Size.X,H=Size.Y,X=W/2,Y=H/2;
    auto Color=[](uint32 RGB){return FLinearColor::FromSRGBColor(FColor(RGB>>16,RGB>>8,RGB));};
    const auto Coal=Color(0x100b14), Ink=Color(0x211523), Wine=Color(0x472134), Bronze=Color(0x966446),
        Gold=Color(0xe2ac63), Ivory=Color(0xffebcc), Ash=Color(0xc7aca4), Ember=Color(0xff9056), Ice=Color(0xabbfff);
    auto Box=[&](float x,float y,float w,float h,FLinearColor col){
        if(w<=0 || h<=0)return;
        const FVector2f P(FMath::RoundToFloat(x*S),FMath::RoundToFloat(y*S));
        const FVector2f End(FMath::RoundToFloat((x+w)*S),FMath::RoundToFloat((y+h)*S));
        FSlateDrawElement::MakeBox(Out,L,G.ToPaintGeometry(End-P,FSlateLayoutTransform(P)),FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,col);
    };
    auto Text=[&](float x,float y,const FString& v,int n,FLinearColor col){
        const auto Font=FCoreStyle::GetDefaultFontStyle("Bold",n);
        for(int i=1;i>=0;--i)
            FSlateDrawElement::MakeText(Out,++L,G.ToPaintGeometry(FVector2f(1000,60),FSlateLayoutTransform(S,FVector2f(x*S,(y+2*i)*S))),v,Font,ESlateDrawEffect::None,i?Coal:col);
        ++L;
    };
    if(bEnding){
        ++L;
        Box(0,0,W,H,FLinearColor(0,0,0,FMath::Clamp(EndingTime/1.2f,0.f,1.f)));
        if(bDefeated){
            if(EndingTime>=.6f){
                Text(X-80,Y-44,TEXT("Поражение"),29,Ember);
                Text(X-205,Y+8,TEXT("Жизни закончились. Начинаем заново"),19,Ivory);
            }
            return L;
        }
        if(EndingTime>=1.2f){
            Text(X-215,Y-92,TEXT("Кольцо сомкнулось. За порогом впервые стало тихо."),17,Ivory);
            Text(X-70,Y-50,TEXT("Ты выбрался."),23,Gold);
            Box(X-135,Y+28,270,54,Wine);
            Text(X-95,Y+43,TEXT("В главное меню"),19,Ivory);
        }
        return L;
    }
    // Three steps cut into each corner, aligned to whole screen pixels.
    auto Cut=[&](float x,float y,float w,float h,float r,FLinearColor col){
        Box(x+r*2,y,w-4*r,r,col);
        Box(x+r,y+r,w-2*r,r,col);
        Box(x,y+2*r,w,h-4*r,col);
        Box(x+r,y+h-2*r,w-2*r,r,col);
        Box(x+r*2,y+h-r,w-4*r,r,col);
    };
    auto Frame=[&](float x,float y,float w,float h,FLinearColor face,FLinearColor edge){
        Cut(x,y+3,w,h,5,Coal);
        Cut(x,y,w,h,5,Coal);
        Cut(x+2,y+2,w-4,h-4,4,edge);
        Cut(x+4,y+4,w-8,h-8,3,face);
        Box(x+11,y+4,w-22,2,FLinearColor(1,.67,.4,.13));
        Box(x+11,y+h-6,w-22,2,FLinearColor(0,0,0,.38));
    };
    auto Gem=[&](float x,float y,float r,FLinearColor col){
        Box(x-r,y-r/2,r*2,r,col);Box(x-r/2,y-r,r,2*r,col);
        Box(x-r/2,y-r/2,r/2,r/2,Ivory);
    };
    // Original 13 pixel emblems. Runs of matching texels share one draw element.
    enum ESeal { Skull, Fire, Water, Coin };
    auto Seal=[&](ESeal Kind,float x,float y,float p){
        static const char* const Art[][13]={
          {"....22222....","..223333322..",".23333333332.",".23333333332.",".23333333332.",".21...3...12.",".21...3...12.",".22113.31122.","..222...222..","...1222221...","...2323232...","...1212121...","....11111...."},
          {"......2......","......22.....",".....232.....","....22322.1..","..1.23332.2..","..2223332221.",".12233333221.",".12233433221.",".12334443221.",".12344444321.","..123444321..","...1223221...",".....111....."},
          {"......3......",".....232.....",".....232.....","....23332....","...2433322...","..244333322..","..243333322..",".24433333221.",".24333333221.",".23333332221.","..233332221..","...2222221...",".....111....."},
          {"....22222....","..233333332..",".23442222232.",".24221111232.","23221.3.11231","2321.333.1231","2321.343.1231","2321.333.1231","23211.3.11231",".23221111231.",".12233333221.","..112222211..","....11111...."}};
        const FLinearColor Palette[]={Coal,Kind==Water?Color(0x403e78):Kind==Fire?Color(0x8f2730):Bronze,
            Kind==Skull?Ash:Kind==Water?Color(0x697dce):Kind==Fire?Color(0xea4931):Gold,
            Kind==Skull?Ivory:Kind==Water?Ice:Kind==Fire?Color(0xffad42):Color(0xffdb72),Ivory};
        for(int row=0;row<13;row++){
            auto* Line=Art[Kind][row];
            for(int a=0,b;a<13;a=b){
                for(b=a+1;b<13 && Line[a]==Line[b];++b){}
                if(Line[a]!='.') Box(x+a*p,y+row*p,(b-a)*p,p,Palette[Line[a]-'0']);
            }
        }
    };
    auto Medallion=[&](float x,float y,ESeal Kind){
        Frame(x,y,62,62,Coal,Gold);
        Seal(Kind,x+11,y+11,3);
    };
    if(Title){
        const float Zoom=FMath::Max(W/480.f,H/240.f);
        const FVector2f Dim(480*Zoom*S,240*Zoom*S);
        FSlateDrawElement::MakeBox(Out,++L,G.ToPaintGeometry(Dim,FSlateLayoutTransform((FVector2f(G.GetLocalSize())-Dim)*.5f)),&Backdrop);
        ++L;
        // Seven hand-lettered Cyrillic glyphs, with a dark keyline and copper bevel.
        static const uint8 Glyphs[7][7]={
            {14,17,17,31,17,17,17},{17,17,17,31,17,17,17},{14,17,17,31,17,17,17},
            {31,16,16,30,17,17,30},{17,17,19,21,25,17,17},{14,17,17,17,17,17,14},{30,1,1,14,1,1,30}
        };
        const float Top=Y-219;
        for(int pass=0;pass<3;pass++)for(int g=0;g<7;g++)for(int r=0;r<7;r++){
            for(int a=0;a<5;){
                if(!(Glyphs[g][r]&(16>>a))){++a;continue;}
                int start=a++;
                while(a<5 && (Glyphs[g][r]&(16>>a)))++a;
                float x=X-307.5f+(6*g+start)*15,y=Top+r*15,w=(a-start)*15;
                if(pass==0)Box(x-5,y-5,w+10,34,Coal);
                if(pass==1)Box(x,y+7,w,15,Color(0x87313b));
                if(pass==2){
                    Box(x,y,w,15,r<3?Ivory:r==3?Color(0xffcf8a):Gold);
                    Box(x,y,w,2,r<3?Color(0xfff7dd):Color(0xffcc85));
                }
            }
        }
        Seal(Skull,X-26,Top-72,4);
        for(int side:{-1,1}){
            Box(X+(side<0?-166:36),Top-47,130,3,Gold);
            for(int j=0;j<3;j++)Box(X+(side<0?-104+j*16:36),Top-40+j*5,68-16*j,2,Bronze);
            Gem(X+side*169,Top-46,6,Gold);
        }
        const float T=Y-20;
        Frame(X-222,T-12,444,243,Wine,Bronze);
        Frame(X-214,T-5,428,229,Ink,Gold);
        Frame(X-151,T-25,302,50,Wine,Gold);
        Text(X-87,T-14,ConfirmExit?TEXT("ВЫЙТИ ИЗ ИГРЫ?"):TEXT("ГЛАВНОЕ МЕНЮ"),15,Ivory);
        for(int i=0;i<2;i++){
            float y=T+47+i*80;
            bool Focus=Selected==i;
            Frame(X-178,y,356,62,Focus?Color(0x97383c):Wine,Focus?Gold:Bronze);
            if(Focus){Gem(X-148,y+31,7,Gold);Gem(X+148,y+31,7,Gold);}
            const TCHAR* Label=i?(ConfirmExit?TEXT("ВЫЙТИ"):TEXT("ВЫХОД")):(ConfirmExit?TEXT("НАЗАД"):TEXT("ИГРАТЬ"));
            Text(X-(i?47:51),y+14,Label,19,Focus?Ivory:Ash);
        }
        Frame(X-204,Y+252,408,44,Ink,Bronze);
        Text(X-173,Y+263,TEXT("W / S    Выбор       ЛКМ / Enter    Выбрать"),13,Ivory);
        return L;
    }
    const auto* Quests=GetWorld()->GetSubsystem<USoulQuests>();
    FString Progress; if(Goals[0]>0) Progress=FString::Printf(TEXT("Ангелы  %d / %d"),Kills[0],Goals[0]); if(Goals[1]>0){if(!Progress.IsEmpty()) Progress+=TEXT("      "); Progress+=FString::Printf(TEXT("Демоны  %d / %d"),Kills[1],Goals[1]);}
    if(!Open){
        Text(40,140,Quests->Accepted()?TEXT("[ J ]   Поручения"):TEXT("[ J ]   Взять поручения"),13,Gold);
        if(Quests->SprintUnlocked()){
            const auto* Hero=Cast<AElementalFirstPersonCharacter>(Player.Get());
            Text(40,166,TEXT("[ Shift ]   Спринт"),13,Hero && Hero->IsSprinting()?Gold:Ivory);
        }
        const FString Message=Quests->Notification();
        if(!Message.IsEmpty())Text(40,195,Message,14,Ivory);
        if(!Offer && EscapeObjective.IsValid()){
            auto* PC=GetOwningPlayer();
            FVector Eye;
            FRotator View;
            PC->GetPlayerViewPoint(Eye,View);
            for(APortalFragment* Fragment : EscapeObjective->Fragments){
                if(!IsValid(Fragment) || Fragment->State!=EFragmentState::World || Fragment->IsHidden())continue;
                const FVector Anchor=Fragment->Symbol->GetComponentLocation();
                if(FVector::DistSquared(Eye,Anchor)>FMath::Square(1800.0))continue;
                FVector2D Screen;
                if(!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC,Anchor,Screen,true))continue;
                Screen/=S;
                if(Screen.Y<38 || Screen.Y>H || Screen.X<0 || Screen.X>W)continue;
                FCollisionQueryParams Query(SCENE_QUERY_STAT(FragmentLabel),false,Player.Get());
                Query.AddIgnoredActor(Fragment);
                if(GetWorld()->LineTraceTestByChannel(Eye,Anchor,ECC_Visibility,Query))continue;
                const FString Name=Fragment->DisplayName.ToString();
                const auto Font=FCoreStyle::GetDefaultFontStyle("Bold",15);
                const float Width=FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Name,Font).X;
                Frame(Screen.X-Width*.5f-11,Screen.Y-34,Width+22,33,Ink,Bronze);
                Text(Screen.X-Width*.5f,Screen.Y-30,Name,15,Ivory);
            }
        }
        if(!EscapeStatus.IsEmpty())Text(40,110,EscapeStatus,15,Gold);
        if(!EscapePrompt.IsEmpty())Text(X-180,Y+44,EscapePrompt,15,Ivory);
        constexpr float MaxTrust=1000.f; // BPC_Reputation caps each faction separately.
        Frame(X-238,24,476,60,Ink,Bronze);
        Text(X-41,42,TEXT("ДОВЕРИЕ"),12,Gold);
        for(int I=0;I<2;++I){
            const float A=X+(I?60:-218);
            const auto Tint=I?Ember:Ice;
            Text(A,32,I?TEXT("ДЕМОНЫ"):TEXT("АНГЕЛЫ"),12,Tint);
            Text(A+82,34,FString::Printf(TEXT("%d / %d"),Trust[I],int32(MaxTrust)),10,Ivory);
            for(int J=0;J<10;++J){
                float Left=A+J*16;
                Box(Left,59,14,9,Wine);
                Box(Left,59,14*FMath::Clamp(Trust[I]*10.f/MaxTrust-J,0.f,1.f),9,Tint);
            }
        }
        if(Active || (Completed && GetWorld()->GetTimeSeconds()<QuestNoticeUntil)){
            Frame(25,24,340,74,Ink,Bronze);
            Gem(47,47,6,Gold);
            Text(64,35,Completed?TEXT("ЗАДАНИЕ ВЫПОЛНЕНО"):TEXT("ЗАДАНИЕ АНГЕЛА"),12,Gold);
            Text(43,60,Progress,14,Ivory);
        }
        Frame(W-158,25,132,53,Ink,Bronze);
        Seal(Coin,W-145,32,3);
        Text(W-110,34,FString::FromInt(Coins),20,Ivory);
        if(LootNoticeTime>0)Text(W-175,70,FString::Printf(TEXT("+%lld монет"),LootNotice),14,Gold);
        if(const auto* Objective=EscapeObjective.Get()){
            const int32 Lives=Objective->RemainingLives();
            Text(52,H-143,FString::Printf(TEXT("Жизни %d/%d"),Lives,Objective->DeathLimit()),15,Lives==1?Ember:Ivory);
            if(Lives==1)Text(52,H-122,TEXT("Последняя жизнь"),12,Ember);
            if(bRegenerating)Text(Lives==1?189:52,H-122,TEXT("Регенерация"),12,Ice);
        }else if(bRegenerating)Text(105,H-120,TEXT("Регенерация"),12,Ice);
        Frame(51,H-94,263,64,Ink,Bronze);
        Text(105,H-90,FString::Printf(TEXT("HP   %d / %d"),FMath::CeilToInt(HP),int(MaxHP)),16,Ivory);
        for(int j=0;j<10;j++){
            float A=103+j*19;
            float Fill=17*FMath::Clamp(10*HP/MaxHP-j,0.f,1.f);
            Box(A,H-56,17,13,Wine);
            Box(A,H-56,Fill,13,Color(0xb32539));
            Box(A,H-56,Fill,4,Color(0xff6a4b));
        }
        Medallion(25,H-94,Skull);
        Frame(W-295,H-94,231,64,Ink,Bronze);
        const TCHAR* WeaponNames[]={TEXT("ОГНЕМЁТ"),TEXT("ВОДОМЁТ"),TEXT("АВТОМАТ"),TEXT("ПИСТОЛЕТ")};
        const int32 Keys[]={3,4,1,2};
        if(Slot>=0 && Slot<4)Text(W-274,H-89,FString::Printf(TEXT("%d    %s"),Keys[Slot],WeaponNames[Slot]),16,Slot==1?Ice:Ember);
        if(Slot>=0 && Slot<2)if(const auto* Pawn=Cast<AElementalFirstPersonCharacter>(Player.Get())){
            const auto* Economy=GetWorld()->GetSubsystem<USoulEconomy>();
            const int32 Level=Economy?Economy->GetOffer(*Pawn,2+Slot,Completed).Level+1:1;
            const int32 Maximum=Pawn->ShopProducts.IsValidIndex(2+Slot)?Pawn->ShopProducts[2+Slot].Tiers.Num()+1:1;
            Text(W-274,H-59,FString::Printf(TEXT("УР. %d / %d"),Level,Maximum),12,Ivory);
            for(int32 GemIndex=0;GemIndex<FMath::Min(Maximum,3);++GemIndex)
                Gem(W-174+GemIndex*25,H-49,7,GemIndex<Level?Gold:Wine);
        }
        Medallion(W-88,H-94,Slot?Water:Fire);
        if(!Offer){
            const auto* Hero=Cast<AElementalFirstPersonCharacter>(Player.Get());
            if(!Hero || !Hero->ElementalWeapons->UsesTeamWeapons()){
                Box(X-2,Y-2,5,5,Coal);Box(X-1,Y-1,3,3,Ivory);
            }
            Frame(X-156,H-81,312,44,Ink,Near?Gold:Bronze);
            Gem(X-138,H-59,5,Gold);Gem(X+138,H-59,5,Gold);
            Text(X-120,H-70,NoticeTime>0?Notice:Giver.IsValid() && GiverDistance<=300 && !Active && !Completed?TEXT("[ E ]   Поговорить с ангелом"):Near?TEXT("[ B ]   Магазин у портала"):FString::Printf(TEXT("Магазин у портала   •   %.0f м"),Distance/100),13,Ivory);
        }
        return L;
    }
    Box(0,0,W,H,FLinearColor(.012,.003,.012,.72));
    X-=380; Y-=232;
    Frame(X-12,Y-6,784,480,Wine,Bronze);
    Frame(X,Y,760,462,Ink,Gold);
    for(float A:{X+16,X+744})for(float B:{Y+16,Y+446})Gem(A,B,6,Gold);
    Frame(X+28,Y-18,394,76,Wine,Gold);
    if(Journal){
        Seal(Skull,X+47,Y+1,3);
        Text(X+105,Y,TEXT("ПОРУЧЕНИЯ"),20,Ivory);
        Text(X+445,Y+15,Quests->Accepted()?TEXT("Награды выдаются сразу"):TEXT("Можно выполнять вместе"),13,Gold);
        auto Row=[&](int I,const FString& Name,const FString& Goal,const FString& Prize,bool Done){
            const float Top=Y+77+I*79;
            Frame(X+27,Top,706,70,Done?Color(0x193331):Wine,Done?Ice:Bronze);
            Gem(X+50,Top+34,6,Done?Ice:Gold);
            Text(X+70,Top+9,Name,15,Ivory);
            Text(X+70,Top+36,Goal,13,Ash);
            Text(X+408,Top+10,Prize,14,Gold);
            if(Done)Text(X+408,Top+36,TEXT("Получено"),12,Ice);
        };
        Row(0,TEXT("На шаг впереди"),TEXT("Подобрать любой осколок"),TEXT("Спринт · левый Shift"),Quests->SprintUnlocked());
        Row(1,TEXT("На стороне света"),FString::Printf(TEXT("Победить демонов   %d / %d"),Quests->Kills(0),Quests->DemonGoal),
            FString::Printf(TEXT("+%d репутации ангелов"),Quests->TrustReward),Quests->Awarded(0));
        Row(2,TEXT("Голос бездны"),FString::Printf(TEXT("Победить ангелов   %d / %d"),Quests->Kills(1),Quests->AngelGoal),
            FString::Printf(TEXT("+%d репутации демонов"),Quests->TrustReward),Quests->Awarded(1));
        Row(3,TEXT("Защитник кольца"),TEXT("Отразить один рейд у портала"),
            FString::Printf(TEXT("+%d монет"),Quests->RaidReward),Quests->RaidPaid());
        Text(X+38,Y+409,TEXT("J / Esc    Закрыть"),13,Ash);
        Frame(X+391,Y+395,335,49,Wine,Gold);
        Text(X+425,Y+407,Quests->Accepted()?TEXT("Enter    Вернуться"):TEXT("Enter    Принять все"),15,Ivory);
        return L;
    }
    if(Offer){
        // Halo and stepped wings share the shop's pixel grid.
        auto Wings=[&](float cx,float cy){
            Box(cx-10,cy-17,20,3,Gold);
            Box(cx-13,cy-14,3,4,Gold);Box(cx+10,cy-14,3,4,Gold);
            Box(cx-10,cy-10,20,2,Gold);
            Gem(cx,cy+6,6,Gold);
            for(int side:{-1,1})for(int j=0;j<3;++j){
                const float w=15-4*j;
                Box(cx+(side<0?-8-w:8),cy-2+6*j,w,4,j==2?Ash:Ivory);
                Box(cx+(side<0?-8-w:4+w),cy-5+6*j,4,3,Ivory);
            }
        };
        Wings(X+66,Y+18);
        Text(X+104,Y,TEXT("ЗАДАНИЕ АНГЕЛА"),20,Ivory);
        Text(X+543,Y+17,TEXT("ПЕРВЫЙ ДОГОВОР"),13,Gold);
        Text(X+36,Y+72,TEXT("«Останови демонов. Взамен я дарую тебе второй прыжок»."),15,Ivory);
        Frame(X+28,Y+116,704,103,Wine,Gold);
        Medallion(X+49,Y+136,Skull);
        Text(X+134,Y+132,TEXT("ЦЕЛЬ"),12,Gold);
        Text(X+134,Y+159,FString::Printf(TEXT("Победить %d демонов"),OfferGoal),19,Ivory);
        Frame(X+28,Y+234,704,113,Color(0x30222e),Bronze);
        Wings(X+80,Y+289);
        Text(X+134,Y+247,TEXT("НАГРАДА"),12,Gold);
        Text(X+134,Y+273,Reward,15,Ivory);

        Text(X+36,Y+360,TEXT("Выбор   A / D        Подтвердить   Enter        Отмена   Esc"),12,Ash);
        for(int i=0;i<2;i++){
            const float Left=X+35+i*355;
            Frame(Left,Y+395,335,49,i==Selected?Color(0x97383c):Wine,i==Selected?Gold:Bronze);
            if(i==Selected)Gem(Left+25,Y+419,6,Gold);
            Text(Left+104,Y+407,i?TEXT("ОТКАЗАТЬСЯ"):TEXT("ПРИНЯТЬ"),15,Ivory);
        }
        return L;
    }
    Seal(Skull,X+47,Y+1,3);
    Text(X+103,Y, TEXT("МАГАЗИН ПОРТАЛА"),20,Ivory);
    Seal(Coin,X+543,Y+15,3);Text(X+597,Y+20,FString::Printf(TEXT("%d МОНЕТ"),Coins),15,Gold);
    for(int Tab=0;Tab<2;++Tab){
        const float Left=X+ShopTabX+Tab*ShopTabSpacing;
        Frame(Left,Y+ShopTabY,ShopTabWidth,ShopTabHeight,Tab==ShopTab?Wine:Ink,Tab==ShopTab?Gold:Bronze);
        Text(Left+14,Y+ShopTabY+6,Tab?TEXT("Оружие"):TEXT("Персонаж"),14,Ivory);
    }
    for(int i=0;i<2;i++){
        float T=Y+ShopRowY+ShopRowSpacing*i;
        const auto* Pawn=Cast<AElementalFirstPersonCharacter>(Player.Get());
        const auto* Economy=GetWorld()->GetSubsystem<USoulEconomy>();
        const FSoulOffer Item=Pawn && Economy?Economy->GetOffer(*Pawn,ShopTab*2+i,Completed):FSoulOffer{};
        const FString Why=Item.Lock;
        const bool Focus=Selected==i,Enabled=Why.IsEmpty();
        const auto Accent=i?Ice:Ember;
        Frame(X+28,T,704,108,Focus?Wine:Color(0x30222e),Focus?Gold:Color(0x674554));
        if(Focus)Gem(X+29,T+54,8,Gold);
        Medallion(X+48,T+22,i?Water:Fire);
        Text(X+128,T+17,ShopTab?Names[i]:(i?TEXT("Регенерация"):TEXT("Максимум здоровья")),17,Accent);
        const TCHAR* Unit=ShopTab?TEXT("%"):i?TEXT(" HP/с"):TEXT(" HP");
        Text(X+128,T+58,FString::Printf(TEXT("Ур. %d   •   %g%s"),Item.Level,Item.Current,Unit),12,Ivory);
        if(Item.Price>0){
            Seal(Coin,X+342,T+18,2);
            Text(X+377,T+18,FString::Printf(TEXT("%d монет"),Item.Price),14,Gold);
            Text(X+342,T+58,FString::Printf(TEXT("Следующий уровень   %g%s"),Item.Next,Unit),12,Ash);
        }
        Frame(X+ShopBuyX,T+14,ShopBuyWidth,ShopBuyHeight,Enabled?Color(Focus?0x97383c:0x602436):Ink,Enabled?Gold:Color(0x715461));
        Text(X+572,T+23,Item.Price==0?TEXT("ПРЕДЕЛ"):TEXT("КУПИТЬ"),14,Enabled?Ivory:Ash);
        Text(X+528,T+68,Why,11,Ivory);
    }
    Text(X+36,Y+367,NoticeTime>0?Notice:TEXT("Монеты выпадают с противников"),13,Gold);
    Text(X+36,Y+415,TEXT("A / D    Вкладка      W / S    Выбор      Enter    Купить"),13,Ash);
    Frame(X+525,Y+404,204,43,Wine,Bronze);
    Text(X+555,Y+414,TEXT("Esc    Закрыть"),13,Ivory);
    return L;
}


int32 USoulHUD::HitButton(FVector2D P) const
{
    if(Title){
        for(int i=0;i<2;i++)
            if(FMath::Abs(P.X)<=178 && P.Y>=27+i*80 && P.Y<=89+i*80)return i;
        return -1;
    }
    P+=FVector2D(380,232);
    if(Journal)return P.Y>=395 && P.Y<=444 ? (P.X>=391 && P.X<=726?1:P.X>=28 && P.X<=235?0:-1):-1;
    if(Offer){
        if(P.Y>=395 && P.Y<=444){
            if(P.X>=35 && P.X<=370)return 0;
            if(P.X>=390 && P.X<=725)return 1;
        }
        return -1;
    }
    if(P.X>=525 && P.X<=729 && P.Y>=404 && P.Y<=450)return 2;
    for(int i=0;i<2;i++){
        const float Top=ShopRowY+14+i*ShopRowSpacing;
        if(P.X>=ShopBuyX && P.X<=ShopBuyX+ShopBuyWidth && P.Y>=Top && P.Y<=Top+ShopBuyHeight)return i;
        const float Left=ShopTabX+i*ShopTabSpacing;
        if(P.X>=Left && P.X<=Left+ShopTabWidth && P.Y>=ShopTabY && P.Y<=ShopTabY+ShopTabHeight)return 3+i;
    }
    return -1;
}
FReply USoulHUD::NativeOnMouseMove(const FGeometry& G,const FPointerEvent& E)
{
    if(!Open)return FReply::Unhandled();
    int i=HitButton((G.AbsoluteToLocal(E.GetScreenSpacePosition())-G.GetLocalSize()*.5)/UiScale(G.GetLocalSize()));
    if(i==0||i==1)Selected=i;
    return FReply::Handled();
}
FReply USoulHUD::NativeOnMouseButtonDown(const FGeometry& G,const FPointerEvent& E)
{
    if(bEnding){
        if(bDefeated)return FReply::Handled();
        const FVector2D P=(G.AbsoluteToLocal(E.GetScreenSpacePosition())-G.GetLocalSize()*.5)/UiScale(G.GetLocalSize());
        if(EndingTime>=1.2f && E.GetEffectingButton()==EKeys::LeftMouseButton &&
            FMath::Abs(P.X)<=135 && P.Y>=28 && P.Y<=82)
            UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_Main_menu"));
        return FReply::Handled();
    }
    if(!Open)return FReply::Unhandled();
    int i=HitButton((G.AbsoluteToLocal(E.GetScreenSpacePosition())-G.GetLocalSize()*.5)/UiScale(G.GetLocalSize()));
    if(Title && i<0)return FReply::Unhandled();
    if(E.GetEffectingButton()==EKeys::LeftMouseButton){
        if(Title && i>=0)TitleAction(i);
        else if(Journal){if(i>=0)CloseJournal(i==1);}
        else if(Offer && i>=0)Answer(i==0);
        else if(i==2)Toggle();
        else if(i==3 || i==4){ShopTab=i-3;Selected=0;}
        else if(i>=0){Selected=i;Buy(i);}
    }
    return FReply::Handled();
}
FReply USoulHUD::NativeOnKeyDown(const FGeometry&,const FKeyEvent& Event)
{
    if(bEnding){
        if(!bDefeated && EndingTime>=1.2f && !Event.IsRepeat() && Event.GetKey()==EKeys::Enter)
            UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_Main_menu"));
        return FReply::Handled();
    }
    if(!Open)return FReply::Unhandled();
    const FKey K=Event.GetKey();
    if(Event.IsRepeat())return FReply::Handled();
    if(Title){
        if(K==EKeys::Enter || K==EKeys::SpaceBar)TitleAction(Selected);
        else if(K==EKeys::Escape)TitleAction(ConfirmExit?0:1);
        else if(K==EKeys::Up || K==EKeys::Down || K==EKeys::W || K==EKeys::S || K==EKeys::Tab)Selected=1-Selected;
        return FReply::Handled();
    }
    if(Journal){
        if(K==EKeys::Escape || K==EKeys::J || K==EKeys::Enter)CloseJournal(K==EKeys::Enter);
        return FReply::Handled();
    }
    if(Offer){
        if(K==EKeys::Escape)Answer(false);
        else if(K==EKeys::Enter)Answer(Selected==0);
        else if(K==EKeys::A || K==EKeys::Left)Selected=0;
        else if(K==EKeys::D || K==EKeys::Right)Selected=1;
        else if(K==EKeys::Tab)Selected=1-Selected;
        return FReply::Handled();
    }
    if(K==EKeys::Escape || K==EKeys::B)Toggle();
    else if(K==EKeys::Enter)Buy(Selected);
    else if(K==EKeys::A || K==EKeys::D || K==EKeys::Left || K==EKeys::Right){ShopTab=1-ShopTab;Selected=0;}
    else if(K==EKeys::Up || K==EKeys::Down || K==EKeys::W || K==EKeys::S || K==EKeys::Tab)Selected=1-Selected;
    return FReply::Handled();
}
void USoulHUD::OpenQuest()
{
    APlayerController* PC=GetOwningPlayer();
    AHUD* H=PC?PC->GetHUD():nullptr;
    if(!H || !Giver.IsValid() || GiverDistance>300 || Active || Completed || Open || UGameplayStatics::IsGamePaused(this))return;
    UFunction* Fn=H->FindFunction(TEXT("OpenQuestOffer"));
    if(!Fn)return;
    for(UActorComponent* Def:Giver->GetComponents()){
        if(Def->GetClass()->GetName()!=TEXT("BPC_QuestDefinition_C"))continue;
        if(auto* Available=FindFProperty<FBoolProperty>(Def->GetClass(),TEXT("QuestAvailable")))
            if(!Available->GetPropertyValue_InContainer(Def))return;
        FStructOnScope Args(Fn);
        for(TFieldIterator<FProperty> It(Fn);It && It->HasAnyPropertyFlags(CPF_Parm);++It){
            if(auto* Obj=CastField<FObjectProperty>(*It);Obj && Def->IsA(Obj->PropertyClass))
                Obj->SetObjectPropertyValue_InContainer(Args.GetStructMemory(),Def);
        }
        H->ProcessEvent(Fn,Args.GetStructMemory());
        auto* Flag=FindFProperty<FBoolProperty>(H->GetClass(),TEXT("OfferOpen"));
        if(!Flag || !Flag->GetPropertyValue_InContainer(H))return;
        OfferGoal=Goals[1];
        if(auto* Goal=FindFProperty<FIntProperty>(Def->GetClass(),TEXT("DemonGoal"))) OfferGoal=Goal->GetPropertyValue_InContainer(Def);
        Reward=TEXT("Двойной прыжок и 250 репутации ангелов");
        if(auto* Label=FindFProperty<FStrProperty>(Def->GetClass(),TEXT("RewardText")))Reward=Label->GetPropertyValue_InContainer(Def);
        if(auto* Label=FindFProperty<FTextProperty>(Def->GetClass(),TEXT("RewardText")))Reward=Label->GetPropertyValue_InContainer(Def).ToString();
        Offer=true;
        Toggle();
        if(!Open){H->NotifyHitBoxClick(TEXT("No"));Offer=false;}
        return;
    }
}
void USoulHUD::Answer(bool Accept)
{
    if(!Offer || !Open)return;
    if(auto* PC=GetOwningPlayer())
        if(auto* H=PC->GetHUD())H->NotifyHitBoxClick(Accept && Giver.IsValid()?TEXT("Yes"):TEXT("No"));
    Offer=false;
    Toggle();
}
void USoulHUD::CloseJournal(bool Accept)
{
    if(Accept)GetWorld()->GetSubsystem<USoulQuests>()->Accept();
    Journal=false;
    Toggle();
}
void USoulHUD::Toggle()
{
    APlayerController* PC=GetOwningPlayer();
    if(!PC)return;
    if(!Open){
        if((!Near && !Offer && !Journal) || UGameplayStatics::IsGamePaused(this))return;
        if(auto* C=Cast<AElementalFirstPersonCharacter>(Player.Get())){
            C->StopSprint();
            C->ElementalWeapons->CancelForMenu();
        }
        if(!PC->SetPause(true))return;
        Open=true;
        Selected=0;
        NoticeTime=0;
        SetVisibility(ESlateVisibility::Visible);
        PC->bShowMouseCursor=true;
        PC->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
        SetKeyboardFocus();
    }else{
        Open=false;
        PC->SetPause(false);
        PC->bShowMouseCursor=false;
        PC->SetInputMode(FInputModeGameOnly());
        SetVisibility(ESlateVisibility::HitTestInvisible);
    }
}
FVector USoulHUD::ShopLocation() const
{
    return Portal.IsValid()?Portal->GetActorLocation():FVector(0,1200,300);
}

void USoulHUD::Buy(int32 I)
{
    auto* Pawn=Cast<AElementalFirstPersonCharacter>(GetOwningPlayerPawn());
    auto* Economy=GetWorld()->GetSubsystem<USoulEconomy>();
    if(!Pawn || !Economy || I<0 || I>1)return;
    const int32 Product=ShopTab*2+I;
    Notice=Economy->TryPurchase(*Pawn,Product,Completed,Open && !Offer && !Title && !bEnding,ShopLocation());
    if(Notice.IsEmpty())Notice=FString::Printf(TEXT("Куплено   •   Уровень %d"),Economy->GetOffer(*Pawn,Product,Completed).Level);
    NoticeTime=2;
    Coins=Economy->Balance();
}
void USoulHUD::NativeDestruct()
{
    if(MenuPointer && FSlateApplication::IsInitialized()){
        FSlateApplication::Get().UnregisterInputPreProcessor(MenuPointer);
        MenuPointer.Reset();
    }
    if(Open && !Title)Toggle();
    if(auto* PC=GetOwningPlayer())if(auto* H=PC->GetHUD()) H->bShowHUD=true;
    Super::NativeDestruct();
}
void USoulHUD::NativeTick(const FGeometry& G,float DT)
{
    Super::NativeTick(G,DT);
    if(LoadStart>0){
        InvalidateLayoutAndVolatility();
#if WITH_EDITOR
        if(LoadFrames==0 && FParse::Param(FCommandLine::Get(),TEXT("TitleSmoke")))
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Loading.png"),true,false);
#endif
        // Paint the transition in the viewport before handing off to MoviePlayer.
        if(++LoadFrames==3){
            if(IsMoviePlayerEnabled() && GetMoviePlayer()){
                FLoadingScreenAttributes Screen;
                Screen.bAutoCompleteWhenLoadingCompletes=true;
                Screen.bMoviesAreSkippable=false;
                Screen.WidgetLoadingScreen=SNew(SSoulLoadingScreen).StartTime(LoadStart);
                GetMoviePlayer()->SetupLoadingScreen(Screen);
            }
            PlayButton->OnClicked.Broadcast();
        }
        return;
    }
    if(Title){
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("PortalSmokeFromMenu"))){
            if(GPortalSmokeEndingReached){
                UE_LOG(LogTemp,Display,TEXT("PORTAL_ESCAPE_SMOKE PASS ending and return to main menu"));
                GetOwningPlayer()->ConsoleCommand(TEXT("quit"));
            }
            else if(++TestFrame==12)TitleAction(0);
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("TitleSmoke"))){
            ++TestFrame;
            auto Key=[this,&G](FKey K){NativeOnKeyDown(G,FKeyEvent(K,FModifierKeysState(),0,false,0,0));};
            if(TestFrame==18)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Title.png"),true,false);
            const bool Mouse=FParse::Param(FCommandLine::Get(),TEXT("TitleMouse"));
            auto Click=[&](int Index){
                const auto Pos=G.LocalToAbsolute(G.GetLocalSize()*.5+FVector2D(0,58+Index*80)*UiScale(G.GetLocalSize()));
                auto& Slate=FSlateApplication::Get();
                auto Window=Slate.FindWidgetWindow(TakeWidget());
                if(!Window)return;
                const TSet<FKey> Buttons{EKeys::LeftMouseButton};
                FPointerEvent Event(0,Pos,Pos,Buttons,EKeys::LeftMouseButton,0,FModifierKeysState());
                const bool Handled=Slate.ProcessMouseButtonDownEvent(Window->GetNativeWindow(),Event);
                UE_LOG(LogTemp,Display,TEXT("TITLE mouse index=%d handled=%d confirm=%d leaving=%d"),Index,Handled,ConfirmExit,Leaving);
            };
            if(TestFrame==24){if(Mouse)Click(1);else {Key(EKeys::Down);Key(EKeys::Enter);}}
            if(TestFrame==30)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Confirm.png"),true,false);
            if(TestFrame==35){if(Mouse)Click(0);else Key(EKeys::Escape);UE_LOG(LogTemp,Display,TEXT("TITLE cancel %d"),!ConfirmExit);}
            if(TestFrame==40){if(Mouse)Click(0);else Key(EKeys::Enter);}
            if(TestFrame==140)GetOwningPlayer()->ConsoleCommand(TEXT("quit"));
        }
#endif
        return;
    }
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("TitleSmoke")) && ++TestFrame==24){
        UE_LOG(LogTemp,Display,TEXT("TITLE entered %s cursor %d"),*GetWorld()->GetMapName(),GetOwningPlayer()->bShowMouseCursor);
        GetOwningPlayer()->ConsoleCommand(TEXT("quit"));
    }
#endif

    auto* PC=GetOwningPlayer();
    auto* Pawn=Cast<AElementalFirstPersonCharacter>(GetOwningPlayerPawn());
    if(!PC || !Pawn)return;
    if(auto* Objective=EscapeObjective.Get()){
        if(Objective->HasEnded()){
            if(!bEnding){
                bEnding=true;
                bDefeated=Objective->GetPhase()==EPortalPhase::Defeated;
                Open=false;
                Offer=false;
                SetVisibility(ESlateVisibility::Visible);
                PC->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()));
                PC->bShowMouseCursor=!bDefeated;
            }
#if WITH_EDITOR
            const float PreviousEndingTime=EndingTime;
#endif
            EndingTime+=DT;
#if WITH_EDITOR
            if(bDefeated && PreviousEndingTime<1.3f && EndingTime>=1.3f &&
                FParse::Param(FCommandLine::Get(),TEXT("DeathLimitCapture")))
            {
                int32 Limit=Objective->DeathLimit();
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
                    FString::Printf(TEXT("DeathLimitDefeat-%d.png"),Limit),true,false);
            }
            if(!bDefeated && EndingTime>=1.3f && FParse::Param(FCommandLine::Get(),TEXT("PortalSmokeFromMenu")) &&
                !GPortalSmokeEndingReached){
                GPortalSmokeEndingReached=true;
                NativeOnKeyDown(G,FKeyEvent(EKeys::Enter,FModifierKeysState(),0,false,0,0));
            }
#endif
            return;
        }
        EscapeStatus=Objective->Status(Pawn);
#if WITH_EDITOR
        if(Objective->RemainingLives()==1 && TestFrame==0 && FParse::Param(FCommandLine::Get(),TEXT("DeathLimitCapture"))){
            TestFrame=1;
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
                FString::Printf(TEXT("DeathLimitLastLife-%d.png"),Objective->DeathLimit()),true,false);
        }
#endif
        if(Objective->ShouldShowLifeRefill())EscapeStatus+=TEXT(" · Жизни восстановлены");
        EscapePrompt=!Open && !Offer && !UGameplayStatics::IsGamePaused(this)
            ? Objective->Prompt(PC) : FString();
    }
    if(Player.Get()!=Pawn){
        Player=Pawn;
        EscapeObjective=APortalObjective::Find(GetWorld());
        if(auto* Economy=GetWorld()->GetSubsystem<USoulEconomy>())Economy->Apply(*Pawn);
        for(TActorIterator<AActor> It(GetWorld());It;++It)
            {
                if(It->ActorHasTag(TEXT("SoulShop")) || It->GetClass()->GetName()==TEXT("BP_Portal_C")) Portal=*It;
                if(It->GetClass()->GetName()==TEXT("BP_QuestAngel_C")) Giver=*It;
            }
    }
    Slot=Pawn->ElementalWeapons->EquippedSlot();
    HP=Pawn->SoulHealth;
    MaxHP=Pawn->MaxSoulHealth;
    bRegenerating=Pawn->IsRegenerating();
    NoticeTime-=DT;
    if(const auto* Economy=GetWorld()->GetSubsystem<USoulEconomy>()){
        Coins=Economy->Balance();
        if(Economy->Collected()>SeenLoot){
            LootNotice=Economy->Collected()-SeenLoot+(LootNoticeTime>0?LootNotice:0);
            SeenLoot=Economy->Collected();
            LootNoticeTime=1.6f;
        }
    }
    LootNoticeTime-=DT;
    // Base ring in setup_visual_polish.py. A placed shop overrides the anchor.
    Distance=FVector::Distance(Pawn->GetActorLocation(),ShopLocation());
    Near=Distance<=450;
    if(!Open){
        if(AHUD* H=PC->GetHUD()){
            auto Num=[H](FName Key){auto* P=FindFProperty<FIntProperty>(H->GetClass(),Key);return P?P->GetPropertyValue_InContainer(H):0;};
            auto Flag=[H](FName Key){auto* P=FindFProperty<FBoolProperty>(H->GetClass(),Key);return P && P->GetPropertyValue_InContainer(H);};
            H->bShowHUD=false;
            for(auto* Component:H->GetComponents()){
                if(Component->GetClass()->GetName()!=TEXT("BPC_Reputation_C"))continue;
                auto Read=[Component](FName Name){
                    auto* P=FindFProperty<FIntProperty>(Component->GetClass(),Name);
                    return P?P->GetPropertyValue_InContainer(Component):0;
                };
                Trust[0]=Read(TEXT("AngelReputation"));
                Trust[1]=Read(TEXT("DemonReputation"));
                break;
            }
            Active=Flag(TEXT("QuestActive"));
            if(!Completed && Flag(TEXT("QuestComplete"))){Completed=true; QuestNoticeUntil=GetWorld()->GetTimeSeconds()+15.0;}
            GiverDistance=Giver.IsValid()?FVector::Dist(Pawn->GetActorLocation(),Giver->GetActorLocation()):0.f;

            Goals[0]=Num(TEXT("AngelsRequired"));Goals[1]=Num(TEXT("DemonsRequired"));
            Kills[0]=Num(TEXT("AngelsKilled"));Kills[1]=Num(TEXT("DemonsKilled"));

        }
        if(!UGameplayStatics::IsGamePaused(this) && PC->WasInputKeyJustPressed(EKeys::J)){
            Journal=true;
            Toggle();
            if(!Open)Journal=false;
            return;
        }
        if(!Offer && !UGameplayStatics::IsGamePaused(this) && PC->WasInputKeyJustPressed(EKeys::E)){
            auto* Objective=EscapeObjective.Get();
            if(!Objective || !Objective->Interact(PC))OpenQuest();
        }
        if(!Offer && Near && PC->WasInputKeyJustPressed(EKeys::B)){ShopTab=0;Toggle();}
    }
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("MergeContractSmoke")) && EscapeObjective.IsValid()){
        auto* HUD=PC->GetHUD();
        auto Read=[HUD](FName Name){
            if(auto* P=FindFProperty<FIntProperty>(HUD->GetClass(),Name))return P->GetPropertyValue_InContainer(HUD);
            return -1;
        };
        auto Flag=[HUD](FName Name){
            auto* P=FindFProperty<FBoolProperty>(HUD->GetClass(),Name);
            return P && P->GetPropertyValue_InContainer(HUD);
        };
        auto NoticeRemaining=[HUD,this](FName Name){
            const auto* P=FindFProperty<FNumericProperty>(HUD->GetClass(),Name);
            return P?P->GetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(HUD))-GetWorld()->GetTimeSeconds():0.0;
        };
        auto Check=[](bool Ok,const TCHAR* Name){
            UE_LOG(LogTemp,Display,TEXT("MERGE_CONTRACT_SMOKE %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),Name);
        };
        auto Key=[PC](FKey K,bool Press){
            PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,K,Press?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));
        };
        auto NearNPC=[&](const TCHAR* Name){
            for(TActorIterator<AActor> It(GetWorld());It;++It)
                if(It->GetClass()->GetName()==Name){
                    Pawn->SetActorLocation(It->GetActorLocation()+FVector(80,0,0),false,nullptr,ETeleportType::TeleportPhysics);
                    return true;
                }
            return false;
        };
        auto Kill=[&](const TCHAR* ClassName,int32 Count){
            const bool Flying=FString(ClassName).StartsWith(TEXT("BP_Flying"));
            auto* Class=LoadClass<APawn>(nullptr,*FString::Printf(TEXT("/Game/Enemy/%s.%s_C"),ClassName,ClassName));
            for(int32 I=0;Class && I<Count;++I){
                FActorSpawnParameters Params;
                Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                auto* Enemy=GetWorld()->SpawnActor<APawn>(Class,Pawn->GetActorLocation()+FVector(600+I*20,200,Flying?150:0),FRotator::ZeroRotator,Params);
                if(Enemy)UGameplayStatics::ApplyDamage(Enemy,5000,PC,Pawn,nullptr);
            }
        };
        static double Next=0;
        const double Now=FPlatformTime::Seconds();
        if(Now<Next)return;
        Next=Now+.65;
        switch(TestFrame++){
            case 0:
                Pawn->ApplyHealthUpgrades(1000.f,0.f);
                Pawn->GetCharacterMovement()->DisableMovement();
                Check(NearNPC(TEXT("BP_QuestAngel_C")),TEXT("angel NPC exists"));break;
            case 1: Key(EKeys::E,true);break;
            case 2:
                Key(EKeys::E,false);
                Check(Open && Offer,TEXT("angel offer opens"));
                if(Open && Offer)NativeOnKeyDown(G,FKeyEvent(EKeys::Enter,FModifierKeysState(),0,false,0,0));
                break;
            case 3:
                Check(Flag(TEXT("QuestActive")),TEXT("angel first accepted"));
                Kill(TEXT("BP_EnemyDemon"),20); Next=Now+2.5;break;
            case 4:
                Check(Flag(TEXT("QuestComplete")) && Pawn->JumpMaxCount>=2,TEXT("angel first completed and double jump"));
                Key(EKeys::F,true);break;
            case 5:
                Key(EKeys::F,false);
                Check(Flag(TEXT("AngelLoopActive")),TEXT("angel A accepted"));
                Kill(TEXT("BP_FlyingDemon"),3); Next=Now+2.5;break;
            case 6:
                if(NoticeRemaining(TEXT("AngelNoticeUntil"))>0){
                    Next=Now+NoticeRemaining(TEXT("AngelNoticeUntil"))+.3;--TestFrame;break;
                }
                Check(Read(TEXT("AngelLoopDone"))==1 && Flag(TEXT("AngelNextB")),TEXT("angel A completed"));
                Key(EKeys::F,true);break;
            case 7:
                Key(EKeys::F,false);
                Check(Flag(TEXT("AngelLoopActive")),TEXT("angel B accepted"));
                Kill(TEXT("BP_EnemyDemon"),5); Kill(TEXT("BP_FlyingDemon"),2); Next=Now+2.5;break;
            case 8:
                Check(Read(TEXT("AngelLoopDone"))==2 && !Flag(TEXT("AngelNextB")),TEXT("angel B completed"));
                Check(NearNPC(TEXT("BP_QuestDemon_C")),TEXT("demon NPC exists"));break;
            case 9: Key(EKeys::E,true);break;
            case 10:
                Key(EKeys::E,false);Check(Flag(TEXT("DemonTalking")),TEXT("demon offer opens"));Key(EKeys::Enter,true);break;
            case 11:
                Key(EKeys::Enter,false);Check(Flag(TEXT("DemonAccepted")),TEXT("demon first accepted"));
                Kill(TEXT("BP_EnemyAngel"),20);Next=Now+2.5;break;
            case 12:
                Check(!Flag(TEXT("DemonAccepted")) && Read(TEXT("DemonProgress"))>=20,TEXT("demon first completed"));
                Key(EKeys::F,true);break;
            case 13:
                Key(EKeys::F,false);Check(Flag(TEXT("DemonLoopActive")),TEXT("demon A accepted"));
                Kill(TEXT("BP_FlyingAngel"),3);Next=Now+2.5;break;
            case 14:
                if(NoticeRemaining(TEXT("DemonNoticeUntil"))>0){
                    Next=Now+NoticeRemaining(TEXT("DemonNoticeUntil"))+.3;--TestFrame;break;
                }
                Check(Read(TEXT("DemonLoopDone"))==1 && Flag(TEXT("DemonNextB")),TEXT("demon A completed"));Key(EKeys::F,true);break;
            case 15:
                Key(EKeys::F,false);Check(Flag(TEXT("DemonLoopActive")),TEXT("demon B accepted"));
                Kill(TEXT("BP_EnemyAngel"),5);Kill(TEXT("BP_FlyingAngel"),2);Next=Now+2.5;break;
            case 16:
                Check(Read(TEXT("DemonLoopDone"))==2 && !Flag(TEXT("DemonNextB")),TEXT("demon B completed"));
                PC->ConsoleCommand(TEXT("quit"));break;
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("MergeWeaponSmoke")) && EscapeObjective.IsValid()){
        static double Start=GetWorld()->GetTimeSeconds();
        const double Elapsed=GetWorld()->GetTimeSeconds()-Start;
        if(TestFrame==0 && Pawn->MaxSoulHealth<1000.f)Pawn->ApplyHealthUpgrades(1000.f,0.f);
        auto Key=[PC](FKey K,bool Press){
            PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,K,Press?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));
        };
        auto Check=[](bool Ok,const TCHAR* Name){
            UE_LOG(LogTemp,Display,TEXT("MERGE_WEAPON_SMOKE %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),Name);
        };
        UActorComponent* Magazines=nullptr;
        for(auto* Component:Pawn->GetComponents())
            if(Component->GetClass()->GetName()==TEXT("BPC_Magazines_C"))Magazines=Component;
        auto Read=[Magazines](FName Name){
            if(!Magazines)return -1;
            const auto* Property=FindFProperty<FIntProperty>(Magazines->GetClass(),Name);
            return Property?Property->GetPropertyValue_InContainer(Magazines):-1;
        };
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
        const int32 ExpectedSlots[]={2,3,0,1};
        const FName Spent[]={TEXT("RifleSpent"),TEXT("PistolSpent"),TEXT("FireSpent"),TEXT("WaterSpent")};
        static TWeakObjectPtr<ACharacter> Target;
        auto TargetHealth=[](ACharacter* Enemy){
            if(!IsValid(Enemy))return 0.f;
            for(auto* Component:Enemy->GetComponents())
                if(Component->GetClass()->GetName()==TEXT("BPC_Health_C"))
                    if(auto* Property=FindFProperty<FNumericProperty>(Component->GetClass(),TEXT("CurrentHealth")))
                        return float(Property->GetFloatingPointPropertyValue(Property->ContainerPtrToValuePtr<void>(Component)));
            return -1.f;
        };
        static float InitialTargetHP=0;
        const int32 Group=TestFrame/5;
        const int32 Step=TestFrame%5;
        if(Group<4 && Elapsed>=1.0+Group*5.0+Step*.8){
            if(Step==0)Key(Keys[Group],true);
            if(Step==1){
                Key(Keys[Group],false);
                Check(Pawn->ElementalWeapons->EquippedSlot()==ExpectedSlots[Group],TEXT("keyboard selects weapon"));
                FVector Eye; FRotator View;
                PC->GetPlayerViewPoint(Eye,View);
                const TCHAR* ClassName=Group==2?TEXT("BP_EnemyAngelNormal"):TEXT("BP_EnemyDemonNormal");
                auto* Class=LoadClass<ACharacter>(nullptr,*FString::Printf(TEXT("/Game/VisualPolish/%s.%s_C"),ClassName,ClassName));
                FActorSpawnParameters Params;
                Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                const FVector TargetPoint=Eye+View.Vector()*(Group==3?700.f:350.f)-FVector(0,0,20);
                Target=Class?GetWorld()->SpawnActor<ACharacter>(Class,TargetPoint,FRotator::ZeroRotator,Params):nullptr;
                if(Target.IsValid())Target->GetCharacterMovement()->DisableMovement();
                InitialTargetHP=TargetHealth(Target.Get());
                Key(EKeys::LeftMouseButton,true);
            }
            if(Step==2){
                Key(EKeys::LeftMouseButton,false);
                Check(Read(Spent[Group])>0,TEXT("fire consumes ammo"));
                UE_LOG(LogTemp,Display,TEXT("MERGE_WEAPON_SMOKE slot %d target health %.1f -> %.1f"),Group,InitialTargetHP,TargetHealth(Target.Get()));
                Check(InitialTargetHP>0 && TargetHealth(Target.Get())<InitialTargetHP,TEXT("weapon damages enemy"));
                if(Target.IsValid())Target->Destroy();
                Key(EKeys::R,true);
            }
            if(Step==3)Key(EKeys::R,false);
            if(Step==4)Check(Read(Spent[Group])==0,TEXT("reload resets magazine"));
            ++TestFrame;
        }
        if(Group>=4 && Elapsed>=21 && TestFrame==20){
            Check(Pawn->ElementalWeapons->UsesTeamWeapons(),TEXT("team weapon mode"));
            auto* Wallet=GetWorld()->GetSubsystem<USoulEconomy>();
            const int32 Before=Wallet->Balance();
            for(const TCHAR* Type:{TEXT("BP_FlyingAngel"),TEXT("BP_FlyingDemon")}){
                auto* Class=LoadClass<APawn>(nullptr,*FString::Printf(TEXT("/Game/Enemy/%s.%s_C"),Type,Type));
                FActorSpawnParameters Params;
                Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                auto* Enemy=Class?GetWorld()->SpawnActor<APawn>(Class,Pawn->GetActorLocation()+FVector(800,0,200),FRotator::ZeroRotator,Params):nullptr;
                Check(Enemy!=nullptr,TEXT("team flying enemy spawns"));
                if(Enemy)UGameplayStatics::ApplyDamage(Enemy,5000,PC,Pawn,nullptr);
            }
            Check(Wallet->Balance()==Before+60,TEXT("team flying rewards"));
            Key(EKeys::Escape,true);
            ++TestFrame;
        }else if(TestFrame==21){
            Key(EKeys::Escape,false);
            Check(UGameplayStatics::IsGamePaused(this),TEXT("team pause opens"));
            if(auto* Resume=Pawn->FindFunction(TEXT("ResumeRun")))Pawn->ProcessEvent(Resume,nullptr);
            ++TestFrame;
        }else if(TestFrame==22){
            Check(!UGameplayStatics::IsGamePaused(this),TEXT("team pause resumes"));
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Merge-1920.png"),true,false);
            Pawn->ApplyHealthUpgrades(1000.f,0.f);
            GetWorld()->GetSubsystem<USoulQuests>()->Accept();
            Check(EscapeObjective->TryPickup(EscapeObjective->Fragments[2],Pawn),TEXT("integration fragment"));
            Check(EscapeObjective->TryInstall(Pawn),TEXT("integration starts raid"));
            ++TestFrame;
        }else if(TestFrame==23){
            for(TActorIterator<APawn> It(GetWorld());It;++It)
                if(It->ActorHasTag(TEXT("PortalRaider")))
                    UGameplayStatics::ApplyDamage(*It,5000,PC,Pawn,nullptr);
            if(EscapeObjective->GetPhase()==EPortalPhase::Collecting){
                Check(GetWorld()->GetSubsystem<USoulQuests>()->RaidPaid(),TEXT("real raid pays quest bonus"));
                PC->ConsoleCommand(TEXT("quit"));
            }else if(Elapsed>45){
                Check(false,TEXT("real raid timed out"));
                PC->ConsoleCommand(TEXT("quit"));
            }
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("QuestSmoke")) && EscapeObjective.IsValid()){
        auto* Q=GetWorld()->GetSubsystem<USoulQuests>();
        auto* Wallet=GetWorld()->GetSubsystem<USoulEconomy>();
        auto Key=[PC](FKey K,bool Press){PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,K,Press?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));};
        auto Check=[](bool Ok,const TCHAR* Name){
            UE_LOG(LogTemp,Display,TEXT("QUEST_SMOKE %s %s"),Ok?TEXT("PASS"):TEXT("FAIL"),Name);
        };
        ++TestFrame;
        if(TestFrame==8)Key(EKeys::J,true);
        if(TestFrame==14){
            Key(EKeys::J,false);
            Check(Open && Journal && !Q->Accepted(),TEXT("journal opens"));
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("QuestJournal.png"),true,false);
        }
        if(TestFrame==18){
            NativeOnKeyDown(G,FKeyEvent(EKeys::Enter,FModifierKeysState(),0,false,0,0));
            Key(EKeys::LeftShift,true);
        }
        if(TestFrame==24){
            Check(!Open && Q->Accepted() && !Pawn->IsSprinting(),TEXT("locked before pickup"));
            Check(EscapeObjective->TryPickup(EscapeObjective->Fragments[2],Pawn),TEXT("pickup"));
            UE_LOG(LogTemp,Display,TEXT("QUEST_SMOKE walk %.0f"),Pawn->GetCharacterMovement()->MaxWalkSpeed);
        }
        if(TestFrame>24 && TestFrame<57)Pawn->AddMovementInput(FVector::ForwardVector,1);
        if(TestFrame==56){
            UE_LOG(LogTemp,Display,TEXT("QUEST_SMOKE sprint %.0f actual %.0f"),Pawn->GetCharacterMovement()->MaxWalkSpeed,Pawn->GetVelocity().Size2D());
            Check(Pawn->IsSprinting() && Pawn->GetVelocity().Size2D()>650,TEXT("Shift movement"));
            Key(EKeys::LeftShift,false);
        }
        if(TestFrame==60){
            Check(!Pawn->IsSprinting(),TEXT("release"));
            Pawn->ReturnToHub();
            Check(Q->SprintUnlocked(),TEXT("unlock retained"));
            for(int32 I=0;I<11;++I){
                const FString Name=I<6?(I==0?TEXT("BP_EnemyDemonFast"):TEXT("BP_EnemyDemonNormal")):
                    (I==6?TEXT("BP_EnemyAngelFlying"):TEXT("BP_EnemyAngelNormal"));
                auto* Class=LoadClass<ACharacter>(nullptr,*FString::Printf(TEXT("/Game/VisualPolish/%s.%s_C"),*Name,*Name));
                FActorSpawnParameters Params;
                Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                auto* Enemy=GetWorld()->SpawnActor<ACharacter>(Class,FVector(300+80*I,-800,125),FRotator::ZeroRotator,Params);
                if(!Enemy){Check(false,TEXT("enemy spawn"));continue;}
                if(I==0 || I==6)UE_LOG(LogTemp,Display,TEXT("QUEST_SMOKE %s speed %.0f"),*Name,Enemy->GetCharacterMovement()->MaxWalkSpeed);
                UGameplayStatics::ApplyDamage(Enemy,5000,PC,Pawn,nullptr);
            }
        }
        if(TestFrame==65){
            UE_LOG(LogTemp,Display,TEXT("QUEST_SMOKE kills %d %d trust %d %d"),Q->Kills(0),Q->Kills(1),Trust[0],Trust[1]);
            Check(Q->Awarded(0) && Q->Awarded(1) && Trust[0]==480 && Trust[1]==475,TEXT("both reputation bonuses once"));
            const int32 Before=Wallet->Balance();
            Q->OnRaid();Q->OnRaid();Q->Accept();
            Check(Wallet->Balance()==Before+150,TEXT("single raid bonus"));
            PC->ConsoleCommand(TEXT("quit"));
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("DirectHUDTest")) && ++TestFrame==24){
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PC,Widgets,StaticClass(),true);
        UE_LOG(LogTemp,Display,TEXT("DIRECT map=%s count=%d visible=%d"),*GetWorld()->GetMapName(),Widgets.Num(),IsVisible());
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("FragmentLabelSmoke")) && EscapeObjective.IsValid()){
        const int32 Index=TestFrame/40;
        if(!EscapeObjective->Fragments.IsValidIndex(Index)){PC->ConsoleCommand(TEXT("quit"));return;}
        auto* Fragment=EscapeObjective->Fragments[Index].Get();
        if(TestFrame%40==0){
            Pawn->GetCharacterMovement()->DisableMovement();
            Pawn->SetCanBeDamaged(false);
            Pawn->SetActorLocation(Fragment->GetActorLocation()+FVector(0,-310,0));
            PC->SetControlRotation(FRotator(-5,90,0));
        }
        if(TestFrame%40==32)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/
            (TEXT("Label-")+Fragment->FragmentId.ToString()+TEXT(".png")),true,false);
        ++TestFrame;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("EconomySmoke")))RunEconomySmoke(G,*Pawn);
    if(FParse::Param(FCommandLine::Get(),TEXT("ShopSmoke"))){
        ++TestFrame;
        auto Shot=[](const TCHAR* File){FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/File,true,false);};
        auto Key=[PC](FKey K,bool Press){PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,K,Press?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));};
        if(TestFrame==4)Key(EKeys::E,true);
        if(TestFrame==6){
            Key(EKeys::E,false);
            UE_LOG(LogTemp,Display,TEXT("ANGEL distant %d"),!Open && !Offer && GiverDistance>300);
        }
        if(TestFrame==6)Shot(TEXT("TrustIdle.png"));
        if(TestFrame==8){
            Pawn->GetCharacterMovement()->DisableMovement();
            Pawn->SetActorLocation(FVector(0,-250,170));
            UGameplayStatics::ApplyDamage(Pawn,15,PC,Pawn,nullptr);
        }
        if(TestFrame==12)Key(EKeys::E,true);
        if(TestFrame==16)Key(EKeys::E,false);
        if(TestFrame==15)UE_LOG(LogTemp,Display,TEXT("ANGEL open %d"),Offer && Open && UGameplayStatics::IsGamePaused(this) && PC->bShowMouseCursor);
        if(TestFrame==17 && Offer) NativeOnKeyDown(G,FKeyEvent(EKeys::Escape,FModifierKeysState(),0,false,0,0));
        if(TestFrame==18)UE_LOG(LogTemp,Display,TEXT("ANGEL decline %d"),!Open && !Active && !Offer && !PC->bShowMouseCursor);
        if(TestFrame==19)Key(EKeys::E,true);
        if(TestFrame==22)Key(EKeys::E,false);
        if(TestFrame==27 && Offer){
            const FVector2D Pos=G.LocalToAbsolute(G.GetLocalSize()*.5+FVector2D(-180,186)*UiScale(G.GetLocalSize()));
            NativeOnMouseButtonDown(G,FPointerEvent(0,Pos,Pos,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,0,FModifierKeysState()));
        }
        if(TestFrame==25)Shot(TEXT("ShopOffer.png"));
        if(TestFrame==32){
            UE_LOG(LogTemp,Display,TEXT("SHOP active %d offer %d"),Active,Offer);
            Pawn->SetActorLocation(FVector(0,1030,310));
        }
        if(TestFrame==38) Shot(TEXT("ShopHUD.png"));
        if(TestFrame==42)Key(EKeys::B,true);
        if(TestFrame==45){ShopTab=1;Buy(0); UE_LOG(LogTemp,Display,TEXT("SHOP locked %d"),Open && Pawn->Protection[0]==0);}
        if(TestFrame==48)Shot(TEXT("ShopLocked.png"));
        if(TestFrame==52){if(Open)Toggle();Key(EKeys::B,false);}
        if(TestFrame>=55 && TestFrame<75){
            auto* H=PC->GetHUD();
            if(UFunction* Fn=H->FindFunction(TEXT("ReportDemonKill"))){
                FStructOnScope Args(Fn);
                H->ProcessEvent(Fn,Args.GetStructMemory());
            }
        }
        if(TestFrame==76)Shot(TEXT("TrustDone.png"));
        if(TestFrame==79){
            UE_LOG(LogTemp,Display,TEXT("TRUST angel=%d demon=%d"),Trust[0],Trust[1]);
            UE_LOG(LogTemp,Display,TEXT("SHOP quest %d complete %d coins %d"),Kills[1],Completed,Coins);
            Toggle();
        }
        if(TestFrame==81){
            ShopTab=1;
            Buy(1);
            UE_LOG(LogTemp,Display,TEXT("SHOP funds %d"),Pawn->Protection[1]==0 && Coins==0 && Completed);
            Toggle();
            GetWorld()->GetSubsystem<USoulEconomy>()->Deposit(200);
        }
        if(TestFrame==87 && !Open)Toggle();
        if(TestFrame==84) Shot(TEXT("ShopReady.png"));
        if(TestFrame==88){
            auto Press=[this,&G](FKey K){NativeOnKeyDown(G,FKeyEvent(K,FModifierKeysState(),0,false,0,0));};
            Selected=0;
            Press(EKeys::Enter);Press(EKeys::Enter);Press(EKeys::Enter);Press(EKeys::Down);Press(EKeys::Enter);
            UE_LOG(LogTemp,Display,TEXT("SHOP buy %d"),Pawn->Protection[0]==20 && Pawn->Protection[1]==10 && Coins==80);
        }
        if(TestFrame==92)Shot(TEXT("ShopBought.png"));
        if(TestFrame==95 && Open)NativeOnKeyDown(G,FKeyEvent(EKeys::Escape,FModifierKeysState(),0,false,0,0));
        if(TestFrame==96){
            Pawn->SoulHealth=100;
            UGameplayStatics::ApplyDamage(Pawn,50,PC,Pawn,nullptr);
            UE_LOG(LogTemp,Display,TEXT("SHOP resume %d health %.0f"),!Open && !PC->bShowMouseCursor && !UGameplayStatics::IsGamePaused(this),Pawn->SoulHealth);
        }
        if(TestFrame==98)PC->ConsoleCommand(TEXT("quit"));
    }
#endif
}

#if WITH_EDITOR
void USoulHUD::RunEconomySmoke(const FGeometry& Geometry, AElementalFirstPersonCharacter& Pawn)
{
    auto* PC=GetOwningPlayer();
    auto* Economy=GetWorld()->GetSubsystem<USoulEconomy>();
    auto Check=[&](bool Result,const TCHAR* Test){
        UE_LOG(LogTemp,Display,TEXT("ECONOMY_SMOKE %s %s"),Result?TEXT("PASS"):TEXT("FAIL"),Test);
        if(!Result) PC->ConsoleCommand(TEXT("quit"));
        return Result;
    };
    auto Press=[&](FKey Key){
        NativeOnKeyDown(Geometry,FKeyEvent(Key,FModifierKeysState(),0,false,0,0));
    };
    auto SpawnEnemy=[&](const TCHAR* Variant,FVector Location){
        const FString Name=FString(TEXT("BP_Enemy"))+Variant;
        auto* Class=LoadClass<APawn>(nullptr,*FString::Printf(TEXT("/Game/VisualPolish/%s.%s_C"),*Name,*Name));
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        return Class?GetWorld()->SpawnActor<APawn>(Class,Location,FRotator::ZeroRotator,Params):nullptr;
    };
    auto SetReward=[](APawn* Enemy,int32 Amount){
        auto* Value=Enemy?FindFProperty<FIntProperty>(Enemy->GetClass(),TEXT("CoinDrop")):nullptr;
        if(Value)Value->SetPropertyValue_InContainer(Enemy,Amount);
        return Value!=nullptr;
    };
    const FVector Store(0,1030,310);
    const double Now=GetWorld()->GetTimeSeconds();
    switch(TestFrame)
    {
    case 0:
        if(!Pawn.ElementalWeapons->IsReady() || Now<1) return;
        Pawn.GetCharacterMovement()->DisableMovement();
        Pawn.SetActorLocation(Store);
        if(!Check(Economy->Balance()==0 && !Active && !Completed,TEXT("fresh run"))) return;
        if(!Check(!Economy->TryPurchase(Pawn,1,false,true,Pawn.GetActorLocation()).IsEmpty() &&
            Economy->Balance()==0,TEXT("insufficient funds"))) return;
        {
            const TCHAR* EnemyNames[]={TEXT("DemonNormal"),TEXT("DemonFast"),TEXT("AngelNormal"),TEXT("AngelFlying")};
            for(int32 Index=0;Index<4;++Index){
                auto* Enemy=SpawnEnemy(EnemyNames[Index],FVector(300+75*Index,-800,125));
                if(!Check(Enemy!=nullptr,TEXT("enemy class")))return;
                const float ExpectedHealth[]={100,60,150,80};
                double ActualHealth=-1;
                for(auto* Component:Enemy->GetComponents())
                    if(Component->GetClass()->GetName()==TEXT("BPC_Health_C"))
                        if(auto* Property=FindFProperty<FNumericProperty>(Component->GetClass(),TEXT("CurrentHealth")))
                            ActualHealth=Property->GetFloatingPointPropertyValue(Property->ContainerPtrToValuePtr<void>(Component));
                if(!Check(FMath::IsNearlyEqual(ActualHealth,double(ExpectedHealth[Index])),TEXT("configured enemy health")))return;
                UGameplayStatics::ApplyDamage(Enemy,5000,PC,&Pawn,nullptr);
                const int32 Totals[]={20,45,67,97};
                if(!Check(Economy->Balance()==Totals[Index],TEXT("immediate reward at distance")))return;
                if(IsValid(Enemy))USoulLootLibrary::DropEnemyCoins(Enemy);
                if(!Check(Economy->Balance()==Totals[Index],TEXT("no duplicate reward")))return;
            }
            auto* Removed=SpawnEnemy(TEXT("DemonNormal"),FVector(565,-800,125));
            if(!Check(Removed && Removed->Destroy(),TEXT("remove living enemy")))return;
            auto* Zero=SpawnEnemy(TEXT("AngelNormal"),FVector(640,-800,125));
            if(!Check(SetReward(Zero,0),TEXT("instance coin override")))return;
            UGameplayStatics::ApplyDamage(Zero,5000,PC,&Pawn,nullptr);
            if(!Check(Economy->Balance()==97 && Economy->Collected()==97,TEXT("four instant rewards, no duplicate, removal or zero payout")))return;
        }
        EconomySmokeTime=Now+.5;
        ++TestFrame;
        break;
    case 1:
    {
        if(Now<EconomySmokeTime)return;
        if(!Check(Economy->Balance()==97,TEXT("balance stays 97 without moving")))return;
        Pawn.SoulHealth=60;
        Toggle();
        Press(EKeys::Enter);
        if(!Check(Economy->Balance()==67 && Pawn.SoulHealth==85 && Pawn.MaxSoulHealth==125,TEXT("maximum HP purchase")))return;
        const FVector2D TabPosition=Geometry.LocalToAbsolute(Geometry.GetLocalSize()*.5+
            FVector2D(ShopTabX+ShopTabSpacing+8-380,ShopTabY+8-232)*UiScale(Geometry.GetLocalSize()));
        NativeOnMouseButtonDown(Geometry,FPointerEvent(0,TabPosition,TabPosition,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,0,FModifierKeysState()));
        if(!Check(ShopTab==1,TEXT("mouse selects weapon tab")))return;
        Press(EKeys::Left);
        if(!Check(ShopTab==0,TEXT("keyboard selects character tab")))return;
        Toggle();
        {
            auto* Enemy=SpawnEnemy(TEXT("DemonNormal"),FVector(300,-800,125));
            if(!Check(SetReward(Enemy,15),TEXT("override normal demon to 15")))return;
            UGameplayStatics::ApplyDamage(Enemy,5000,PC,&Pawn,nullptr);
            if(!Check(Economy->Balance()==82,TEXT("instant override payout")))return;
        }
        EconomySmokeTime=Now+.5;
        ++TestFrame;
        break;
    }
    case 2:
        if(Now<EconomySmokeTime)return;
        Toggle();
        Selected=1;
        Press(EKeys::Enter);
        if(!Check(Economy->Balance()==42,TEXT("regeneration purchase")))return;
        Toggle();
        Pawn.SetActorLocation(Store+FVector(0,0,3500));
        UGameplayStatics::ApplyDamage(&Pawn,10,PC,&Pawn,nullptr);
        EconomySmokeTime=Now+4;
        ++TestFrame;
        break;
    case 3:
        if(Now<EconomySmokeTime)return;
        if(!Check(FMath::IsNearlyEqual(Pawn.SoulHealth,75.f,.2f),TEXT("regeneration waits after damage")))return;
        EconomySmokeTime=Now+11;
        ++TestFrame;
        break;
    case 4:
        if(Now<EconomySmokeTime)return;
        UE_LOG(LogTemp,Display,TEXT("ECONOMY_SMOKE health after regeneration %.3f/%.3f"),Pawn.SoulHealth,Pawn.MaxSoulHealth);
        if(!Check(FMath::IsNearlyEqual(Pawn.SoulHealth,85.f,.6f),TEXT("ten seconds of regeneration")))return;
        Pawn.ReturnToHub();
        Check(Pawn.SoulHealth==125 && Economy->Balance()==42,TEXT("respawn retains upgrades and coins"));
        PC->ConsoleCommand(TEXT("quit"));
        ++TestFrame;
        break;
    default:
        break;
    }
}
#endif

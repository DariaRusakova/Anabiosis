#include "SoulHUD.h"
#include "Components/TextBlock.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "SanctuaryAudio.h"
#include "VisualPolish/VisualPolish.h"
#include "SoulLoadingScreen.h"
#include "MoviePlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "PortalSky.h"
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
    USanctuaryAudio::Play(GetWorld(),ConfirmExit && Index==0?TEXT("Back"):TEXT("Accept"),.5f);
    if(Index==2 && !ConfirmExit){TrainingSelected=true;Leaving=true;LoadStart=FPlatformTime::Seconds();GetOwningPlayer()->bShowMouseCursor=false;return;}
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
    if(auto* View=UGameViewportSubsystem::Get(PC->GetWorld()))
        View->OnWidgetAdded.AddUObject(UI,&USoulHUD::CapturePanel);
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PC,Found,UUserWidget::StaticClass(),true);
    for(auto* Panel:Found)UI->CapturePanel(Panel,nullptr);
}
#include "InputKeyEventArgs.h"
#include "UObject/StructOnScope.h"
namespace
{
float UiScale(FVector2D Size) { return FMath::Min(Size.X/1280.,Size.Y/720.); }
const TCHAR* SoulShopItemNames[]={TEXT("ОГНЕМЁТ"),TEXT("ВОДОМЁТ"),TEXT("ЗДОРОВЬЕ"),TEXT("ПОДАВЛЕНИЕ РЕГЕНЕРАЦИИ")};
const TCHAR* const QuestNames[]={TEXT("ЗАДАНИЕ АНГЕЛА"),TEXT("ЗАДАНИЕ ДЕМОНА"),TEXT("ПОРУЧЕНИЕ АНГЕЛА"),TEXT("ПОРУЧЕНИЕ ДЕМОНА"),TEXT("РАЗМИНКА"),TEXT("ДОВЕРИЕ ФРАКЦИЙ")};
int Cost(int Level) {return Level==1?30:70;}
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
        for(int row=0;row<(ConfirmExit?2:3);++row){
            const int i=ConfirmExit?row:row==1?2:row==2?1:0;
            float y=T+37+row*60;
            bool Focus=Selected==i;
            Frame(X-178,y,356,53,Focus?Color(0x97383c):Wine,Focus?Gold:Bronze);
            if(Focus){Gem(X-148,y+31,7,Gold);Gem(X+148,y+31,7,Gold);}
            const TCHAR* Label=i==2?TEXT("ОБУЧЕНИЕ"):i?(ConfirmExit?TEXT("ВЫЙТИ"):TEXT("ВЫХОД")):(ConfirmExit?TEXT("НАЗАД"):TEXT("ИГРАТЬ"));
            Text(X-(i==2?73:i?47:51),y+10,Label,19,Focus?Ivory:Ash);
        }
        Text(X-198,H-52,TEXT("SFX   Atelier Magicae  /  Nathan Gibson   ·   CC BY 4.0"),11,Ivory);
        Text(X-198,H-32,USanctuaryAudio::Muted()?TEXT("F10   Включить звук"):TEXT("F10   Выключить звук"),11,Ivory);
        Frame(X-204,Y+252,408,44,Ink,Bronze);
        Text(X-173,Y+263,TEXT("W / S    Выбор       ЛКМ / Enter    Выбрать"),13,Ivory);
        return L;
    }
    if(Pausing){
        Box(0,0,W,H,FLinearColor(.012,.003,.012,.8));
        Frame(X-234,Y-174,468,350,Wine,Bronze);
        Frame(X-224,Y-164,448,330,Ink,Gold);
        Frame(X-133,Y-190,266,62,Wine,Gold);
        Gem(X-98,Y-159,6,Gold);Gem(X+98,Y-159,6,Gold);
        Text(X-47,Y-177,TEXT("ПАУЗА"),23,Ivory);
        Text(X-155,Y-99,FString::Printf(TEXT("ЗДОРОВЬЕ   %d / %d"),FMath::CeilToInt(HP),int(MaxHP)),13,Ash);
        Seal(Coin,X+66,Y-103,2);
        Text(X+101,Y-100,FString::FromInt(Coins),15,Gold);
        for(int i=0;i<2;++i){
            const float T=Y-55+i*74;
            const bool Focus=Selected==i;
            Frame(X-172,T,344,56,Focus?Color(0x97383c):Wine,Focus?Gold:Bronze);
            if(Focus){Gem(X-143,T+28,6,Gold);Gem(X+143,T+28,6,Gold);}
            Text(X-(i?43:83),T+13,i?TEXT("ВЫЙТИ"):TEXT("ПРОДОЛЖИТЬ"),17,Focus?Ivory:Ash);
        }
        Text(X-157,Y+109,TEXT("Esc   Продолжить       W / S   Выбор"),13,Ash);
        return L;
    }
    // Original pixel portraits shared by the balance scale and journal.
    auto Portrait=[&](float CX,float CY,bool Angel,float P){
        static const char* Halo[]={
            "....ggggggg....","...g.......g...","....ggggggg....",
            ".......g.......","w....ggggg....w","www.gwwwwwg.www",
            ".wiwgkkkkkgwiw.","..wwgikkkigww..",".wiwgkikikgwiw.",
            "..iwgkkkkkgwi..","...i.gkkkg.i...","......gwg......",".......g......."};
        static const char* Horns[]={
            "g.............g","gg...........gg","ogg.........ggo",
            ".ogg..ooo..ggo.",".oorrrooorrroo.","..orrooooorro..",
            "..rrkkkkkkkrr..","..rkggkkkggkr..","...rkkgkgkkr...",
            "...rkkkkkkkr...","....rwkwkwr....",".....rkkkr.....","......ror......"};
        for(int Row=0;Row<13;Row++)for(int Col=0;Col<15;Col++){
            const char C=(Angel?Halo:Horns)[Row][Col];
            if(C=='.')continue;
            Box(CX+(Col-7.5f)*P,CY+(Row-6.5f)*P,P,P,
                C=='g'?Gold:C=='w'?Ivory:C=='i'?Ice:C=='r'?Color(0xb93333):C=='o'?Ember:Coal);
        }
    };
    auto Pennant=[&](float A,float B,FLinearColor Tint){
        Box(A,B,3,25,Tint);Box(A+3,B,17,5,Tint);
        Box(A+3,B+5,13,4,Tint);Box(A+3,B+9,17,5,Tint);
    };
    if(Ending){
        Box(0,0,W,H,FLinearColor(.012,.003,.012,.94));
        Frame(X-258,Y-120,516,240,Wine,Gold);
        Text(X-161,Y-75,TEXT("СПАСИБО ЗА ИГРУ"),26,Ivory);
        Text(X-186,Y-19,TEXT("Портал восстановлен. Страж повержен."),16,Gold);
        Frame(X-140,Y+48,280,45,Ink,Gold);
        Text(X-109,Y+58,TEXT("Enter   В главное меню"),14,Ivory);
        return L;
    }
    if(Journal){
        Box(0,0,W,H,FLinearColor(.012,.003,.012,.78));
        const float Left=X-380,Top=Y-232;
        Frame(Left-10,Top-8,780,478,Wine,Bronze);
        Frame(Left,Top,760,462,Ink,Gold);
        Frame(Left+24,Top-18,380,76,Wine,Gold);
        Pennant(Left+50,Top+8,Gold);
        Text(Left+91,Top+2,TEXT("ЖУРНАЛ ЗАДАНИЙ"),20,Ivory);
        Text(Left+540,Top+18,FString::Printf(TEXT("АКТИВНЫХ   %d"),QuestIds.Num()),14,Gold);
        if(QuestIds.IsEmpty()){
            Portrait(X-46,Y-54,true,4);Portrait(X+46,Y-54,false,4);
            Text(X-151,Y+2,TEXT("Нет активных заданий"),19,Ivory);
            Text(X-227,Y+50,TEXT("Поговорите с ангелом или демоном на острове."),14,Ash);
        }
        for(int32 I=0;I<QuestIds.Num();++I){
            const int32 Id=QuestIds[I];
            const bool Angel=Id%2==0, Focus=I==Selected, Pinned=Id==Tracked;
            const float A=Left+26,B=Top+66+I*54;
            Frame(A,B,708,50,Focus?Wine:Color(0x30222e),Focus?Gold:Bronze);
            if(Id<4)Portrait(A+44,B+25,Angel,2);
            else Gem(A+44,B+25,8,Gold);
            Text(A+88,B+3,QuestNames[Id],14,Angel?Ice:Ember);
            Text(A+88,B+25,QuestDetail[Id],13,Ivory);
            Frame(A+535,B+6,158,38,Pinned?Color(0x853333):Ink,Pinned?Gold:Bronze);
            Pennant(A+551,B+12,Pinned?Gold:Ash);
            Text(A+584,B+14,Pinned?TEXT("На экране"):TEXT("Отметить"),12,Pinned?Ivory:Ash);
        }
        if(QuestIds.Num()<=2 && QuestIds.IsValidIndex(Selected)){
            const int32 Id=QuestIds[Selected];
            Frame(Left+26,Top+265,708,109,Color(0x241b27),Bronze);
            Gem(Left+52,Top+290,6,Gold);
            Text(Left+71,Top+280,TEXT("НАГРАДА"),12,Gold);
            const FString Prize=Id>=4?TEXT("20 монет"):Id==0?Reward:Id==1?TEXT("Двойной прыжок и 25 репутации демонов"):
                Id==2?TEXT("Репутация ангелов"):TEXT("Репутация демонов");
            Text(Left+45,Top+307,Prize.IsEmpty()?TEXT("Двойной прыжок и 25 репутации ангелов"):Prize,15,Ivory);
            Text(Left+45,Top+342,Id<2?TEXT("+10 монет за каждое зачтённое убийство"):Id<4?TEXT("Поручения можно брать повторно."):TEXT(""),12,Ash);
        }
        Text(Left+32,Top+415,TEXT("W / S   Выбор      Enter / ЛКМ   Флажок"),13,Ash);
        Frame(Left+534,Top+400,199,46,Wine,Bronze);
        Text(Left+553,Top+412,TEXT("J / Esc   Закрыть"),13,Ivory);
        return L;
    }
    if(!Open){
        Frame(X-238,24,476,60,Ink,Bronze);
        Portrait(X-204,54,true,2);
        Portrait(X+204,54,false,2);
        Box(X-171,46,342,16,Coal);
        Box(X-168,49,336,10,Color(0x544150));
        const float Marker=X+TrustBalance*160;
        Box(FMath::Min(X,Marker),49,FMath::Abs(Marker-X),10,TrustBalance<0?Ice:Ember);
        for(int J=-5;J<=5;++J){
            const float A=X+32*J;
            if(J==0)Box(A-1,43,2,22,Gold);
            else Box(A-1,52,2,5,J<0?Ice:Ember);
        }
        Gem(Marker,54,12,Coal);
        Gem(Marker,54,9,Gold);
        Gem(Marker,54,5,Ivory);

        float OrderY=24;
        if(Hub.IsValid() && Hub->IsTraining()){
            static const TCHAR* Steps[]={
                TEXT("WASD  •  Подойдите к первой арке"),
                TEXT("Shift  •  Бегите 2 секунды"),
                TEXT("4  •  Выберите водомёт"),
                TEXT("Подойдите и стреляйте  •  ЛКМ"),
                TEXT("R  •  Перезарядите оружие"),
                TEXT("F  •  Подберите осколок"),
                TEXT("F  •  Вставьте осколок в арку"),
                TEXT("F  •  Начать основную игру")};
            static const TCHAR* Tips[]={
                TEXT("Пройдите вперёд под аркой."),
                TEXT("Удерживайте Shift на ходу."),
                TEXT("Вода опасна для демонов."),
                TEXT("Круг предупреждает о враге."),
                TEXT("Дождитесь конца перезарядки."),
                TEXT("Осколок на месте демона."),
                TEXT("В игре установка вызовет налёт."),
                TEXT("Соберите 3 части и убейте босса.")};
            const int Step=Hub->TrainingStep;
            Frame(20,24,340,111,Ink,Gold);
            Text(37,35,FString::Printf(TEXT("ОБУЧЕНИЕ    %d / %d"),Step+1,int32(UE_ARRAY_COUNT(Steps))),13,Gold);
            Text(37,65,Steps[Step],13,Ivory);
            Text(37,96,Tips[Step],11,Gold);
            OrderY=144;
        }
        else if(Hub.IsValid() && Hub->Gate.IsValid()){
            const bool Done=Hub->Installed==Hub->StageCount;
            Frame(25,24,348,54,Ink,Done?Gold:Bronze);
            Text(43,39,Done?TEXT("ПОРТАЛ ВОССТАНОВЛЕН"):FString::Printf(TEXT("ПОРТАЛ   %d / %d"),Hub->Installed,Hub->StageCount),13,Gold);
            if(Done)Gem(343,51,8,Gold);
            else for(int J=0;J<Hub->StageCount;++J)
                Gem(207+J*27,51,7,J<Hub->Installed?Gold:J==Hub->Installed && Hub->Carrying?Ice:Wine);
            OrderY=86;
        }
        const int32 Difference=Trust[1]-Trust[0];
        if(FMath::Abs(Difference)>=75){
            Frame(W-330,92,308,38,Ink,Difference>0?Ember:Ice);
            Text(W-319,101,Difference>0?TEXT("Порча  •  Получаемый урон +20%"):TEXT("Оковы  •  Скорость бега −20%"),12,Ivory);
        }
        if(Hub.IsValid() && Hub->RaidRemaining()>0){
            Frame(X-142,77,284,32,Ink,Ember);
            Text(X-123,83,FString::Printf(TEXT("НАЛЁТ   •   Осталось: %d"),Hub->RaidRemaining()),13,Ivory);
        }else if(Hub.IsValid() && Hub->HasBoss()){
            Frame(X-142,77,284,49,Ink,Ember);
            Text(X-115,82,Hub->IsAngelBoss()?TEXT("АНГЕЛ-СТРАЖ"):TEXT("ДЕМОН-СТРАЖ"),13,Ivory);
            Box(X-122,105,244,9,Wine);
            Box(X-122,105,244*Hub->BossHealthFraction(),9,Hub->IsAngelBoss()?Ice:Ember);
        }
        if(Tracked!=INDEX_NONE && QuestIds.Contains(Tracked)){
            Frame(25,OrderY,348,88,Ink,Bronze);
            Pennant(43,OrderY+13,Gold);
            Text(79,OrderY+14,QuestNames[Tracked],12,Tracked%2?Ember:Ice);
            Text(43,OrderY+48,QuestDetail[Tracked],12,Ivory);
            OrderY+=96;
        }
        Frame(25,OrderY,195,38,Ink,Bronze);
        Text(42,OrderY+9,FString::Printf(TEXT("[ J ]   Журнал   %d"),QuestIds.Num()),12,Gold);
        Frame(W-158,25,132,53,Ink,Bronze);
        Seal(Coin,W-145,32,3);
        Text(W-94,34,FString::FromInt(Coins),20,Ivory);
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
        const bool Ballistic=GunNumber==1 || GunNumber==2;
        Frame(W-337,H-111,286,81,Ink,Bronze);
        const FLinearColor Tint=Ballistic?Gold:Slot?Ice:Ember;
        const FString Weapon=Ballistic?(GunNumber==1?TEXT("АВТОМАТ"):TEXT("ПИСТОЛЕТ")):SoulShopItemNames[Slot];
        Text(W-318,H-101,FString::Printf(TEXT("%d    %s"),GunNumber,*Weapon),15,Tint);
        const FString Count=AmmoLine.IsValid()?AmmoLine->GetText().ToString():FString();
        const bool Empty=Count.StartsWith(TEXT("0 /"));
        Text(W-318,H-68,Count,16,Empty?Ember:Ivory);
        if(auto* C=Cast<AElementalFirstPersonCharacter>(Player.Get());C && C->ElementalWeapons->IsReloading()){
            Frame(W-337,H-156,286,43,Ink,Bronze);
            Text(W-319,H-149,TEXT("ПЕРЕЗАРЯДКА"),11,Gold);
            Box(W-318,H-128,246,5,Wine);
            Box(W-318,H-128,246*C->ElementalWeapons->ReloadAlpha(),5,Tint);
        }
        if(Empty)Text(W-190,H-65,TEXT("[ R ]"),13,Gold);
        else if(Ballistic)Text(W-194,H-64,GunNumber==1?TEXT("ВЕСПЕР"):TEXT("АРГЕНТ"),11,Ash);
        else{
            Text(W-163,H-99,FString::Printf(TEXT("УР. %d"),Levels[Slot]),11,Ash);
            for(int j=0;j<3;j++) Gem(W-186+j*19,H-55,6,j<Levels[Slot]?Gold:Wine);
        }
        if(Ballistic){
            Frame(W-100,H-102,72,63,Coal,Gold);
            for(int i=0;i<(GunNumber==1?3:1);i++){
                const float A=W-69+(GunNumber==1?(i-1)*15:0);
                Box(A,H-77,10,18,Gold);Box(A+2,H-83,6,6,Ivory);Box(A,H-57,10,3,Bronze);
            }
        }else Medallion(W-94,H-102,Slot?Water:Fire);
        if(!Offer){
            Box(X-2,Y-2,5,5,Coal);Box(X-1,Y-1,3,3,Ivory);
            FString Prompt=Near?TEXT("[ B ]   Открыть лавку"):TEXT("");
            if(Giver.IsValid() && GiverDistance<=300 && !Active && !Completed)Prompt=TEXT("[ E ]   Поговорить с ангелом");
            if(!Talk.IsEmpty())Prompt=Talk;
            if(Hub.IsValid() && Hub->Gate.IsValid()){
                const bool Done=Hub->Installed==Hub->StageCount;
                if(auto* Target=Hub->Objective(Player->GetActorLocation())){
                    const FVector Delta=Target->GetActorLocation()-Player->GetActorLocation();
                    if(Delta.Size()<=(Done || Hub->Carrying?340.:215.)){
                        if(Done)Prompt=Hub->CanExitGate()?TEXT("[ F ]   Войти в портал"):TEXT("Портал заперт");
                        else if(Hub->Carrying)Prompt=Hub->RaidRemaining()>0?TEXT("Сначала отбейте налёт"):TEXT("[ F ]   Установить деталь");
                        else Prompt=TEXT("[ F ]   Подобрать деталь");
                    }
                }
            }
            if(NoticeTime>0){
                Frame(X-156,H-130,312,40,Ink,Bronze);
                Text(X-120,H-121,Notice,13,Gold);
            }
            if(!Prompt.IsEmpty()){
                Frame(X-156,H-81,312,44,Ink,Gold);
                Gem(X-138,H-59,5,Gold);Gem(X+138,H-59,5,Gold);
                Text(X-120,H-70,Prompt,13,Ivory);
            }
        }
        return L;
    }
    Box(0,0,W,H,FLinearColor(.012,.003,.012,.72));
    X-=380; Y-=232;
    Frame(X-12,Y-6,784,480,Wine,Bronze);
    Frame(X,Y,760,462,Ink,Gold);
    for(float A:{X+16,X+744})for(float B:{Y+16,Y+446})Gem(A,B,6,Gold);
    Frame(X+28,Y-18,394,76,Wine,Gold);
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
        auto Label=[this](FName Id,const FString& Fallback){
            if(DemonOffer && DemonPanel.IsValid())
                if(auto* Line=Cast<UTextBlock>(DemonPanel->GetWidgetFromName(Id)))return Line->GetText().ToString();
            return Fallback;
        };
        if(DemonOffer)Seal(Fire,X+47,Y,3);
        else Wings(X+66,Y+18);
        Text(X+104,Y,Label(TEXT("ContractTitle"),TEXT("ЗАДАНИЕ АНГЕЛА")),20,Ivory);
        Text(X+543,Y+17,TEXT("ПЕРВЫЙ ДОГОВОР"),13,Gold);
        Text(X+36,Y+72,Label(TEXT("ContractSpeech"),TEXT("«Останови демонов. Взамен я дарую тебе второй прыжок».")),15,Ivory);
        Frame(X+28,Y+116,704,103,Wine,Gold);
        Medallion(X+49,Y+136,Skull);
        Text(X+134,Y+132,TEXT("ЦЕЛЬ"),12,Gold);
        Text(X+134,Y+159,Label(TEXT("DemonGoalText"),FString::Printf(TEXT("Победить %d демонов"),OfferGoal)),19,Ivory);
        Frame(X+28,Y+234,704,113,Color(0x30222e),Bronze);
        if(DemonOffer)Seal(Fire,X+61,Y+269,3);
        else Wings(X+80,Y+289);
        Text(X+134,Y+247,TEXT("НАГРАДА"),12,Gold);
        Text(X+134,Y+273,Label(TEXT("DemonRewardText"),Reward),15,Ivory);
        Text(X+134,Y+308,Label(TEXT("DCoinText"),TEXT("+10 монет за каждого зачтённого демона")),13,Ash);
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
    Text(X+103,Y, TEXT("ЛАВКА ДУШ"),20,Ivory);
    Seal(Coin,X+543,Y+15,3);Text(X+597,Y+20,FString::Printf(TEXT("%d МОНЕТ"),Coins),15,Gold);
    for(int i=0;i<4;i++){
        const float T=Y+80+69*i;
        const FString Why=Lock(i);
        const bool Focus=Selected==i,Enabled=Why.IsEmpty();
        const auto Accent=i?Ice:Ember;
        Frame(X+28,T,704,65,Focus?Wine:Color(0x30222e),Focus?Gold:Color(0x674554));
        if(Focus)Gem(X+29,T+33,8,Gold);
        if(i<2)Medallion(X+47,T+5,i?Water:Fire);
        else Gem(X+78,T+33,10,i==2?Ember:Ice);
        Text(X+128,T+7,SoulShopItemNames[i],14,Accent);
        const FString Detail=i<2?FString::Printf(TEXT("Защита %d%% с оружием в руках"),(Levels[i]-1)*10):
            i==2?FString::Printf(TEXT("Максимум %d ОЗ  •  +25 за уровень"),100+(Levels[i]-1)*25):
            FString::Printf(TEXT("Восстановление ОЗ врагов налёта: −%d%%"),(Levels[i]-1)*50);
        Text(X+128,T+34,Detail,12,Ivory);
        if(Levels[i]<3)Text(X+441,T+9,FString::Printf(TEXT("%d мон."),Cost(Levels[i])),13,Gold);
        Frame(X+526,T+6,184,30,Enabled?Color(Focus?0x97383c:0x602436):Ink,Enabled?Gold:Color(0x715461));
        Text(X+572,T+11,Levels[i]==3?TEXT("ПРЕДЕЛ"):TEXT("КУПИТЬ"),13,Enabled?Ivory:Ash);
        Text(X+528,T+43,Why,11,Ivory);
    }
    Text(X+36,Y+367,NoticeTime>0?Notice:TEXT("За каждое зачтённое убийство вы получаете 10 монет."),13,Gold);
    Text(X+36,Y+415,TEXT("W / S    Выбор         Enter    Купить"),13,Ash);
    Frame(X+525,Y+404,204,43,Wine,Bronze);
    Text(X+555,Y+414,TEXT("Esc    Закрыть"),13,Ivory);
    return L;
}


int32 USoulHUD::HitButton(FVector2D P) const
{
    if(Title){
        for(int row=0;row<(ConfirmExit?2:3);++row)
            if(FMath::Abs(P.X)<=178 && P.Y>=17+row*60 && P.Y<=70+row*60)
                return ConfirmExit?row:row==1?2:row==2?1:0;
        return -1;
    }
    if(Pausing){
        for(int i=0;i<2;i++)if(FMath::Abs(P.X)<=172 && P.Y>=-55+i*74 && P.Y<=1+i*74)return i;
        return -1;
    }
    P+=FVector2D(380,232);
    if(Journal){
        if(P.X>=534 && P.X<=733 && P.Y>=400 && P.Y<=446)return 6;
        for(int I=0;I<QuestIds.Num();++I)
            if(P.X>=26 && P.X<=734 && P.Y>=66+I*54 && P.Y<=116+I*54)return I;
        return -1;
    }
    if(Offer){
        if(P.Y>=395 && P.Y<=444){
            if(P.X>=35 && P.X<=370)return 0;
            if(P.X>=390 && P.X<=725)return 1;
        }
        return -1;
    }
    if(P.X>=525 && P.X<=729 && P.Y>=404 && P.Y<=450)return 4;
    for(int i=0;i<4;i++)
        if(P.X>=526 && P.X<=710 && P.Y>=86+i*69 && P.Y<=116+i*69)return i;
    return -1;
}
FReply USoulHUD::NativeOnMouseMove(const FGeometry& G,const FPointerEvent& E)
{
    if(!Open)return FReply::Unhandled();
    int i=HitButton((G.AbsoluteToLocal(E.GetScreenSpacePosition())-G.GetLocalSize()*.5)/UiScale(G.GetLocalSize()));
    if((Journal?QuestIds.IsValidIndex(i):i>=0 && i<(Title && !ConfirmExit?3:Title || Pausing || Offer?2:4)) && Selected!=i){
        Selected=i;
        USanctuaryAudio::Play(GetWorld(),TEXT("Hover"),.26f);
    }
    return FReply::Handled();
}
FReply USoulHUD::NativeOnMouseButtonDown(const FGeometry& G,const FPointerEvent& E)
{
    if(!Open)return FReply::Unhandled();
    if(Ending){
        const FVector2D Position=(G.AbsoluteToLocal(E.GetScreenSpacePosition())-G.GetLocalSize()*.5)/UiScale(G.GetLocalSize());
        if(E.GetEffectingButton()==EKeys::LeftMouseButton && FMath::Abs(Position.X)<=140 && Position.Y>=48 && Position.Y<=93)
            UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_Main_menu"));
        return FReply::Handled();
    }
    int i=HitButton((G.AbsoluteToLocal(E.GetScreenSpacePosition())-G.GetLocalSize()*.5)/UiScale(G.GetLocalSize()));
    if(Title && i<0)return FReply::Unhandled();
    if(E.GetEffectingButton()==EKeys::LeftMouseButton){
        if(Journal){
            if(i==6)Toggle();
            else ToggleFlag(i);
        }
        else if(Pausing && i>=0)PauseAction(i);
        else if(Title && i>=0)TitleAction(i);
        else if(Offer && i>=0)Answer(i==0);
        else if(i==4)Toggle();
        else if(i>=0 && Lock(i).IsEmpty())Buy(i);
    }
    return FReply::Handled();
}
FReply USoulHUD::NativeOnKeyDown(const FGeometry&,const FKeyEvent& Event)
{
    if(!Open)return FReply::Unhandled();
    const FKey K=Event.GetKey();
    if(Event.IsRepeat())return FReply::Handled();
    if(Ending){
        if(K==EKeys::Enter || K==EKeys::Escape || K==EKeys::SpaceBar)
            UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_Main_menu"));
        return FReply::Handled();
    }
    if(K==EKeys::F10){USanctuaryAudio::ToggleMute(GetWorld());return FReply::Handled();}
    if(K==EKeys::Up || K==EKeys::Down || K==EKeys::W || K==EKeys::S || K==EKeys::Tab ||
       (Offer && (K==EKeys::A || K==EKeys::D || K==EKeys::Left || K==EKeys::Right)))
        USanctuaryAudio::Play(GetWorld(),TEXT("Hover"),.26f);
    if(Journal){
        if(K==EKeys::Escape || K==EKeys::J)Toggle();
        else if(K==EKeys::Enter || K==EKeys::SpaceBar)ToggleFlag(Selected);
        else if(int N=QuestIds.Num()){
            if(K==EKeys::Up || K==EKeys::W)Selected=(Selected+N-1)%N;
            if(K==EKeys::Down || K==EKeys::S || K==EKeys::Tab)Selected=(Selected+1)%N;
        }
        return FReply::Handled();
    }
    if(Pausing){
        if(K==EKeys::Enter || K==EKeys::SpaceBar)PauseAction(Selected);
        else if(K==EKeys::Escape)PauseAction(0);
        else if(K==EKeys::Up || K==EKeys::Down || K==EKeys::W || K==EKeys::S || K==EKeys::Tab)Selected=1-Selected;
        return FReply::Handled();
    }
    if(Title){
        if(K==EKeys::Enter || K==EKeys::SpaceBar)TitleAction(Selected);
        else if(K==EKeys::Escape)TitleAction(ConfirmExit?0:1);
        else if(K==EKeys::Up || K==EKeys::W)Selected=ConfirmExit?1-Selected:(Selected+1)%3;
        else if(K==EKeys::Down || K==EKeys::S || K==EKeys::Tab)Selected=ConfirmExit?1-Selected:(Selected+2)%3;
        return FReply::Handled();
    }
    if(Offer){
        if(K==EKeys::Escape || K==EKeys::N)Answer(false);
        else if(K==EKeys::Enter)Answer(Selected==0);
        else if(K==EKeys::A || K==EKeys::Left)Selected=0;
        else if(K==EKeys::D || K==EKeys::Right)Selected=1;
        else if(K==EKeys::Tab)Selected=1-Selected;
        return FReply::Handled();
    }
    if(K==EKeys::Escape || K==EKeys::B)Toggle();
    else if(K==EKeys::Enter)Buy(Selected);
    else if(K==EKeys::Up || K==EKeys::W)Selected=(Selected+3)%4;
    else if(K==EKeys::Down || K==EKeys::S || K==EKeys::Tab)Selected=(Selected+1)%4;
    return FReply::Handled();
}
void USoulHUD::CapturePanel(UWidget* Widget,ULocalPlayer* Local)
{
    auto* Panel=Cast<UUserWidget>(Widget);
    if(!Panel || Panel==this || Panel->GetWorld()!=GetWorld() ||
        (Local && Local!=GetOwningLocalPlayer()) ||
        (Panel->GetOwningPlayer() && Panel->GetOwningPlayer()!=GetOwningPlayer()))return;
    const FName Kind=Panel->GetClass()->GetFName();
    if(Kind==TEXT("WBP_Ammo_C")){
        // The same canvas owns hit markers and damage arcs. Only replace the counter.
        if(auto* Counter=Cast<UTextBlock>(Panel->GetWidgetFromName(TEXT("AmmoLine")))){
            AmmoLine=Counter;
            Counter->SetRenderOpacity(0);
            if(auto* Plate=Panel->GetWidgetFromName(TEXT("AmmoBacking")))Plate->SetRenderOpacity(0);
        }
        return;
    }
    if(Kind==TEXT("WBP_Pause_C")){
        if(!Panel->GetWidgetFromName(TEXT("ResumeButton")) || !Panel->GetWidgetFromName(TEXT("ExitButton")))return;
        PausePanel=Panel;
        Panel->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    else if(Kind==TEXT("WBP_DemonOffer_C")) DemonPanel=Panel;
    else if(Kind==TEXT("WBP_DemonTracker_C") || Kind==TEXT("WBP_AngelOrders_C") || Kind==TEXT("WBP_DemonOrders_C")){
        Orders.Add(Kind,Panel);
    }
    else return;
    Panel->SetRenderOpacity(0);
}
void USoulHUD::SyncPanels(APlayerController* PC)
{
    if(ReleaseKey.IsValid()){
        PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,ReleaseKey,IE_Released,FPlatformTime::Cycles64()));
        ReleaseKey=FKey();
    }
    if(PausePanel.IsValid() && !PausePanel->IsInViewport())PausePanel.Reset();
    const bool Pause=PausePanel.IsValid() && PausePanel->IsVisible();
    const bool Demon=!Pause && DemonPanel.IsValid() && DemonPanel->IsInViewport() && DemonPanel->IsVisible();
    if(Pause==Pausing && Demon==DemonOffer)return;
    if(Open && !Pausing && !DemonOffer)return;
    Pausing=Pause;
    DemonOffer=Demon;
    Open=Pause || Demon;
    Offer=Demon;
    if(Open){
        Selected=0;
        if(auto* C=Cast<AElementalFirstPersonCharacter>(Player.Get()))C->ElementalWeapons->CancelForMenu();
        PC->bShowMouseCursor=true;
        SetVisibility(ESlateVisibility::Visible);
        PC->SetInputMode(FInputModeGameAndUI().SetWidgetToFocus(TakeWidget()).SetHideCursorDuringCapture(false));
        SetKeyboardFocus();
        USanctuaryAudio::Play(GetWorld(),TEXT("Accept"),.43f);
    }else{
        SetVisibility(ESlateVisibility::HitTestInvisible);
        PC->bShowMouseCursor=false;
        PC->SetInputMode(FInputModeGameOnly());
    }
}
void USoulHUD::PauseAction(int32 Index)
{
    auto* Panel=PausePanel.Get();
    if(!Panel)return;
    if(auto* Button=Cast<UButton>(Panel->GetWidgetFromName(Index?TEXT("ExitButton"):TEXT("ResumeButton")))){
        USanctuaryAudio::Play(GetWorld(),Index?TEXT("Back"):TEXT("Accept"),.45f);
        Button->OnClicked.Broadcast();
    }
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
        Reward=TEXT("Двойной прыжок и 25 репутации ангелов");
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
    if(DemonOffer){
        if(ReleaseKey.IsValid())return;
        // The contract Blueprint consumes Enter/N on its next tick.
        ReleaseKey=Accept?EKeys::Enter:EKeys::N;
        GetOwningPlayer()->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,ReleaseKey,IE_Pressed,FPlatformTime::Cycles64()));
        USanctuaryAudio::Play(GetWorld(),Accept?TEXT("Accept"):TEXT("Back"),.44f);
        return;
    }
    if(auto* PC=GetOwningPlayer())
        if(auto* H=PC->GetHUD())H->NotifyHitBoxClick(Accept && Giver.IsValid()?TEXT("Yes"):TEXT("No"));
    Offer=false;
    Toggle();
}
void USoulHUD::ToggleFlag(int32 Row)
{
    if(!Journal || !QuestIds.IsValidIndex(Row))return;
    Selected=Row;
    Tracked=Tracked==QuestIds[Row]?INDEX_NONE:QuestIds[Row];
    USanctuaryAudio::Play(GetWorld(),Tracked==INDEX_NONE?TEXT("Back"):TEXT("Accept"),.45f);
}
void USoulHUD::Toggle()
{
    APlayerController* PC=GetOwningPlayer();
    if(!PC)return;
    if(!Open){
        if((!Near && !Offer && !Journal && !Ending) || UGameplayStatics::IsGamePaused(this))return;
        if(auto* C=Cast<AElementalFirstPersonCharacter>(Player.Get())) C->ElementalWeapons->CancelForMenu();
        if(!PC->SetPause(true))return;
        Open=true;
        USanctuaryAudio::Play(GetWorld(),TEXT("Accept"),.43f);
        Selected=Journal?FMath::Max(0,QuestIds.IndexOfByKey(Tracked)):(Offer?0:Slot);
        NoticeTime=0;
        SetVisibility(ESlateVisibility::Visible);
        PC->bShowMouseCursor=true;
        PC->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(TakeWidget()).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
        SetKeyboardFocus();
    }else{
        USanctuaryAudio::Play(GetWorld(),TEXT("Back"),.38f);
        Open=false;
        Journal=false;
        PC->SetPause(false);
        PC->bShowMouseCursor=false;
        PC->SetInputMode(FInputModeGameOnly());
        SetVisibility(ESlateVisibility::HitTestInvisible);
    }
}
FString USoulHUD::Lock(int32 I) const
{
    if(Levels[I]>=3)return TEXT("Максимальный уровень");
    if(I<2 && !Completed)return TEXT("Пройдите квест ангела");
    if(Coins<Cost(Levels[I]))return FString::Printf(TEXT("Не хватает %d мон."),Cost(Levels[I])-Coins);
    return {};
}
void USoulHUD::Buy(int32 I)
{
    if(!Open || !Near || !Player.IsValid() || I<0 || I>=4 || !Lock(I).IsEmpty())return;
    USanctuaryAudio::Play(GetWorld(),TEXT("Accept"),.48f);
    Coins-=Cost(Levels[I]);
    ++Levels[I];
    if(auto* Pawn=Cast<AElementalFirstPersonCharacter>(Player.Get())){
        if(I<2)Pawn->Protection[I]=Levels[I]-1;
        else if(I==2){
            Pawn->SoulMaxHealth+=25.f;
            Pawn->SoulHealth=FMath::Min(Pawn->SoulMaxHealth,Pawn->SoulHealth+25.f);
        }else if(Hub.IsValid())Hub->EnemyRegenSuppression=Levels[I]-1;
    }
    Notice=FString::Printf(TEXT("%s   •   Уровень %d"),SoulShopItemNames[I],Levels[I]);
    NoticeTime=2;
}
void USoulHUD::NativeDestruct()
{
    if(MenuPointer && FSlateApplication::IsInitialized()){
        FSlateApplication::Get().UnregisterInputPreProcessor(MenuPointer);
        MenuPointer.Reset();
    }
    if(auto* View=UGameViewportSubsystem::Get(GetWorld()))View->OnWidgetAdded.RemoveAll(this);
    if(Open && !Title && !DemonOffer && !Pausing && !Ending)Toggle();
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
            if(TrainingSelected)UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_Tutorial"));
            else PlayButton->OnClicked.Broadcast();
        }
        return;
    }
    if(Title){
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("LessonReview")) && ++TestFrame==20)TitleAction(2);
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
            if(TestFrame==24){if(Mouse)Click(2);else {Key(EKeys::Up);Key(EKeys::Enter);}}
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
    if(Player.Get()!=Pawn){
        Player=Pawn;
        for(int I=0;I<2;I++)Pawn->Protection[I]=Levels[I]-1;
        for(TActorIterator<AActor> It(GetWorld());It;++It)
            {
                if(It->ActorHasTag(TEXT("SoulShop")))Shop=*It;
                if(auto* Director=Cast<AVisualPolishDirector>(*It))Hub=Director;
                if(It->GetClass()->GetName()==TEXT("BP_QuestAngel_C")) Giver=*It;
            }
    }
    GunNumber=Pawn->ElementalWeapons->CurrentGun();
    Slot=Pawn->ElementalWeapons->EquippedSlot();
    if(Ending){
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("RepairReview"))){
            if(++TestFrame==10)
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("GateEnding.png"),true,false);
            if(TestFrame==40)PC->ConsoleCommand(TEXT("quit"));
        }
#endif
        return;
    }
    HP=Pawn->SoulHealth;
    MaxHP=Pawn->SoulMaxHealth;
    SyncPanels(PC);
    NoticeTime-=DT;
    Distance=Shop.IsValid()?FVector::Distance(Pawn->GetActorLocation(),Shop->GetActorLocation()):MAX_flt;
    Near=Distance<=315;
    if(!Open){
        if(AHUD* H=PC->GetHUD()){
            auto Num=[H](FName Key){auto* P=FindFProperty<FIntProperty>(H->GetClass(),Key);return P?P->GetPropertyValue_InContainer(H):0;};
            auto Flag=[H](FName Key){auto* P=FindFProperty<FBoolProperty>(H->GetClass(),Key);return P && P->GetPropertyValue_InContainer(H);};
            H->bShowHUD=false;
            AVisualPolishDirector::ReadFactionTrust(H,Trust[0],Trust[1]);
            Pawn->TrustDelta=Trust[1]-Trust[0];
            const float Balance=FMath::Clamp(Pawn->TrustDelta/100.f,-1.f,1.f);
            TrustBalance=Initialized?FMath::FInterpTo(TrustBalance,Balance,DT,12.f):Balance;
            Active=Flag(TEXT("QuestActive"));
            Completed|=Flag(TEXT("QuestComplete"));
            GiverDistance=Giver.IsValid()?FVector::Dist(Pawn->GetActorLocation(),Giver->GetActorLocation()):0.f;

            Goals[0]=Num(TEXT("AngelsRequired"));Goals[1]=Num(TEXT("DemonsRequired"));
            Kills[0]=Num(TEXT("AngelsKilled"));Kills[1]=Num(TEXT("DemonsKilled"));
            // Stable IDs are independent of the order in which contracts are accepted.
            QuestIds.Reset();
            Talk.Reset();
            if(Active && !Completed){
                QuestIds.Add(0);
                QuestDetail[0].Reset();
                for(int I=0;I<2;++I)if(Goals[I]>0){
                    if(!QuestDetail[0].IsEmpty())QuestDetail[0]+=TEXT("   ");
                    QuestDetail[0]+=FString::Printf(TEXT("%s  %d / %d"),I?TEXT("Демоны"):TEXT("Ангелы"),Kills[I],Goals[I]);
                }
            }
            const FName Sources[]={TEXT("WBP_DemonTracker_C"),TEXT("WBP_AngelOrders_C"),TEXT("WBP_DemonOrders_C")};
            const bool Accepted[]={Flag(TEXT("DemonAccepted")),Flag(TEXT("AngelLoopActive")),Flag(TEXT("DemonLoopActive"))};
            for(int I=0;I<3;++I){
                auto* Panel=Orders.FindRef(Sources[I]).Get();
                auto* Line=Panel?Cast<UTextBlock>(Panel->GetWidgetFromName(TEXT("DemonLine"))):nullptr;
                if(!Accepted[I]){
                    if(!Line || !Panel->IsInViewport() || !Panel->IsVisible() || !Line->IsVisible())continue;
                    const FString Value=Line->GetText().ToString();
                    if(Value.Contains(TEXT("[F]")))Talk=TEXT("[ F ]   Принять поручение");
                    else if(Value.Contains(TEXT("[ E ]")) || Value.Contains(TEXT("[E]")))
                        Talk=I==1?TEXT("[ E ]   Поговорить с ангелом"):TEXT("[ E ]   Поговорить с демоном");
                    continue;
                }
                const int Id=I+1;
                QuestIds.Add(Id);
                FString& Detail=QuestDetail[Id];
                if(I==0){
                    FString Heading,Progress;
                    if(Line && Line->GetText().ToString().Split(TEXT("•"),&Heading,&Progress) && Progress.Contains(TEXT("/")))
                        Detail=Progress.TrimStartAndEnd();
                    else Detail=FString::Printf(TEXT("Ангелы  %d"),Num(TEXT("DemonProgress")));
                }else{
                    // The Blueprint supplies the current ground/flying objective and its quota.
                    FString Value=Line?Line->GetText().ToString():FString();
                    int32 Start=Value.Find(TEXT("В бою"));
                    if(Start>=0)Value.RightChopInline(Start+5);
                    Value.ReplaceInline(TEXT("\r"),TEXT(" "));
                    Value.ReplaceInline(TEXT("\n"),TEXT(" "));
                    Value.TrimStartAndEndInline();
                    Value.ReplaceInline(TEXT("Летающие "),I==1?TEXT("Летающие демоны "):TEXT("Летающие ангелы "));
                    Value.ReplaceInline(TEXT("Наземные "),I==1?TEXT("Наземные демоны "):TEXT("Наземные ангелы "));
                    Detail=Value.IsEmpty() || Value.Contains(TEXT("[F]"))?
                        (I==1?TEXT("Победить демонов"):TEXT("Победить ангелов")):Value;
                }
            }
            int Earned=0;
            if(Hub.IsValid() && Hub->Gate.IsValid()){
                if(Pawn->SprintSeconds>=8.f){
                    if(!SprintRewarded){SprintRewarded=true;Earned+=20;}
                }else{
                    QuestIds.Add(4);
                    QuestDetail[4]=FString::Printf(TEXT("Бегите с Shift   %d / 8 с"),FMath::FloorToInt(Pawn->SprintSeconds));
                }
                const int32 Reputation=FMath::Max(Trust[0],Trust[1]);
                if(Reputation>=100){
                    if(!TrustRewarded){TrustRewarded=true;Earned+=20;}
                }else{
                    QuestIds.Add(5);
                    QuestDetail[5]=FString::Printf(TEXT("Заработайте доверие одной из фракций   %d / 100"),Reputation);
                }
                Earned+=10*FMath::Max(0,Hub->DefeatedRaiders-PaidRaidKills);
                PaidRaidKills=Hub->DefeatedRaiders;
            }
            if(!QuestIds.Contains(Tracked))Tracked=INDEX_NONE;
            for(int I=0;I<2;I++){
                if(Initialized)Earned+=10*FMath::Max(0,Kills[I]-Previous[I]);
                Previous[I]=Kills[I];
            }
            Initialized=true;
            if(Earned){
                Coins+=Earned;
                Notice=FString::Printf(TEXT("+%d монет"),Earned);
                NoticeTime=1.6f;
            }
        }
        if(Hub.IsValid() && Hub->Gate.IsValid() && !PC->bShowMouseCursor && !UGameplayStatics::IsGamePaused(this) && PC->WasInputKeyJustPressed(EKeys::F))
        {
            if(Hub->Installed==Hub->StageCount && FVector::Dist(Pawn->GetActorLocation(),Hub->Gate->GetActorLocation())<340)
            {
                if(Hub->CanExitGate()){
                    Ending=true;
                    Toggle();
                    return;
                }
                Notice=Hub->RaidRemaining()>0?TEXT("Отбейте последний налёт"):TEXT("Победите стража портала");
                NoticeTime=2.f;
            }
            if(Hub->InteractGate(Pawn))
            {
                Notice=Hub->Carrying?TEXT("Деталь получена"):Hub->Installed==Hub->StageCount?TEXT("Портал восстановлен"):TEXT("Деталь установлена");
                NoticeTime=1.45f;
            }
        }
        if(PC->WasInputKeyJustPressed(EKeys::J) && !PC->bShowMouseCursor){
            Journal=true;
            Toggle();
            if(!Open)Journal=false;
        }
        if(!Open && PC->WasInputKeyJustPressed(EKeys::E))OpenQuest();
        if(!Open && Near && PC->WasInputKeyJustPressed(EKeys::B)) Toggle();
    }
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("JournalReview"))){
        ++TestFrame;
        auto Input=[PC](FKey K,bool Down){PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,K,Down?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));};
        auto Key=[this,&G](FKey K){NativeOnKeyDown(G,FKeyEvent(K,FModifierKeysState(),0,false,0,0));};
        if(TestFrame==4){
            Pawn->GetCharacterMovement()->DisableMovement();
            Pawn->SetCanBeDamaged(false);
        }
        for(int I:{7,42,59,75}){
            if(TestFrame==I)Input(EKeys::J,true);
            if(TestFrame==I+2)Input(EKeys::J,false);
        }
        if(TestFrame==13 || TestFrame==53 || TestFrame==81)Key(EKeys::J);
        if(TestFrame==16 || TestFrame==28)Pawn->SetActorLocation(FVector(TestFrame==16?-510:510,-1230,104));
        if(TestFrame==20 || TestFrame==32)Input(EKeys::E,true);
        if(TestFrame==22 || TestFrame==34)Input(EKeys::E,false);
        if(TestFrame==24 || TestFrame==36)Key(EKeys::Enter);
        if(TestFrame==46 || TestFrame==78)Key(EKeys::Enter);
        if(TestFrame==63){
            const auto P=G.LocalToAbsolute(G.GetLocalSize()*.5+FVector2D(252,-39)*UiScale(G.GetLocalSize()));
            NativeOnMouseButtonDown(G,FPointerEvent(0,P,P,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,0,FModifierKeysState()));
        }
        if(TestFrame==67)Key(EKeys::Escape);
        if(TestFrame==11 || TestFrame==40 || TestFrame==50 || TestFrame==56 || TestFrame==65 || TestFrame==71 || TestFrame==84){
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Journal%d.png"),TestFrame),true,false);
            UE_LOG(LogTemp,Display,TEXT("JOURNAL %d open=%d count=%d tracked=%d paused=%d"),TestFrame,Journal,QuestIds.Num(),Tracked,UGameplayStatics::IsGamePaused(this));
        }
        if(TestFrame==86 || TestFrame==88)Input(EKeys::J,TestFrame==86);
        if(TestFrame==90){Key(EKeys::Down);Key(EKeys::Enter);Key(EKeys::J);}
        if(TestFrame>=93 && TestFrame<113){
            if(auto* HUD=PC->GetHUD())if(auto* Fn=HUD->FindFunction(TEXT("ReportAngelKill"))){
                FStructOnScope Args(Fn);
                HUD->ProcessEvent(Fn,Args.GetStructMemory());
            }
        }
        if(TestFrame==117 || TestFrame==119)Input(EKeys::F,TestFrame==117);
        if(TestFrame==124 || TestFrame==126)Input(EKeys::J,TestFrame==124);
        if(TestFrame==115 || TestFrame==129){
            UE_LOG(LogTemp,Display,TEXT("JOURNAL %d count=%d tracked=%d repeat=%d"),TestFrame,QuestIds.Num(),Tracked,QuestIds.Contains(3));
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Journal%d.png"),TestFrame),true,false);
        }
        if(TestFrame==137)PC->ConsoleCommand(TEXT("quit"));
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("PanelReview"))){
        ++TestFrame;
        auto Key=[PC](FKey K,bool Down){PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,K,Down?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));};
        auto Click=[this,&G](double X,double Y){
            const auto P=G.LocalToAbsolute(G.GetLocalSize()*.5+FVector2D(X,Y)*UiScale(G.GetLocalSize()));
            NativeOnMouseButtonDown(G,FPointerEvent(0,P,P,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,0,FModifierKeysState()));
        };
        if(TestFrame==9){
            Pawn->GetCharacterMovement()->DisableMovement();
            Pawn->SetCanBeDamaged(false);
            Pawn->SetActorLocation(FVector(510,-1230,104));
        }
        if(TestFrame==20 || TestFrame==22 || TestFrame==39 || TestFrame==41)Key(EKeys::E,TestFrame==20 || TestFrame==39);
        if(TestFrame==32)NativeOnKeyDown(G,FKeyEvent(EKeys::Escape,FModifierKeysState(),0,false,0,0));
        if(TestFrame==37)UE_LOG(LogTemp,Display,TEXT("PANEL decline=%d"),!Open && !DemonOffer);
        if(TestFrame==44)Click(-180,186);
        if(TestFrame==50 || TestFrame==52)Key(EKeys::Escape,TestFrame==50);
        if(TestFrame==62)Click(0,-25);
        if(TestFrame==65)UE_LOG(LogTemp,Display,TEXT("PANEL resume=%d"),!Open && !UGameplayStatics::IsGamePaused(this));
        if(TestFrame>=66 && TestFrame<86){
            auto* HUD=PC->GetHUD();
            if(UFunction* Fn=HUD->FindFunction(TEXT("ReportAngelKill"))){
                FStructOnScope Args(Fn);
                HUD->ProcessEvent(Fn,Args.GetStructMemory());
            }
        }
        if(TestFrame==7 || TestFrame==16 || TestFrame==30 || TestFrame==48 || TestFrame==60 || TestFrame==92){
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Panel%d.png"),TestFrame),true,false);
            UE_LOG(LogTemp,Display,TEXT("PANEL frame=%d pause=%d offer=%d progress=%d coins=%d"),TestFrame,Pausing,DemonOffer,Kills[0],Coins);
        }
        if(TestFrame==96 || TestFrame==98)Key(EKeys::F,TestFrame==96);
        if(TestFrame==104)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Panel104.png"),true,false);
        if(TestFrame==110)PC->ConsoleCommand(TEXT("quit"));
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("DirectHUDTest")) && ++TestFrame==24){
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PC,Widgets,StaticClass(),true);
        UE_LOG(LogTemp,Display,TEXT("DIRECT map=%s count=%d visible=%d"),*GetWorld()->GetMapName(),Widgets.Num(),IsVisible());
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("SprintReview")) && Hub.IsValid() && Hub->Gate.IsValid()){
        static constexpr float Finish=8.f;
        if(TestFrame==0){
            Pawn->SetCanBeDamaged(false);
            Pawn->SetActorLocation(FVector(0,-2050,110));
            TestFrame=1;
        }
        if(!PC->IsInputKeyDown(EKeys::LeftShift))
            PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::LeftShift,IE_Pressed,FPlatformTime::Cycles64()));
        if(Pawn->SprintSeconds<Finish && GetWorld()->GetTimeSeconds()<22.f){
            const float X=Pawn->GetActorLocation().X;
            if(X>380)TestFrame=2;
            if(X<-380)TestFrame=1;
            Pawn->AddMovementInput(FVector::ForwardVector,TestFrame==1?1.f:-1.f);
        }else{
            const bool Passed=SprintRewarded && !QuestIds.Contains(4) && Coins>=20;
            UE_LOG(LogTemp,Display,TEXT("SPRINT passed=%d seconds=%.1f coins=%d shift=%d speed=%.1f pos=%s"),Passed,
                Pawn->SprintSeconds,Coins,PC->IsInputKeyDown(EKeys::LeftShift),Pawn->GetVelocity().Size2D(),*Pawn->GetActorLocation().ToString());
            ensureAlways(Passed);
            PC->ConsoleCommand(TEXT("quit"));
        }
    }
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
            Pawn->SetActorLocation(Giver.IsValid()?Giver->GetActorLocation()+FVector(0,-210,100):Pawn->GetActorLocation());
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
            Pawn->SetActorLocation(Shop.IsValid()?Shop->GetActorLocation()+FVector(0,-200,100):Pawn->GetActorLocation());
        }
        if(TestFrame==38) Shot(TEXT("ShopHUD.png"));
        if(TestFrame==42)Key(EKeys::B,true);
        if(TestFrame==45){Buy(0); UE_LOG(LogTemp,Display,TEXT("SHOP locked %d"),Open && Levels[0]==1);}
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
            const int SavedBalance=Coins;
            Coins=20;Buy(1);
            UE_LOG(LogTemp,Display,TEXT("SHOP funds %d"),Levels[1]==1 && Coins==20 && Completed);
            Coins=SavedBalance;
        }
        if(TestFrame==84) Shot(TEXT("ShopReady.png"));
        if(TestFrame==88){
            auto Press=[this,&G](FKey K){NativeOnKeyDown(G,FKeyEvent(K,FModifierKeysState(),0,false,0,0));};
            const int32 Before=Coins;
            Selected=0;
            Press(EKeys::Enter);Press(EKeys::Enter);Press(EKeys::Enter);Press(EKeys::Down);Press(EKeys::Enter);
            UE_LOG(LogTemp,Display,TEXT("SHOP buy %d"),Levels[0]==3 && Levels[1]==2 && Coins==Before-130);
            const int32 Currency=Coins;
            Press(EKeys::Down);Press(EKeys::Enter);
            Press(EKeys::Down);Press(EKeys::Enter);
            const bool Upgraded=Pawn->SoulMaxHealth==125.f && Hub.IsValid() && Hub->EnemyRegenSuppression==1 && Coins==Currency-60;
            UE_LOG(LogTemp,Display,TEXT("SHOP survival=%d maxhp=%.0f suppression=%d trustquest=%d"),Upgraded,Pawn->SoulMaxHealth,
                Hub.IsValid()?Hub->EnemyRegenSuppression:0,TrustRewarded);
            ensureAlways(Upgraded && TrustRewarded);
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

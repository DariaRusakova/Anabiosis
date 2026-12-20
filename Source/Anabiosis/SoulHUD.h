#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SoulHUD.generated.h"

UCLASS()
class USoulHUD : public UUserWidget
{
    GENERATED_BODY()
public:
    static void ShowTitle(APlayerController* PC);
    static void Attach(APlayerController* PC);
    virtual void NativeTick(const FGeometry&,float) override;
    virtual void NativeDestruct() override;
    virtual int32 NativePaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32,const FWidgetStyle&,bool) const override;
    virtual FReply NativeOnKeyDown(const FGeometry&,const FKeyEvent&) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry&,const FPointerEvent&) override;
    virtual FReply NativeOnMouseMove(const FGeometry&,const FPointerEvent&) override;
private:
    UPROPERTY(Transient) FSlateBrush Backdrop;
    UPROPERTY(Transient) TObjectPtr<class UButton> PlayButton;
    UPROPERTY(Transient) TObjectPtr<class UButton> ExitButton;
    TSharedPtr<class IInputProcessor> MenuPointer;
    bool Title=false, ConfirmExit=false, Leaving=false;
    double LoadStart=0;
    int32 LoadFrames=0;
    void TitleAction(int32 Index);
    int32 TestFrame=0;
    void Toggle();
    bool Journal=false;
    void CloseJournal(bool Accept);
    void OpenQuest();
    void Answer(bool Accept);
    int32 OfferGoal=0;
    FString Reward;
    void Buy(int32 Index);
    FVector ShopLocation() const;
    int32 HitButton(FVector2D) const;
    TWeakObjectPtr<APawn> Player;
    TWeakObjectPtr<AActor> Portal, Giver;
    float GiverDistance=0;
    int32 Trust[2]={};
    int32 Coins=0, Kills[2]={}, Goals[2]={}, Slot=0, Selected=0, ShopTab=0;
    int64 SeenLoot=0, LootNotice=0;
    float LootNoticeTime=0;
    bool bRegenerating=false;
#if WITH_EDITOR
    double EconomySmokeTime=0;
    void RunEconomySmoke(const FGeometry& Geometry, class AElementalFirstPersonCharacter& Pawn);
#endif
    float HP=100, MaxHP=100, Distance=0, NoticeTime=0;
    bool Open=false, Near=false, Completed=false, Active=false, Offer=false;
    FString Notice;
    TWeakObjectPtr<class APortalObjective> EscapeObjective;
    FString EscapeStatus, EscapePrompt;
    double QuestNoticeUntil=0;
    float EndingTime = 0;
    bool bEnding = false;
    bool bDefeated = false;
};

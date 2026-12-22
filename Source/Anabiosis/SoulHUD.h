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
    bool Title=false, ConfirmExit=false, Leaving=false, Ending=false;
    double LoadStart=0;
    int32 LoadFrames=0;
    void TitleAction(int32 Index);
    bool TrainingSelected=false;
    int32 TestFrame=0;
    void Toggle();
    void CapturePanel(UWidget* Widget,ULocalPlayer* Local);
    void SyncPanels(APlayerController* PC);
    void PauseAction(int32 Index);
    TWeakObjectPtr<UUserWidget> PausePanel,DemonPanel;
    TWeakObjectPtr<class UTextBlock> AmmoLine;
    TMap<FName,TWeakObjectPtr<UUserWidget>> Orders;
    FKey ReleaseKey;
    bool Pausing=false,DemonOffer=false;
    void OpenQuest();
    void Answer(bool Accept);
    int32 OfferGoal=0;
    FString Reward;
    void Buy(int32 Index);
    FString Lock(int32 Index) const;
    int32 HitButton(FVector2D) const;
    TWeakObjectPtr<APawn> Player;
    TWeakObjectPtr<AActor> Shop, Giver;
    TWeakObjectPtr<class AVisualPolishDirector> Hub;
    float GiverDistance=0;
    int32 Previous[2]={};
    bool Initialized=false;
    int32 Trust[2]={};
    float TrustBalance=0.f;
    int32 GunNumber=0;
    int32 Coins=0, Levels[4]={1,1,1,1}, Kills[2]={}, Goals[2]={}, Slot=0, Selected=0;
    float HP=100, MaxHP=100, Distance=0, NoticeTime=0;
    bool Open=false, Near=false, Completed=false, Active=false, Offer=false;
    bool Journal=false;
    int32 Tracked=INDEX_NONE;
    TArray<int32> QuestIds;
    FString Talk,QuestDetail[6];
    bool SprintRewarded=false,TrustRewarded=false;
    int32 PaidRaidKills=0;
    void ToggleFlag(int32 Row);
    FString Notice;
};

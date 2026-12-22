#pragma once
#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "DashTouchViewport.generated.h"

class SDashDeck;
class UTexture2D;

UCLASS(Transient)
class DASHENGINE_API UDashTouchViewport : public UGameViewportClient
{
    GENERATED_BODY()
public:
    virtual void Tick(float DeltaSeconds) override;
    virtual void BeginDestroy() override;
private:
    void DetachDeck();
    void OnAppInactive();
    TSharedPtr<SDashDeck> Deck;
    TWeakObjectPtr<APlayerController> DeckOwner;
    TWeakObjectPtr<UWorld> DeckWorld;
    FDelegateHandle DeactivateHandle;

    UPROPERTY(Transient)
    UTexture2D* LauncherArt = nullptr;

    bool bTriedArt = false;
    bool bVisited = false;
    bool bPausedHere = false;
    bool bStartedInMap = false;
    bool bPriorCursor = false;
};

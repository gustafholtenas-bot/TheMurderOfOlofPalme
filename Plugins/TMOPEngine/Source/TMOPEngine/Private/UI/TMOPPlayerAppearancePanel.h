#pragma once
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "People/TMOPPersonProfileTypes.h"
#include "People/TMOPAppearanceAssetTypes.h"
#include "UObject/StrongObjectPtr.h"
#include "Styling/SlateBrush.h"
#include "Engine/TextureRenderTarget2D.h"

class ATMOPPlayerCharacter;
class ATMOPPlayerAppearanceDirector;
class USceneCaptureComponent2D;
class SVerticalBox;

class STMOPPlayerAppearancePanel : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STMOPPlayerAppearancePanel) : _Player(nullptr), _Startup(false), _Ready(false) {}
        SLATE_ARGUMENT(ATMOPPlayerCharacter*, Player)
        SLATE_ARGUMENT(bool, Startup)
        SLATE_ATTRIBUTE(bool, Ready)
        SLATE_EVENT(FSimpleDelegate, OnEdited)
        SLATE_EVENT(FSimpleDelegate, OnReady)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    virtual ~STMOPPlayerAppearancePanel() override;
    virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override;
private:
    void RebuildOptions(bool bRepair);
    void RefreshPreview();
    void DestroyPreview();
    bool Apply();
    FReply Cycle(ETMOPAppearancePartType Type, int32 Direction);
    FReply ChangeGender();
    FReply ChangeBuild();
    FReply ChangeColor();
    // TMOP_APPEARANCE_V2_20261128: player clothing material and colour editor.
    ETMOPAppearancePartType SelectedGarmentType() const;
    FString SelectedGarmentLabel() const;
    FString SelectedGarmentMaterialLabel() const;
    FReply NextGarment();
    FReply NextGarmentMaterial();
    FReply NextGarmentPaletteColor();
    int32 GetGarmentColorChannel(int32 Channel) const;
    void CommitGarmentColorChannel(int32 Channel, int32 Value);
    FText PartLabel(ETMOPAppearancePartType Type) const;
    TSharedRef<SWidget> PartRow(ETMOPAppearancePartType Type, const FText& Label);
    TWeakObjectPtr<ATMOPPlayerCharacter> Player;
    TWeakObjectPtr<ATMOPPlayerAppearanceDirector> Director;
    FTMOPPersonProfileRow Draft;
    FTMOPPersonProfileRow Accepted;
    FTMOPPersonProfileRow Opening;
    TMap<ETMOPAppearancePartType, TArray<FName>> Options;
    FString Status;
    TStrongObjectPtr<AActor> PreviewActor;
    TStrongObjectPtr<UTextureRenderTarget2D> Target;
    FSlateBrush PreviewBrush;
    TWeakObjectPtr<USceneCaptureComponent2D> PendingCapture;
    int32 CaptureDelayFrames = 0;
    float PreviewYaw = 0;
    int32 EditingGarmentIndex = 0; // TMOP_APPEARANCE_V2_20261128
    bool bStartup = false;
    TAttribute<bool> Ready;
    FSimpleDelegate OnEdited;
    FSimpleDelegate OnReady;
};

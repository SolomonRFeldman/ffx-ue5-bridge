#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "FFXDrawing.generated.h"

class FFXMenuPainter;
class UFFXMenuArt;
class UUserWidget;

// Bot: What a widget draws itself, as a child that goes behind its others: a user widget's own painting covers its children.
// It is drawn anew each frame, and the mouse passes through it.
UCLASS()
class UFFXDrawing : public UWidget
{
    GENERATED_BODY()

public:
    using FDraw = TDelegate<void(FFXMenuPainter&)>;

    static UFFXDrawing* Make(UUserWidget& Owner, FDraw InDraw);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    UPROPERTY()
    TObjectPtr<const UFFXMenuArt> Art;

    FDraw Draw;
};

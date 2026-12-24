#include "Menu/FFXFittedPage.h"

#include "Components/ScaleBoxSlot.h"
#include "Widgets/Layout/SScaleBox.h"

namespace
{
    class SFFXFittedPage : public SScaleBox
    {
    public:
        virtual TOptional<bool> OnQueryShowFocus(const EFocusCause) const override { return false; }
    };
}

TSharedRef<SWidget> UFFXFittedPage::RebuildWidget()
{
    MyScaleBox = SNew(SFFXFittedPage);
    if (UScaleBoxSlot* ContentSlot = Cast<UScaleBoxSlot>(GetContentSlot())) ContentSlot->BuildSlot(MyScaleBox.ToSharedRef());
    return MyScaleBox.ToSharedRef();
}

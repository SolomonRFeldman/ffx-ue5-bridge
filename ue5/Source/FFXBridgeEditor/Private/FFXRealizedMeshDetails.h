#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

// Bot: FFX Realized Mesh's Pull Slots button. UE5 shows no Call In Editor button on a Blueprint's own components.
class FFXRealizedMeshDetails : public IDetailCustomization
{
public:
    static TSharedRef<IDetailCustomization> Make();
    virtual void CustomizeDetails(IDetailLayoutBuilder& Details) override;
};

#include "FFXMaterialPinLibrary.h"

#include "Materials/MaterialExpressionFunctionInput.h"
#include "Materials/MaterialExpressionFunctionOutput.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXMaterialPinLibrary)

bool UFFXMaterialPinLibrary::SetPinId(UMaterialExpression* Pin, const FString& Id)
{
    FGuid Guid;
    if (!FGuid::Parse(Id, Guid)) return false;
    if (UMaterialExpressionFunctionInput* Input = Cast<UMaterialExpressionFunctionInput>(Pin))
    {
        Input->Id = Guid;
        return true;
    }
    if (UMaterialExpressionFunctionOutput* Output = Cast<UMaterialExpressionFunctionOutput>(Pin))
    {
        Output->Id = Guid;
        return true;
    }
    return false;
}

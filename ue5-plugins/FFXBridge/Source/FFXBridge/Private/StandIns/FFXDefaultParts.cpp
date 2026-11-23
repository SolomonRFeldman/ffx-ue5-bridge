#include "StandIns/FFXDefaultParts.h"

#include "Components/ActorComponent.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "UObject/UObjectHash.h"

void FFXDefaultParts::ForEach(const UClass& ActorClass, TFunctionRef<void(const UObject&)> Visit)
{
    const UObject* Defaults = ActorClass.GetDefaultObject();
    Visit(*Defaults);
    ForEachObjectWithOuter(Defaults, [&Visit](UObject* Object)
    {
        if (const UActorComponent* Component = Cast<UActorComponent>(Object)) Visit(*Component);
    }, EGetObjectsFlags::None);

    UBlueprintGeneratedClass* Actual = Cast<UBlueprintGeneratedClass>(const_cast<UClass*>(&ActorClass));
    for (const UClass* Class = &ActorClass; Class; Class = Class->GetSuperClass())
    {
        const UBlueprintGeneratedClass* Generated = Cast<UBlueprintGeneratedClass>(Class);
        if (!Generated || !Generated->SimpleConstructionScript) continue;
        for (const USCS_Node* Node : Generated->SimpleConstructionScript->GetAllNodes())
        {
            if (const UActorComponent* Template = Node ? Node->GetActualComponentTemplate(Actual) : nullptr) Visit(*Template);
        }
    }
}

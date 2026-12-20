#include "StandIns/FFXStandInPreloader.h"

#if WITH_EDITOR
#include "GameFramework/Actor.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "StandIns/FFXDefaultParts.h"
#endif

namespace
{
#if WITH_EDITOR
    // Bot: The Niagara systems an actor class's components play.
    TArray<UNiagaraSystem*> SystemsOf(const UClass& ActorClass)
    {
        TArray<UNiagaraSystem*> Systems;
        FFXDefaultParts::ForEach(ActorClass, [&Systems](const UObject& Part)
        {
            const UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(&Part);
            if (Niagara && Niagara->GetAsset()) Systems.AddUnique(Niagara->GetAsset());
        });
        return Systems;
    }
#endif

    // Bot: The editor compiles a Niagara system whose saved scripts are out of date on its first activation, stalling
    // that frame; requested here, the compile runs in the background instead.
    void CompileStaleNiagara(const TSharedPtr<FStreamableHandle>& Handle)
    {
#if WITH_EDITOR
        TArray<UObject*> Loaded;
        Handle->GetLoadedAssets(Loaded);
        for (const UObject* Asset : Loaded)
        {
            const UClass* ActorClass = Cast<UClass>(Asset);
            if (!ActorClass || !ActorClass->IsChildOf<AActor>()) continue;
            for (UNiagaraSystem* System : SystemsOf(*ActorClass))
            {
                if (System->NeedsRequestCompile()) System->RequestCompile(false);
            }
        }
#endif
    }
}

void FFXStandInPreloader::Preload(const TArray<FSoftObjectPath>& Classes)
{
    Loaded = Classes.IsEmpty() ? nullptr : Streamable.RequestAsyncLoad(Classes, [](TSharedPtr<FStreamableHandle> Handle) { CompileStaleNiagara(Handle); });
}

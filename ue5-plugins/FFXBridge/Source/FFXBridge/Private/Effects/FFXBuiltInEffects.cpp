#include "Effects/FFXBuiltInEffects.h"

#if WITH_EDITOR

#include "AssetRegistry/AssetRegistryModule.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionOneMinus.h"
#include "Materials/MaterialExpressionParticleColor.h"
#include "Materials/MaterialExpressionPower.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Misc/PackageName.h"
#include "NiagaraEditorUtilities.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeAssignment.h"
#include "NiagaraNodeOutput.h"
#include "NiagaraRibbonRendererProperties.h"
#include "NiagaraScript.h"
#include "NiagaraScriptSource.h"
#include "NiagaraSystem.h"
#include "NiagaraSystemFactoryNew.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "ViewModels/Stack/NiagaraParameterHandle.h"
#include "ViewModels/Stack/NiagaraStackGraphUtilities.h"

namespace
{
    const TCHAR* BladeTrailPackage  = TEXT("/Game/FFX/Effects/NS_FFXBladeTrail");
    const TCHAR* MinimalEmitterPath = TEXT("/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal");
    const TCHAR* SpawnPerFramePath  = TEXT("/Niagara/Modules/Emitter/SpawnPerFrame.SpawnPerFrame");
    const TCHAR* BladeTrailMaterialPackage = TEXT("/Game/FFX/Effects/M_FFXBladeTrail");

    // Bot: How long a ribbon segment lives, in seconds; the trail's length.
    const TCHAR* SegmentLifetime = TEXT("0.25");

    struct FLinkedAttribute
    {
        FNiagaraVariable Attribute;
        FNiagaraVariable User;
    };

    // Bot: The ribbon's U is each segment's normalized age (see AddAgeAsRibbonU), so the material fades by U.
    FNiagaraVariable RibbonU()       { return FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("Particles.RibbonU0Override")); }
    FNiagaraVariable NormalizedAge() { return FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("Particles.NormalizedAge")); }

    TArray<FLinkedAttribute> BladeTrailLinks()
    {
        const auto Link = [](const FNiagaraTypeDefinition& Type, const TCHAR* Attribute, const TCHAR* User)
        {
            return FLinkedAttribute{ FNiagaraVariable(Type, Attribute), FNiagaraVariable(Type, User) };
        };
        return {
            Link(FNiagaraTypeDefinition::GetPositionDef(), TEXT("Particles.Position"),     TEXT("User.FFXTrailCentre")),
            Link(FNiagaraTypeDefinition::GetVec3Def(),     TEXT("Particles.RibbonFacing"), TEXT("User.FFXTrailSide")),
            Link(FNiagaraTypeDefinition::GetFloatDef(),    TEXT("Particles.RibbonWidth"),  TEXT("User.FFXTrailWidth")),
            Link(FNiagaraTypeDefinition::GetColorDef(),    TEXT("Particles.Color"),        TEXT("User.FFXTrailColour")),
        };
    }

    // Bot: Sets the attributes last in Particle Spawn, so nothing before overwrites them.
    void AddAttributesFromUserParameters(UNiagaraNodeOutput& ParticleSpawn)
    {
        const TArray<FLinkedAttribute> Links = BladeTrailLinks();

        TArray<FNiagaraVariable> Attributes;
        TArray<FString> Defaults;
        for (const FLinkedAttribute& Link : Links)
        {
            Attributes.Add(Link.Attribute);
            Defaults.Add(FString());
        }
        Attributes.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("Particles.Lifetime")));
        Defaults.Add(SegmentLifetime);

        UNiagaraNodeAssignment* Assignment = FNiagaraStackGraphUtilities::AddParameterModuleToStack(Attributes, ParticleSpawn, INDEX_NONE, Defaults);
        for (const FLinkedAttribute& Link : Links)
        {
            const FNiagaraParameterHandle Input = FNiagaraParameterHandle::CreateModuleParameterHandle(Link.Attribute.GetName());
            const FNiagaraParameterHandle Aliased = FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(Input, Assignment);
            UEdGraphPin& Pin = FNiagaraStackGraphUtilities::GetOrCreateStackFunctionInputOverridePin(*Assignment, Aliased, Link.Attribute.GetType(), FGuid(), FGuid());
            FNiagaraStackGraphUtilities::SetLinkedParameterValueForFunctionInput(Pin, Link.User, { Link.User });
        }
    }

    // Bot: Last in Particle Update, after Particle State has aged the particle.
    void AddAgeAsRibbonU(UNiagaraNodeOutput& ParticleUpdate)
    {
        const FNiagaraVariable U = RibbonU();
        const FNiagaraVariable Age = NormalizedAge();
        UNiagaraNodeAssignment* Assignment = FNiagaraStackGraphUtilities::AddParameterModuleToStack({ U }, ParticleUpdate, INDEX_NONE, { FString() });
        const FNiagaraParameterHandle Input = FNiagaraParameterHandle::CreateModuleParameterHandle(U.GetName());
        const FNiagaraParameterHandle Aliased = FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(Input, Assignment);
        UEdGraphPin& Pin = FNiagaraStackGraphUtilities::GetOrCreateStackFunctionInputOverridePin(*Assignment, Aliased, U.GetType(), FGuid(), FGuid());
        FNiagaraStackGraphUtilities::SetLinkedParameterValueForFunctionInput(Pin, Age, { Age });
    }

    // Bot: A saved asset is only partly loaded until its package is fully loaded, and can't be saved over until then;
    // the old object moves to the transient package so the new one takes its name.
    UPackage* PackageForNewAsset(const TCHAR* LongPackageName)
    {
        UPackage* Package = CreatePackage(LongPackageName);
        if (FPackageName::DoesPackageExist(LongPackageName)) Package->FullyLoad();
        if (UObject* Old = StaticFindObjectFast(UObject::StaticClass(), Package, FName(FPackageName::GetLongPackageAssetName(LongPackageName))))
        {
            Old->ClearFlags(RF_Public | RF_Standalone);
            Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
        }
        return Package;
    }

    template <typename TExpression>
    TExpression* AddExpression(UMaterial& Material)
    {
        return CastChecked<TExpression>(UMaterialEditingLibrary::CreateMaterialExpression(&Material, TExpression::StaticClass()));
    }

    void SelectChannel(UMaterialExpressionComponentMask& Mask, int32 Channel)
    {
        Mask.R = Channel == 0;
        Mask.G = Channel == 1;
        Mask.B = Channel == 2;
        Mask.A = Channel == 3;
    }

    // Bot: Emissive = particle colour * colour alpha * (1 - U)^2 * (1 - |2V - 1|^4): bright at the blade, gone by the
    // oldest segment, soft only at the ribbon's two edges.
    UMaterial* CreateBladeTrailMaterial()
    {
        UPackage* Package = PackageForNewAsset(BladeTrailMaterialPackage);
        UMaterial* Material = NewObject<UMaterial>(Package, FName(FPackageName::GetLongPackageAssetName(BladeTrailMaterialPackage)),
                                                   RF_Public | RF_Standalone | RF_Transactional);
        Material->BlendMode = BLEND_Additive;
        Material->SetShadingModel(MSM_Unlit);
        Material->TwoSided = true;
        Material->bUsedWithNiagaraRibbons = true;

        UMaterialExpressionTextureCoordinate* UV = AddExpression<UMaterialExpressionTextureCoordinate>(*Material);
        UMaterialExpressionParticleColor* Colour = AddExpression<UMaterialExpressionParticleColor>(*Material);

        UMaterialExpressionComponentMask* U = AddExpression<UMaterialExpressionComponentMask>(*Material);
        SelectChannel(*U, 0);
        UMaterialExpressionOneMinus* Fresh = AddExpression<UMaterialExpressionOneMinus>(*Material);
        UMaterialExpressionMultiply* AlongLength = AddExpression<UMaterialExpressionMultiply>(*Material);
        UMaterialEditingLibrary::ConnectMaterialExpressions(UV, TEXT(""), U, TEXT(""));
        UMaterialEditingLibrary::ConnectMaterialExpressions(U, TEXT(""), Fresh, TEXT(""));
        UMaterialEditingLibrary::ConnectMaterialExpressions(Fresh, TEXT(""), AlongLength, TEXT("A"));
        UMaterialEditingLibrary::ConnectMaterialExpressions(Fresh, TEXT(""), AlongLength, TEXT("B"));

        UMaterialExpressionComponentMask* V = AddExpression<UMaterialExpressionComponentMask>(*Material);
        SelectChannel(*V, 1);
        UMaterialExpressionMultiply* Doubled = AddExpression<UMaterialExpressionMultiply>(*Material);
        Doubled->ConstB = 2.f;
        UMaterialExpressionOneMinus* Centred = AddExpression<UMaterialExpressionOneMinus>(*Material);
        UMaterialExpressionAbs* FromCentre = AddExpression<UMaterialExpressionAbs>(*Material);
        UMaterialExpressionPower* Sharpened = AddExpression<UMaterialExpressionPower>(*Material);
        Sharpened->ConstExponent = 4.f;
        UMaterialExpressionOneMinus* AcrossWidth = AddExpression<UMaterialExpressionOneMinus>(*Material);
        UMaterialEditingLibrary::ConnectMaterialExpressions(UV, TEXT(""), V, TEXT(""));
        UMaterialEditingLibrary::ConnectMaterialExpressions(V, TEXT(""), Doubled, TEXT("A"));
        UMaterialEditingLibrary::ConnectMaterialExpressions(Doubled, TEXT(""), Centred, TEXT(""));
        UMaterialEditingLibrary::ConnectMaterialExpressions(Centred, TEXT(""), FromCentre, TEXT(""));
        UMaterialEditingLibrary::ConnectMaterialExpressions(FromCentre, TEXT(""), Sharpened, TEXT("Base"));
        UMaterialEditingLibrary::ConnectMaterialExpressions(Sharpened, TEXT(""), AcrossWidth, TEXT(""));

        UMaterialExpressionMultiply* Strength = AddExpression<UMaterialExpressionMultiply>(*Material);
        UMaterialExpressionMultiply* Faded = AddExpression<UMaterialExpressionMultiply>(*Material);
        UMaterialExpressionMultiply* Tinted = AddExpression<UMaterialExpressionMultiply>(*Material);
        UMaterialEditingLibrary::ConnectMaterialExpressions(AlongLength, TEXT(""), Strength, TEXT("A"));
        UMaterialEditingLibrary::ConnectMaterialExpressions(AcrossWidth, TEXT(""), Strength, TEXT("B"));
        UMaterialEditingLibrary::ConnectMaterialExpressions(Strength, TEXT(""), Faded, TEXT("A"));
        UMaterialEditingLibrary::ConnectMaterialExpressions(Colour, TEXT("A"), Faded, TEXT("B"));
        UMaterialEditingLibrary::ConnectMaterialExpressions(Faded, TEXT(""), Tinted, TEXT("A"));
        UMaterialEditingLibrary::ConnectMaterialExpressions(Colour, TEXT("RGB"), Tinted, TEXT("B"));
        UMaterialEditingLibrary::ConnectMaterialProperty(Tinted, TEXT(""), MP_EmissiveColor);

        UMaterialEditingLibrary::RecompileMaterial(Material);
        FAssetRegistryModule::AssetCreated(Material);
        return Material;
    }

    bool SaveAsset(UObject& Asset)
    {
        UPackage* Package = Asset.GetOutermost();
        Package->MarkPackageDirty();
        const FString FileName = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        FSavePackageArgs SaveArgs;
        SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
        if (!UPackage::SavePackage(Package, &Asset, *FileName, SaveArgs))
        {
            UE_LOG(LogTemp, Error, TEXT("[built-in effects] saving %s failed."), *FileName);
            return false;
        }
        UE_LOG(LogTemp, Log, TEXT("[built-in effects] saved %s"), *Package->GetName());
        return true;
    }

    void ReplaceRenderersWithRibbon(const FVersionedNiagaraEmitter& Emitter, UMaterialInterface& Material)
    {
        const TArray<UNiagaraRendererProperties*> Existing = Emitter.GetEmitterData()->GetRenderers();
        for (UNiagaraRendererProperties* Renderer : Existing) Emitter.Emitter->RemoveRenderer(Renderer, Emitter.Version);

        UNiagaraRibbonRendererProperties* Ribbon = NewObject<UNiagaraRibbonRendererProperties>(Emitter.Emitter, TEXT("Ribbon"), RF_Transactional);
        Ribbon->FacingMode = ENiagaraRibbonFacingMode::CustomSideVector;
        Ribbon->Material = &Material;
        Ribbon->UV0Settings.bEnablePerParticleUOverride = true;
        Emitter.Emitter->AddRenderer(Ribbon, Emitter.Version);
    }

    bool ReportIfScriptFailed(const UNiagaraScript* Script, const TCHAR* Name)
    {
        if (Script && Script->GetLastCompileStatus() != ENiagaraScriptCompileStatus::NCS_Error) return false;
        UE_LOG(LogTemp, Error, TEXT("[built-in effects] the blade trail's %s doesn't compile."), Name);
        return true;
    }
}

bool UFFXBuiltInEffects::CreateBladeTrailSystem()
{
    UNiagaraEmitter* Minimal = LoadObject<UNiagaraEmitter>(nullptr, MinimalEmitterPath);
    UNiagaraScript* SpawnPerFrame = LoadObject<UNiagaraScript>(nullptr, SpawnPerFramePath);
    if (!Minimal || !SpawnPerFrame)
    {
        UE_LOG(LogTemp, Error, TEXT("[built-in effects] Niagara's %s or %s doesn't load."), MinimalEmitterPath, SpawnPerFramePath);
        return false;
    }

    UPackage* Package = PackageForNewAsset(BladeTrailPackage);
    const FName AssetName(FPackageName::GetLongPackageAssetName(BladeTrailPackage));
    UNiagaraSystem* System = NewObject<UNiagaraSystem>(Package, AssetName, RF_Public | RF_Standalone | RF_Transactional);
    UNiagaraSystemFactoryNew::InitializeSystem(System, true);

    FNiagaraEditorUtilities::AddEmitterToSystem(*System, *Minimal, Minimal->GetExposedVersion().VersionGuid);
    const FNiagaraEmitterHandle& Handle = System->GetEmitterHandle(0);
    const FVersionedNiagaraEmitter Emitter = Handle.GetInstance();
    FVersionedNiagaraEmitterData* Data = Emitter.GetEmitterData();

    for (const FLinkedAttribute& Link : BladeTrailLinks()) System->GetExposedParameters().AddParameter(Link.User, true, false);

    UNiagaraGraph* Graph = CastChecked<UNiagaraScriptSource>(Data->GraphSource)->NodeGraph;
    UNiagaraNodeOutput* EmitterUpdate = Graph->FindEquivalentOutputNode(ENiagaraScriptUsage::EmitterUpdateScript);
    UNiagaraNodeOutput* ParticleSpawn = Graph->FindEquivalentOutputNode(ENiagaraScriptUsage::ParticleSpawnScript);
    UNiagaraNodeOutput* ParticleUpdate = Graph->FindEquivalentOutputNode(ENiagaraScriptUsage::ParticleUpdateScript);
    if (!EmitterUpdate || !ParticleSpawn || !ParticleUpdate)
    {
        UE_LOG(LogTemp, Error, TEXT("[built-in effects] Niagara's %s lacks an emitter update, particle spawn or particle update stack."), MinimalEmitterPath);
        return false;
    }

    UMaterial* Material = CreateBladeTrailMaterial();
    FNiagaraStackGraphUtilities::AddScriptModuleToStack(SpawnPerFrame, *EmitterUpdate);
    AddAttributesFromUserParameters(*ParticleSpawn);
    AddAgeAsRibbonU(*ParticleUpdate);
    ReplaceRenderersWithRibbon(Emitter, *Material);

    System->RequestCompile(true);
    System->WaitForCompilationComplete(false, false);
    if (ReportIfScriptFailed(System->GetSystemSpawnScript(), TEXT("system spawn")) ||
        ReportIfScriptFailed(System->GetSystemUpdateScript(), TEXT("system update")) ||
        ReportIfScriptFailed(Data->SpawnScriptProps.Script, TEXT("particle spawn")) ||
        ReportIfScriptFailed(Data->UpdateScriptProps.Script, TEXT("particle update")))
    {
        return false;
    }

    FAssetRegistryModule::AssetCreated(System);
    return SaveAsset(*Material) && SaveAsset(*System);
}

#endif

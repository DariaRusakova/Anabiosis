#include "VisualPolishEditorLibrary.h"
#include "Engine/Blueprint.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "ShaderCompiler.h"
#include "AssetCompilingManager.h"
#if WITH_EDITOR
#include "Builders/CubeBuilder.h"
#include "Model.h"
#include "Components/BrushComponent.h"
#include "Lightmass/LightmassImportanceVolume.h"
#include "Engine/World.h"
#endif
#include "NiagaraSystem.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraSpriteRendererProperties.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectHash.h"
FString UVisualPolishEditorLibrary::DescribeObject(UObject* Object)
{
 FString Result;
#if WITH_EDITOR
 if(UBlueprint* BP=Cast<UBlueprint>(Object))
 {
  for(UObject* Sub:Subobjects(BP))if(UEdGraphNode* Node=Cast<UEdGraphNode>(Sub))
  {
   Result+=Node->GetPathName()+TEXT(" ")+Node->GetNodeTitle(ENodeTitleType::FullTitle).ToString()+TEXT("\n");
   for(UEdGraphPin* Pin:Node->Pins)if(Pin)
   {
    Result+=TEXT("  ")+Pin->PinName.ToString()+TEXT(" = ")+Pin->DefaultValue;
    if(Pin->DefaultObject)Result+=TEXT(" ")+Pin->DefaultObject->GetPathName();
    for(UEdGraphPin* Link:Pin->LinkedTo)if(Link)Result+=TEXT(" -> ")+Link->GetOwningNode()->GetName()+TEXT(".")+Link->PinName.ToString();
    Result+=TEXT("\n");
   }
  }
  return Result;
 }
#endif
 if (!Object) return Result;
 for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
 {
  FString Value;
  It->ExportText_InContainer(0, Value, Object, Object, Object, PPF_None);
  Result += It->GetName() + TEXT("=") + Value + TEXT("\n");
 }
 return Result;
}
TArray<UObject*> UVisualPolishEditorLibrary::Subobjects(UObject* Object)
{
 TArray<UObject*> Result;
 if (Object) GetObjectsWithOuter(Object, Result, true);
 return Result;
}
int32 UVisualPolishEditorLibrary::SetSpriteMaterial(UNiagaraSystem* System, UMaterialInterface* Material)
{
 int32 Count=0;
 if (!System || !Material) return Count;
 const FNiagaraVariable MaterialParameter(FNiagaraTypeDefinition(UMaterialInterface::StaticClass()),TEXT("User.EffectMaterial"));
 System->GetExposedParameters().AddParameter(MaterialParameter);
 System->GetExposedParameters().SetUObject(Material,MaterialParameter);
 for (UObject* Object : Subobjects(System))
  if (UNiagaraSpriteRendererProperties* Renderer=Cast<UNiagaraSpriteRendererProperties>(Object))
  {
   Renderer->Modify(); Renderer->Material=Material; Renderer->MaterialUserParamBinding.Parameter=MaterialParameter; ++Count;
  }
#if WITH_EDITOR
 System->PostEditChange();
#endif
 return Count;
}
bool UVisualPolishEditorLibrary::SetPropertyText(UObject* Object,FName Name,const FString& Value)
{
 if(!Object)return false;
 FProperty* Property=Object->GetClass()->FindPropertyByName(Name);
 if(!Property)return false;
 Object->Modify();
 return Property->ImportText_Direct(*Value,Property->ContainerPtrToValuePtr<void>(Object),Object,PPF_None)!=nullptr;
}

int32 UVisualPolishEditorLibrary::RescaleReputation(UBlueprint* Blueprint)
{
 int32 Changed=0;
#if WITH_EDITOR
 if(!Blueprint)return 0;
 const FString Path=Blueprint->GetPathName();
 const bool Component=Path.StartsWith(TEXT("/Game/Quests/BPC_Reputation."));
 if(!Component && !Path.StartsWith(TEXT("/Game/Enemy/BP_EnemyAI.")) &&
    !Path.StartsWith(TEXT("/Game/Enemy/BP_FlyingCombat.")))return 0;
 for(UEdGraph* Graph:Blueprint->UbergraphPages)
 for(UEdGraphNode* Node:Graph->Nodes)
 for(UEdGraphPin* Pin:Node->Pins)
 {
  if(!Pin || Pin->Direction!=EGPD_Input || !Pin->LinkedTo.IsEmpty())continue;
  if(Pin->DefaultValue!=(Component?TEXT("1000"):TEXT("500")))continue;
  if(!Component && Pin->PinName!=TEXT("B"))continue;
  Blueprint->Modify();
  Node->Modify();
  Pin->DefaultValue=Component?TEXT("100"):TEXT("50");
  ++Changed;
 }
 if(Changed){Blueprint->Status=BS_Dirty;Blueprint->MarkPackageDirty();}
#endif
 return Changed;
}

void UVisualPolishEditorLibrary::FinishCompilation()
{
#if WITH_EDITOR
 if(GShaderCompilingManager)GShaderCompilingManager->FinishAllCompilation();
 FAssetCompilingManager::Get().FinishAllCompilation();
#endif
}




int32 UVisualPolishEditorLibrary::RedirectLevelPins(UBlueprint* Blueprint,const FString& FromMap,const FString& ToMap)
{
 int32 Count=0;
#if WITH_EDITOR
 if(!Blueprint)return Count;
 for(UObject* Obj:Subobjects(Blueprint))
  if(UEdGraphNode* Node=Cast<UEdGraphNode>(Obj))
   for(UEdGraphPin* Pin:Node->Pins)
    if(Pin && Pin->PinName==TEXT("LevelName") && Pin->DefaultValue==FromMap)
    {
     Blueprint->Modify();Node->Modify();Pin->DefaultValue=ToMap;++Count;
    }
 if(Count){Blueprint->Status=BS_Dirty;Blueprint->MarkPackageDirty();}
#endif
 return Count;
}

bool UVisualPolishEditorLibrary::AddImportanceVolume(UWorld* World,FVector Position,FVector Size)
{
#if WITH_EDITOR
 if(!World || Size.GetMin()<=0)return false;
 ALightmassImportanceVolume* Volume=World->SpawnActor<ALightmassImportanceVolume>();
 if(!Volume)return false;
 Volume->Brush=NewObject<UModel>(Volume,NAME_None,RF_Transactional);
 Volume->Brush->Initialize(Volume,true);
 Volume->GetBrushComponent()->Brush=Volume->Brush;
 UCubeBuilder* Cube=NewObject<UCubeBuilder>(Volume);
 Cube->X=Size.X;Cube->Y=Size.Y;Cube->Z=Size.Z;
 Volume->BrushBuilder=Cube;
 UBrushBuilder* Builder=Cube;
 if(!Builder->Build(World,Volume)){Volume->Destroy();return false;}
 Volume->Brush->BuildBound();
 Volume->GetBrushComponent()->BuildSimpleBrushCollision();
 Volume->GetBrushComponent()->UpdateBounds();
 Volume->SetActorLocation(Position);
 Volume->SetActorLabel(FString::Printf(TEXT("VP_Importance_%d"),FMath::RoundToInt(Position.X)));
 Volume->SetFolderPath(TEXT("VisualPolish"));
 const FBox Bounds=Volume->GetComponentsBoundingBox(true);
 UE_LOG(LogTemp,Display,TEXT("VP_IMPORTANCE bounds=%s"),*Bounds.ToString());
 return Bounds.GetVolume()>1;
#else
 return false;
#endif
}



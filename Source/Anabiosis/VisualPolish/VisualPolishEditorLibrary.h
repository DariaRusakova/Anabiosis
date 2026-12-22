#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "VisualPolishEditorLibrary.generated.h"
class UNiagaraSystem;
class UMaterialInterface;
class UMaterial;
class UBlueprint;
UCLASS()
class ANABIOSIS_API UVisualPolishEditorLibrary : public UBlueprintFunctionLibrary
{
 GENERATED_BODY()
public:
 UFUNCTION(BlueprintCallable, Category="Visual Polish|Editor") static void FinishCompilation();
 UFUNCTION(BlueprintCallable, Category="Visual Polish|Editor") static int32 RescaleReputation(UBlueprint* Blueprint);
 UFUNCTION(BlueprintCallable, Category="Visual Polish|Editor") static bool AddImportanceVolume(UWorld* World,FVector Position,FVector Size);
 UFUNCTION(BlueprintCallable, Category="Visual Polish|Editor") static int32 RedirectLevelPins(UBlueprint* Blueprint,const FString& FromMap,const FString& ToMap);
 UFUNCTION(BlueprintCallable, Category="Visual Polish|Editor") static FString DescribeObject(UObject* Object);
 UFUNCTION(BlueprintCallable, Category="Visual Polish|Editor") static TArray<UObject*> Subobjects(UObject* Object);
 UFUNCTION(BlueprintCallable, Category="Visual Polish|Editor") static bool SetPropertyText(UObject* Object, FName Property, const FString& Value);
 UFUNCTION(BlueprintCallable, Category="Visual Polish|Editor") static int32 SetSpriteMaterial(UNiagaraSystem* System, UMaterialInterface* Material);
};





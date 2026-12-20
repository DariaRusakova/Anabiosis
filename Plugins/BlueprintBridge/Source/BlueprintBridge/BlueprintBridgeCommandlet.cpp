#include "BlueprintBridgeCommandlet.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "GameFramework/Actor.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, BlueprintBridge)

namespace Bridge
{
using Json = TSharedPtr<FJsonObject>;
using List = TArray<TSharedPtr<FJsonValue>>;
static FString Read(Json O, const TCHAR* Key)
{
    FString S;
    if (O) O->TryGetStringField(Key, S);
    return S;
}
static Json Append(List& Items)
{
    auto O = MakeShared<FJsonObject>();
    Items.Add(MakeShared<FJsonValueObject>(O));
    return O;
}
static FString Id(UEdGraphNode* N) { return N->NodeGuid.ToString(); }

static void Describe(UBlueprint* B, Json Out)
{
    Out->SetStringField(TEXT("parent"), GetPathNameSafe(B->ParentClass));
    List Variables, Graphs;
    for (const auto& V : B->NewVariables)
    {
        auto O = Append(Variables);
        O->SetStringField(TEXT("name"), V.VarName.ToString());
        O->SetStringField(TEXT("type"), UEdGraphSchema_K2::TypeToText(V.VarType).ToString());
    }
    Out->SetArrayField(TEXT("variables"), Variables);
    TArray<UEdGraph*> All;
    B->GetAllGraphs(All);
    for (auto G : All)
    {
        if (!G) continue;
        auto Graph = Append(Graphs);
        Graph->SetStringField(TEXT("name"), G->GetName());
        List Nodes;
        for (auto N : G->Nodes)
        {
            if (!N) continue;
            auto O = Append(Nodes);
            O->SetStringField(TEXT("id"), Id(N));
            O->SetStringField(TEXT("class"), N->GetClass()->GetName());
            O->SetStringField(TEXT("title"), N->GetNodeTitle(ENodeTitleType::ListView).ToString());
            O->SetNumberField(TEXT("x"), N->NodePosX);
            O->SetNumberField(TEXT("y"), N->NodePosY);
            List Pins;
            for (auto P : N->Pins)
            {
                if (!P) continue;
                auto Pin = Append(Pins);
                Pin->SetStringField(TEXT("name"), P->PinName.ToString());
                Pin->SetStringField(TEXT("direction"), P->Direction == EGPD_Input ? TEXT("in") : TEXT("out"));
                Pin->SetStringField(TEXT("type"), UEdGraphSchema_K2::TypeToText(P->PinType).ToString());
                Pin->SetStringField(TEXT("default"), P->GetDefaultAsString());
                List Links;
                for (auto L : P->LinkedTo)
                    if (L && L->GetOwningNode())
                        Links.Add(MakeShared<FJsonValueString>(Id(L->GetOwningNode()) + TEXT(":") + L->PinName.ToString()));
                Pin->SetArrayField(TEXT("links"), Links);
            }
            O->SetArrayField(TEXT("pins"), Pins);
        }
        Graph->SetArrayField(TEXT("nodes"), Nodes);
    }
    Out->SetArrayField(TEXT("graphs"), Graphs);
}

static FString Edit(UBlueprint* B, Json Request)
{
    FString GraphName = Read(Request, TEXT("graph"));
    if (GraphName.IsEmpty()) GraphName = TEXT("EventGraph");
    TArray<UEdGraph*> All;
    B->GetAllGraphs(All);
    UEdGraph* G = nullptr;
    for (auto Candidate : All)
        if (Candidate && Candidate->GetName() == GraphName)
        {
            if (G) return TEXT("Ambiguous graph");
            G = Candidate;
        }
    if (!G || !Cast<UEdGraphSchema_K2>(G->GetSchema())) return TEXT("Expected a K2 graph");
    const auto Schema = G->GetSchema();
    TMap<FString, UEdGraphNode*> Nodes;
    for (auto N : G->Nodes) if (N) Nodes.Add(Id(N), N);
    auto Pin = [&](FString Address, EEdGraphPinDirection Dir) -> UEdGraphPin*
    {
        FString Key, Name;
        if (!Address.Split(TEXT(":"), &Key, &Name)) return nullptr;
        auto Node = Nodes.FindRef(Key);
        return Node ? Node->FindPin(FName(*Name), Dir) : nullptr;
    };
    const List* Ops;
    if (!Request->TryGetArrayField(TEXT("ops"), Ops)) return TEXT("Expected ops array");
    for (auto Item : *Ops)
    {
        auto O = Item->AsObject();
        FString Op = Read(O, TEXT("op")), Name = Read(O, TEXT("name")), Key = Read(O, TEXT("id"));
        if (Op == TEXT("variable"))
        {
            FString Type = Read(O, TEXT("type"));
            if (Name.IsEmpty() || !(Type == TEXT("bool") || Type == TEXT("int") || Type == TEXT("string") || Type == TEXT("float")))
                return TEXT("Expected name and bool/int/string/float");
            FEdGraphPinType T;
            T.PinCategory = Type == TEXT("float") ? UEdGraphSchema_K2::PC_Real : FName(*Type);
            if (Type == TEXT("float")) T.PinSubCategory = UEdGraphSchema_K2::PC_Float;
            if (!FBlueprintEditorUtils::AddMemberVariable(B, FName(*Name), T, Read(O, TEXT("value"))))
                return TEXT("Cannot add variable ") + Name;
            bool InstanceEditable = false;
            if (O->TryGetBoolField(TEXT("instance_editable"), InstanceEditable) && InstanceEditable)
                FBlueprintEditorUtils::SetBlueprintOnlyEditableFlag(B, FName(*Name), false);
            continue;
        }
        if (Op == TEXT("link") || Op == TEXT("unlink"))
        {
            auto A = Pin(Read(O, TEXT("from")), EGPD_Output);
            auto Z = Pin(Read(O, TEXT("to")), EGPD_Input);
            if (!A || !Z) return TEXT("Unknown pin");
            if (Op == TEXT("unlink"))
            {
                if (!A->LinkedTo.Contains(Z)) return TEXT("Missing link");
                Schema->BreakSinglePinLink(A, Z);
            }
            else if (Schema->CanCreateConnection(A,Z).Response != CONNECT_RESPONSE_MAKE || !Schema->TryCreateConnection(A,Z))
                return TEXT("Cannot link directly without replacing a connection or converting types");
            continue;
        }
        if (Op == TEXT("default"))
        {
            auto P = Pin(Read(O, TEXT("pin")), EGPD_Input);
            FString Value;
            if (!P || P->LinkedTo.Num() || !O->TryGetStringField(TEXT("value"), Value) ||
                P->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec || P->bDefaultValueIsIgnored)
                return TEXT("Expected unconnected data input and string value");
            FString Error = Schema->IsPinDefaultValid(P, Value, nullptr, FText::GetEmpty());
            if (!Error.IsEmpty()) return Error;
            Schema->TrySetDefaultValue(*P, Value);
            continue;
        }
        if (Key.IsEmpty() || Key.Contains(TEXT(":")) || Nodes.Contains(Key)) return TEXT("Expected unique node id");
        UEdGraphNode* N = nullptr;
        if (Op == TEXT("event") && !Name.IsEmpty() && B->UbergraphPages.Contains(G))
        {
            auto E = NewObject<UK2Node_CustomEvent>(G);
            E->CustomFunctionName = FName(*Name);
            N = E;
        }
        else if (Op == TEXT("branch")) N = NewObject<UK2Node_IfThenElse>(G);
        else if (Op == TEXT("get") || Op == TEXT("set"))
        {
            if (Name.IsEmpty()) return TEXT("Missing variable name");
            UK2Node_Variable* V = Op == TEXT("get") ? static_cast<UK2Node_Variable*>(NewObject<UK2Node_VariableGet>(G)) : NewObject<UK2Node_VariableSet>(G);
            V->VariableReference.SetSelfMember(FName(*Name));
            N = V;
        }
        else if (Op == TEXT("call"))
        {
            FString Owner = Read(O, TEXT("class"));
            UClass* C = Owner.StartsWith(TEXT("/Script/")) ? LoadObject<UClass>(nullptr, *Owner) : nullptr;
            auto F = C ? C->FindFunctionByName(FName(*Name)) : nullptr;
            if (!F || !F->HasAnyFunctionFlags(FUNC_BlueprintCallable)) return TEXT("Expected BlueprintCallable function");
            auto Call = NewObject<UK2Node_CallFunction>(G);
            Call->SetFromFunction(F);
            N = Call;
        }
        else return TEXT("Invalid operation or graph: ") + Op;
        G->AddNode(N, false, false);
        N->CreateNewGuid();
        N->PostPlacedNewNode();
        N->AllocateDefaultPins();
        int32 X = 0, Y = 0;
        O->TryGetNumberField(TEXT("x"), X);
        O->TryGetNumberField(TEXT("y"), Y);
        N->NodePosX = X;
        N->NodePosY = Y;
        Nodes.Add(Key, N);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(B);
    return {};
}

static FString Run(Json R, Json Out, bool Save)
{
    FString Path = Read(R, TEXT("asset"));
    if (!Path.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(Path))
        return TEXT("Use /Game/Folder/BP_Name");
    FString File = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
    FString Name = FPackageName::GetLongPackageAssetName(Path);
    bool Create = false;
    R->TryGetBoolField(TEXT("create"), Create);
    UBlueprint* B = nullptr;
    if (Create)
    {
        if (FPackageName::DoesPackageExist(Path) || FPaths::FileExists(File)) return TEXT("Asset exists");
        B = FKismetEditorUtilities::CreateBlueprint(AActor::StaticClass(), CreatePackage(*Path), FName(*Name),
            BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
    }
    else if (FPaths::FileExists(File))
        B = LoadObject<UBlueprint>(nullptr, *(Path + TEXT(".") + Name));
    if (!B || B->GetOutermost()->GetName() != Path) return TEXT("Blueprint missing or redirected");
    bool EditMode = R->HasField(TEXT("ops"));
    if (EditMode)
    {
        FString Error = Edit(B,R);
        if (!Error.IsEmpty()) return Error;
    }
    FCompilerResultsLog Log;
    FKismetEditorUtilities::CompileBlueprint(B, EBlueprintCompileOptions::SkipSave, &Log);
    List Messages;
    for (auto M : Log.Messages) Messages.Add(MakeShared<FJsonValueString>(M->ToText().ToString()));
    Out->SetArrayField(TEXT("messages"), Messages);
    Out->SetNumberField(TEXT("errors"), Log.NumErrors);
    Out->SetNumberField(TEXT("warnings"), Log.NumWarnings);
    Describe(B, Out);
    if (Log.NumErrors || B->Status == BS_Error) return TEXT("Compilation failed");
    if (B->GeneratedClass)
    {
        auto* CDO = B->GeneratedClass->GetDefaultObject();
        const TSharedPtr<FJsonObject>* Defaults = nullptr;
        if (R->TryGetObjectField(TEXT("integer_defaults"), Defaults))
        {
            for (const auto& Pair : (*Defaults)->Values)
            {
                auto* Property = FindFProperty<FIntProperty>(B->GeneratedClass, *Pair.Key);
                double Number = 0;
                if (!Property || !Pair.Value->TryGetNumber(Number) || Number < MIN_int32 || Number > MAX_int32 || Number != FMath::TruncToDouble(Number))
                    return TEXT("Invalid integer default: ") + Pair.Key;
                Property->SetPropertyValue_InContainer(CDO, int32(Number));
            }
        }
        if (const auto* Coins = FindFProperty<FIntProperty>(B->GeneratedClass, TEXT("CoinDrop")))
            Out->SetNumberField(TEXT("coin_drop"), Coins->GetPropertyValue_InContainer(CDO));
    }
    if (!Save) return {};
    if (!Create && !EditMode && !R->HasField(TEXT("integer_defaults"))) return TEXT("No edit requested");
    if (!Create)
    {
        FString Backup = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("BlueprintBridge/Backups") /
            FGuid::NewGuid().ToString() / (Name + TEXT(".uasset")));
        if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true) ||
            IFileManager::Get().Copy(*Backup, *File, false) != COPY_OK) return TEXT("Backup failed");
        Out->SetStringField(TEXT("backup"), Backup);
    }
    if (Create) FAssetRegistryModule::AssetCreated(B);
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(B->GetOutermost(), B, *File, Args)) return TEXT("Save failed");
    Out->SetBoolField(TEXT("saved"), true);
    return {};
}
}

int32 UBlueprintBridgeCommandlet::Main(const FString& Params)
{
    FString Input, Output, Source;
    if (!FParse::Value(*Params, TEXT("Request="), Input) || !FParse::Value(*Params, TEXT("ResultFile="), Output)) return 2;
    Bridge::Json Request;
    auto Result = MakeShared<FJsonObject>();
    FString Error = TEXT("Invalid JSON");
    if (FFileHelper::LoadFileToString(Source, *Input) &&
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Source), Request) && Request)
        Error = Bridge::Run(Request, Result, FParse::Param(*Params, TEXT("BridgeSave")));
    Result->SetBoolField(TEXT("ok"), Error.IsEmpty());
    if (!Error.IsEmpty()) Result->SetStringField(TEXT("error"), Error);
    FString Data;
    FJsonSerializer::Serialize(Result, TJsonWriterFactory<>::Create(&Data));
    if (!FFileHelper::SaveStringToFile(Data, *Output, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return 2;
    return Error.IsEmpty() ? 0 : 1;
}

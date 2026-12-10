// Wire existing reflected functions and a stock ForEachLoop into the authored Blueprint.

// Allocate a graph node or macro and give it a stable editor position.
template<class T>
T* Node(UEdGraph* Graph)
{
    auto* Result = NewObject<T>(Graph);
    Graph->AddNode(Result, false, false);
    Result->CreateNewGuid();
    Result->NodePosX = (Graph->Nodes.Num() % 6) * 350;
    Result->NodePosY = (Graph->Nodes.Num() / 6) * 250;
    return Result;
}

// Resolve each stock node's known pins during authoring.
UEdGraphPin* Pin(UEdGraphNode* Node, const TCHAR* Name)
{
    auto* Result = Node->FindPin(FName(Name));
    checkf(Result, TEXT("%s has no %s pin"), *Node->GetNodeTitle(ENodeTitleType::ListView).ToString(), Name);
    return Result;
}

// Connect typed pins through Unreal's own graph schema.
void Wire(UEdGraphPin* From, UEdGraphNode* To, const TCHAR* Name)
{
    checkf(GetDefault<UEdGraphSchema_K2>()->TryCreateConnection(From, Pin(To, Name)),
        TEXT("Could not wire %s into %s"), *From->PinName.ToString(), Name);
}

// Create a call to a stock Blueprint function.
UK2Node_CallFunction* Call(UEdGraph* Graph, UClass* Class, const TCHAR* Name,
    UEdGraphPin* Exec = nullptr, UEdGraphPin* Target = nullptr)
{
    auto* Function = Class->FindFunctionByName(FName(Name));
    check(Function);
    auto* Result = Node<UK2Node_CallFunction>(Graph);
    Result->SetFromFunction(Function);
    Result->AllocateDefaultPins();
    if (Exec) Wire(Exec, Result, TEXT("execute"));
    if (Target) Wire(Target, Result, TEXT("self"));
    return Result;
}

// Read the ordinary value returned by a stock call.
UEdGraphPin* Out(UEdGraphNode* CallNode) { return Pin(CallNode, TEXT("ReturnValue")); }

// Follow a node's execution output.
UEdGraphPin* Then(UEdGraphNode* GraphNode) { return Pin(GraphNode, TEXT("then")); }

// Specialize a cast to the stock script class loaded by the game.
UEdGraphPin* Cast(UEdGraph* Graph, UEdGraphPin* Input, UClass* Class)
{
    auto* Result = Node<UK2Node_DynamicCast>(Graph);
    Result->TargetType = Class;
    Result->SetPurity(true);
    Result->AllocateDefaultPins();
    Wire(Input, Result, TEXT("Object"));
    return Result->GetCastResultPin();
}

// Evaluate a stock UObject validity check before using a component.
UEdGraphPin* Valid(UEdGraph* Graph, UEdGraphPin* Object)
{
    auto* Result = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"));
    Wire(Object, Result, TEXT("Object"));
    return Out(Result);
}

// Execute the appropriate branch of the synchronization pass.
UK2Node_IfThenElse* Branch(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Condition)
{
    auto* Result = Node<UK2Node_IfThenElse>(Graph);
    Result->AllocateDefaultPins();
    Wire(Exec, Result, TEXT("execute"));
    Wire(Condition, Result, TEXT("Condition"));
    return Result;
}

// Store one result for the current pawn before updating its existing affliction.
UK2Node_AssignmentStatement* Assign(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Variable,
    UEdGraphPin* Value = nullptr)
{
    auto* Result = Node<UK2Node_AssignmentStatement>(Graph);
    Result->AllocateDefaultPins();
    Wire(Exec, Result, TEXT("execute"));
    Wire(Variable, Result, TEXT("Variable"));
    if (Value) Wire(Value, Result, TEXT("Value"));
    return Result;
}

// Read the existing native fear field rather than deriving it from locomotion.
UEdGraphPin* ReadFear(UEdGraph* Graph, UEdGraphPin* Pawn)
{
    auto* Result = Node<UK2Node_VariableGet>(Graph);
    Result->VariableReference.SetExternalMember(TEXT("IsFleeing"), AFSDPawn::StaticClass());
    Result->AllocateDefaultPins();
    Wire(Pawn, Result, TEXT("self"));
    return Pin(Result, TEXT("IsFleeing"));
}

// Fetch a stock component with its reflected class intact.
UEdGraphPin* Component(UEdGraph* Graph, UEdGraphPin* Actor, UClass* Class)
{
    auto* Get = Call(Graph, AActor::StaticClass(), TEXT("GetComponentByClass"), nullptr, Actor);
    GetDefault<UEdGraphSchema_K2>()->TrySetDefaultObject(*Pin(Get, TEXT("ComponentClass")), Class);
    return Cast(Graph, Out(Get), Class);
}

// Iterate the original FSDPawn subclasses in the current mission.
UK2Node_MacroInstance* GetPawns(UEdGraph* Graph, UEdGraphPin* Exec)
{
    auto* Get = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), Exec);
    GetDefault<UEdGraphSchema_K2>()->TrySetDefaultObject(*Pin(Get, TEXT("ActorClass")), AFSDPawn::StaticClass());

    auto* Library = LoadObject<UBlueprint>(nullptr, TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros"));
    check(Library);
    auto** Macro = Library->MacroGraphs.FindByPredicate([](UEdGraph* Item) {
        return Item->GetFName() == TEXT("ForEachLoop");
    });
    check(Macro);
    auto* Loop = Node<UK2Node_MacroInstance>(Graph);
    Loop->SetMacroGraph(*Macro);
    Loop->AllocateDefaultPins();
    Wire(Then(Get), Loop, TEXT("Exec"));
    Wire(Pin(Get, TEXT("OutActors")), Loop, TEXT("Array"));
    return Loop;
}

// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "K2Node_CallFunction.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "NativeWebUIWidget.h"

/** Compiles and runs a Blueprint that passes a number and an array of structures to Set UI Value, and reads text back. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNativeWebUIBlueprintTest, "NativeWebUI.BlueprintValues",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNativeWebUIBlueprintTest::RunTest(const FString&)
{
	UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(UObject::StaticClass(), GetTransientPackage(),
		MakeUniqueObjectName(GetTransientPackage(), UBlueprint::StaticClass(), "NativeWebUIValues"), BPTYPE_Normal,
		UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());

	const auto AddVariable = [Blueprint](FName Name, FName Category, UObject* Type = nullptr, EPinContainerType Container = EPinContainerType::None) {
		FBlueprintEditorUtils::AddMemberVariable(Blueprint, Name, FEdGraphPinType(Category, NAME_None, Type, Container, false, FEdGraphTerminalType()));
	};
	AddVariable("Widget", UEdGraphSchema_K2::PC_Object, UNativeWebUIWidget::StaticClass());
	AddVariable("Score", UEdGraphSchema_K2::PC_Int);
	AddVariable("Points", UEdGraphSchema_K2::PC_Struct, TBaseStructure<FIntPoint>::Get(), EPinContainerType::Array);
	AddVariable("Player", UEdGraphSchema_K2::PC_String);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);

	UEdGraph* Graph = FBlueprintEditorUtils::CreateNewGraph(Blueprint, "Run", UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
	FBlueprintEditorUtils::AddFunctionGraph<UClass>(Blueprint, Graph, true, nullptr);
	TArray<UK2Node_FunctionEntry*> Entries;
	Graph->GetNodesOfClass(Entries);
	UEdGraphPin* Exec = Entries[0]->FindPin(UEdGraphSchema_K2::PN_Then);
	const UEdGraphSchema* Schema = Graph->GetSchema();

	const auto AddGetter = [Graph](FName Variable) {
		FGraphNodeCreator<UK2Node_VariableGet> Creator(*Graph);
		UK2Node_VariableGet* Node = Creator.CreateNode();
		Node->VariableReference.SetSelfMember(Variable);
		Creator.Finalize();
		return Node->FindPin(Variable);
	};
	const auto AddCall = [&](FName Function, const TCHAR* ValueName, FName Variable) {
		FGraphNodeCreator<UK2Node_CallFunction> Creator(*Graph);
		UK2Node_CallFunction* Node = Creator.CreateNode();
		Node->SetFromFunction(UNativeWebUIWidget::StaticClass()->FindFunctionByName(Function));
		Creator.Finalize();
		Node->FindPin(TEXT("Name"))->DefaultValue = ValueName;
		if (!Node->IsNodePure())
		{
			TestTrue(TEXT("Execution connects"), Schema->TryCreateConnection(Exec, Node->GetExecPin()));
			Exec = Node->GetThenPin();
		}
		TestTrue(TEXT("Target connects"), Schema->TryCreateConnection(AddGetter("Widget"), Node->FindPin(UEdGraphSchema_K2::PN_Self)));
		if (Variable != NAME_None)
		{
			TestTrue(FString::Printf(TEXT("%s connects"), *Variable.ToString()), Schema->TryCreateConnection(AddGetter(Variable), Node->FindPin(TEXT("Value"))));
		}
		return Node;
	};
	AddCall("K2_SetValue", TEXT("score"), "Score");
	AddCall("K2_SetValue", TEXT("points"), "Points");
	UK2Node_CallFunction* GetNode = AddCall("K2_GetValue", TEXT("player"), NAME_None);
	FGraphNodeCreator<UK2Node_VariableSet> Creator(*Graph);
	UK2Node_VariableSet* SetNode = Creator.CreateNode();
	SetNode->VariableReference.SetSelfMember("Player");
	Creator.Finalize();
	TestTrue(TEXT("Execution connects"), Schema->TryCreateConnection(Exec, SetNode->GetExecPin()));
	TestTrue(TEXT("Output connects"), Schema->TryCreateConnection(GetNode->FindPin(TEXT("Value")), SetNode->FindPin(TEXT("Player"))));
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	if (!TestTrue(TEXT("Blueprint compiles"), Blueprint->Status == BS_UpToDate))
	{
		return false;
	}

	UNativeWebUIWidget* Widget = NewObject<UNativeWebUIWidget>();
	Widget->SetValue(TEXT("player"), MakeShared<FJsonValueString>(TEXT("Ann")));
	UObject* Object = NewObject<UObject>(GetTransientPackage(), Blueprint->GeneratedClass);
	UClass* Class = Object->GetClass();
	*FindFProperty<FObjectProperty>(Class, "Widget")->ContainerPtrToValuePtr<TObjectPtr<UObject>>(Object) = Widget;
	*FindFProperty<FIntProperty>(Class, "Score")->ContainerPtrToValuePtr<int32>(Object) = 7;
	*FindFProperty<FArrayProperty>(Class, "Points")->ContainerPtrToValuePtr<TArray<FIntPoint>>(Object) = { FIntPoint(1, 2), FIntPoint(3, 4) };
	Object->ProcessEvent(Object->FindFunctionChecked("Run"), nullptr);

	const TSharedPtr<FJsonValue> Score = Widget->GetValue(TEXT("score"));
	TestEqual(TEXT("Number"), Score ? Score->AsNumber() : 0.0, 7.0);
	const TSharedPtr<FJsonValue> Points = Widget->GetValue(TEXT("points"));
	if (TestTrue(TEXT("Array"), Points && Points->Type == EJson::Array && Points->AsArray().Num() == 2))
	{
		TestEqual(TEXT("Structure member"), Points->AsArray()[1]->AsObject()->GetNumberField(TEXT("y")), 4.0);
	}
	TestEqual(TEXT("Read text"), *FindFProperty<FStrProperty>(Class, "Player")->ContainerPtrToValuePtr<FString>(Object), FString(TEXT("Ann")));
	return true;
}

#endif

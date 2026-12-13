// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"

#include "NativeWebUIInputConfig.generated.h"

class FNavigationConfig;
class UInputAction;
class UInputMappingContext;
class ULocalPlayer;

/**
 * Which Enhanced Input actions move the selection, accept and go back, and which send named events to the document. The keys come
 * from each player's Enhanced Input mappings, so remapping a key in Enhanced Input changes it in documents too. The plugin's own
 * asset, /NativeWebUI/Input/DA_NativeWebUIInput, has Unreal's usual keys. Choose an asset for the whole game in
 * Project Settings > Plugins > Native Web UI, or on a single widget.
 */
UCLASS(BlueprintType, meta = (DisplayName = "Native Web UI Input"))
class NATIVEWEBUI_API UNativeWebUIInputConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/**
	 * Maps keys to the actions below. It is added to every local player while the game runs. Its actions should have
	 * "Consume Lower Priority Enhanced Input Mappings" turned off, so that they never hide the game's own mappings.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> MappingContext;

	/** Above the game's contexts, so that no game mapping hides a key from the UI. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	int32 MappingContextPriority = 1000;

	/** Clicks the selected element. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> Accept;

	/** Sends "cancel" to the selected element (React: onCancel). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UInputAction> Back;

	/**
	 * Move the selection. A stick axis mapped to one of them moves it too, repeating while held: the X axis to Left or Right, the Y
	 * axis to Up or Down, or a 2D stick to any of them.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Directions")
	TObjectPtr<UInputAction> Up;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Directions")
	TObjectPtr<UInputAction> Down;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Directions")
	TObjectPtr<UInputAction> Left;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Directions")
	TObjectPtr<UInputAction> Right;

	/** Tab selects the next element and Shift+Tab the previous one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Directions")
	bool bTabNavigates = true;

	/**
	 * Actions whose keys send a named event to the selected element, as Send UI Event does: "nextTab" calls onNextTab in React. They
	 * can be the game's own actions, from any of its mapping contexts. Only keys the document does not use itself count, so not
	 * the arrow keys, Tab or letters in a text field. If no script receives the event, the key continues to the game.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Events")
	TMap<TObjectPtr<UInputAction>, FString> Events;

	/**
	 * The keys mapped to an action: the player's Enhanced Input mappings if the player has them, otherwise the keys in this asset's
	 * mapping context. Virtual keys, such as Virtual Gamepad Accept, become the platform's button.
	 */
	TArray<FKey> GetKeys(const UInputAction* Action, const ULocalPlayer* Player = nullptr) const;

	/** Returns the name of the event that a key sends, or an empty string. */
	FString GetEventName(const FKey& Key, const ULocalPlayer* Player = nullptr) const;

	/** Makes a Slate navigation config with the keys of the actions. */
	TSharedRef<FNavigationConfig> MakeNavigationConfig(const ULocalPlayer* Player = nullptr) const;
};

/** Project Settings > Plugins > Native Web UI. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Native Web UI"))
class NATIVEWEBUI_API UNativeWebUISettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UNativeWebUISettings();

	/**
	 * Keys and buttons for every widget while the game runs, including ordinary UMG widgets, since it becomes each player's Slate
	 * navigation config. A Native Web UI widget can use another asset. Empty keeps Unreal's defaults. It is cooked with the game.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	TSoftObjectPtr<UNativeWebUIInputConfig> InputConfig;

	/**
	 * The longest a document's JavaScript may run at once, in seconds: a script file, an event handler, a timer, or the promise
	 * callbacks after one of them. A script that runs longer is stopped and an error is logged, so that a mistake such as an endless
	 * loop cannot freeze the game. The document and its other scripts keep working. 0 removes the limit.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Scripts", meta = (ClampMin = "0", Units = "s"))
	float ScriptTimeLimit = 1.f;

	/**
	 * The most memory one document's JavaScript may use, in megabytes. Beyond it, the script that asks for more fails with an
	 * "out of memory" error. A document with React needs about 1.5 MB to start. Applies to documents loaded afterwards. 0 removes
	 * the limit.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Scripts", meta = (ClampMin = "0", DisplayName = "Script Memory Limit (MB)"))
	int32 ScriptMemoryLimit = 64;

	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }
};

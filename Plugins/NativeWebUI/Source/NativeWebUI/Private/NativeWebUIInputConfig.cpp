// SPDX-License-Identifier: MIT

#include "NativeWebUIInputConfig.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/NavigationConfig.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "NativeWebUIInputSubsystem.h"

namespace
{
	/** The X and Y axes of a 2D stick, such as Gamepad Left Thumbstick 2D-Axis. */
	TPair<FKey, FKey> GetAxes(const FKey& Stick)
	{
		TPair<FKey, FKey> Axes(EKeys::Invalid, EKeys::Invalid);
		TArray<FKey> Keys;
		EKeys::GetAllKeys(Keys);
		for (const FKey& Key : Keys)
		{
			if (Key.GetPairedAxisKey() == Stick)
			{
				(Key.GetPairedAxis() == EPairedAxis::X ? Axes.Key : Axes.Value) = Key;
			}
		}
		return Axes;
	}
}

TArray<FKey> UNativeWebUIInputConfig::GetKeys(const UInputAction* Action, const ULocalPlayer* Player) const
{
	if (!Action)
	{
		return {};
	}
	const UEnhancedInputLocalPlayerSubsystem* Input = Player ? Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	// Until Enhanced Input has applied this asset's mappings to the player, as before the player has a controller, they come from
	// the asset.
	if (Input && Input->GetPlayerInput() && (!MappingContext || Input->HasMappingContext(MappingContext)))
	{
		return Input->QueryKeysMappedToAction(Action);
	}
	TArray<FKey> Keys;
	if (MappingContext)
	{
		for (const FEnhancedActionKeyMapping& Mapping : MappingContext->GetMappings())
		{
			if (Mapping.Action == Action)
			{
				Keys.AddUnique(Mapping.Key.GetVirtualKey());
			}
		}
	}
	return Keys;
}

FString UNativeWebUIInputConfig::GetEventName(const FKey& Key, const ULocalPlayer* Player) const
{
	for (const TPair<TObjectPtr<UInputAction>, FString>& Event : Events)
	{
		if (GetKeys(Event.Key, Player).Contains(Key))
		{
			return Event.Value;
		}
	}
	return FString();
}

TSharedRef<FNavigationConfig> UNativeWebUIInputConfig::MakeNavigationConfig(const ULocalPlayer* Player) const
{
	TSharedRef<FNavigationConfig> Config = MakeShared<FNavigationConfig>();
	Config->KeyEventRules.Reset();
	Config->KeyActionRules.Reset();
	Config->bTabNavigation = bTabNavigates;
	Config->AnalogHorizontalKey = EKeys::Invalid;
	Config->AnalogVerticalKey = EKeys::Invalid;
	const auto SetAxis = [](FKey& Axis, const FKey& Key) {
		if (!Axis.IsValid())
		{
			Axis = Key;
		}
	};
	for (const TPair<const UInputAction*, EUINavigation>& Direction :
		{ MakeTuple(Up.Get(), EUINavigation::Up), MakeTuple(Down.Get(), EUINavigation::Down), MakeTuple(Left.Get(), EUINavigation::Left),
			MakeTuple(Right.Get(), EUINavigation::Right) })
	{
		const bool bHorizontal = Direction.Value == EUINavigation::Left || Direction.Value == EUINavigation::Right;
		for (const FKey& Key : GetKeys(Direction.Key, Player))
		{
			if (Key.IsAxis2D())
			{
				const TPair<FKey, FKey> Axes = GetAxes(Key);
				SetAxis(Config->AnalogHorizontalKey, Axes.Key);
				SetAxis(Config->AnalogVerticalKey, Axes.Value);
			}
			else if (Key.IsAxis1D())
			{
				SetAxis(bHorizontal ? Config->AnalogHorizontalKey : Config->AnalogVerticalKey, Key);
			}
			else
			{
				Config->KeyEventRules.Add(Key, Direction.Value);
			}
		}
	}
	Config->bAnalogNavigation = Config->AnalogHorizontalKey.IsValid() || Config->AnalogVerticalKey.IsValid();
	for (const FKey& Key : GetKeys(Accept, Player))
	{
		Config->KeyActionRules.Add(Key, EUINavigationAction::Accept);
	}
	for (const FKey& Key : GetKeys(Back, Player))
	{
		Config->KeyActionRules.Add(Key, EUINavigationAction::Back);
	}
	return Config;
}

UNativeWebUISettings::UNativeWebUISettings()
	: InputConfig(FSoftObjectPath(TEXT("/NativeWebUI/Input/DA_NativeWebUIInput.DA_NativeWebUIInput")))
{
}

void UNativeWebUIInputSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UEnhancedInputLocalPlayerSubsystem>();
	Super::Initialize(Collection);
	ProjectConfig = GetDefault<UNativeWebUISettings>()->InputConfig.LoadSynchronous();
	if (UEnhancedInputLocalPlayerSubsystem* Input = GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
	{
		Input->ControlMappingsRebuiltDelegate.AddDynamic(this, &UNativeWebUIInputSubsystem::Apply);
	}
	Apply();
}

void UNativeWebUIInputSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);
	AddedContexts.Reset();
	AddMappingContext(ProjectConfig);
	AddMappingContext(WidgetConfig);
	Apply();
}

void UNativeWebUIInputSubsystem::Deinitialize()
{
	if (UEnhancedInputLocalPlayerSubsystem* Input = GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
	{
		Input->ControlMappingsRebuiltDelegate.RemoveAll(this);
		for (const UInputMappingContext* Context : AddedContexts)
		{
			Input->RemoveMappingContext(Context);
		}
	}
	AddedContexts.Reset();
	const TSharedPtr<FSlateUser> User = GetLocalPlayer()->GetSlateUser();
	if (User && Installed && User->GetUserNavigationConfig() == Installed)
	{
		User->SetUserNavigationConfig(Previous);
	}
	Installed.Reset();
	Previous.Reset();
	Super::Deinitialize();
}

UNativeWebUIInputSubsystem* UNativeWebUIInputSubsystem::Find(int32 SlateUserIndex)
{
	if (!GEngine)
	{
		return nullptr;
	}
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (const UGameInstance* Game = Context.OwningGameInstance)
		{
			for (ULocalPlayer* Player : Game->GetLocalPlayers())
			{
				const TSharedPtr<const FSlateUser> User = Player ? Player->GetSlateUser() : nullptr;
				if (User && User->GetUserIndex() == SlateUserIndex)
				{
					return Player->GetSubsystem<UNativeWebUIInputSubsystem>();
				}
			}
		}
	}
	return nullptr;
}

const UNativeWebUIInputConfig* UNativeWebUIInputSubsystem::GetConfig() const
{
	return WidgetConfig ? WidgetConfig.Get() : ProjectConfig.Get();
}

void UNativeWebUIInputSubsystem::SetWidgetConfig(const UNativeWebUIInputConfig* Config)
{
	if (WidgetConfig != Config)
	{
		WidgetConfig = Config;
		AddMappingContext(Config);
		Apply();
	}
}

void UNativeWebUIInputSubsystem::AddMappingContext(const UNativeWebUIInputConfig* Config)
{
	UEnhancedInputLocalPlayerSubsystem* Input = GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	if (Input && Input->GetPlayerInput() && Config && Config->MappingContext && !AddedContexts.Contains(Config->MappingContext))
	{
		AddedContexts.Add(Config->MappingContext);
		FModifyContextOptions Options;
		// The keys are needed now, for the widget that has just received focus.
		Options.bForceImmediately = true;
		Input->AddMappingContext(Config->MappingContext, Config->MappingContextPriority, Options);
	}
}

void UNativeWebUIInputSubsystem::Apply()
{
	const TSharedPtr<FSlateUser> User = GetLocalPlayer()->GetSlateUser();
	if (!User)
	{
		return;
	}
	if (const UNativeWebUIInputConfig* Config = GetConfig())
	{
		if (!Installed || User->GetUserNavigationConfig() != Installed)
		{
			Previous = User->GetUserNavigationConfig();
		}
		Installed = Config->MakeNavigationConfig(GetLocalPlayer());
		User->SetUserNavigationConfig(Installed);
	}
	else if (Installed)
	{
		User->SetUserNavigationConfig(Previous);
		Installed.Reset();
		Previous.Reset();
	}
}

// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIActionRouter.h"

#include "Framework/Application/SlateApplication.h"
#include "Modules/ModuleManager.h"
#include "NativeWebUIAnalogCursor.h"
#include "UObject/UObjectHash.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, NativeWebUICommonUI)

DEFINE_LOG_CATEGORY_STATIC(LogNativeWebUICommonUI, Log, All);

bool FNativeWebUIAcceptRoute::HasFocusedPage(uint32 UserIndex)
{
	// A UMG widget's page is an SNativeWebUI too, which has the focus itself.
	static const FName PageType(TEXT("SNativeWebUI"));
	const TSharedPtr<SWidget> Focused = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetUserFocusedWidget(UserIndex) : nullptr;
	return Focused && Focused->GetType() == PageType;
}

bool FNativeWebUIAcceptRoute::GoesToPage(const FKeyEvent& KeyEvent, EInputEvent InputEvent)
{
	if (InputEvent == IE_Released)
	{
		const bool bToPage = bPressWentToPage.Get(HasFocusedPage(KeyEvent.GetUserIndex()));
		bPressWentToPage.Reset();
		return bToPage;
	}
	// CommonUI asks again for each repeat while the button is held.
	if (!KeyEvent.IsRepeat() || !bPressWentToPage.IsSet())
	{
		bPressWentToPage = HasFocusedPage(KeyEvent.GetUserIndex());
	}
	return *bPressWentToPage;
}

bool UNativeWebUIActionRouter::ShouldCreateSubsystem(UObject* Outer) const
{
	// CommonUI makes each router class that no other class derives from, so a game's router derived from this one replaces it.
	if (!Super::ShouldCreateSubsystem(Outer))
	{
		return false;
	}
	// A game's router derived from CommonUI's own would be made as well. Two routers would each turn the gamepad into a cursor.
	TArray<UClass*> Routers;
	GetDerivedClasses(UCommonUIActionRouterBase::StaticClass(), Routers);
	for (const UClass* Router : Routers)
	{
		if (!Router->IsChildOf<UNativeWebUIActionRouter>() && !Router->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
		{
			UE_LOG(LogNativeWebUICommonUI, Log,
				TEXT("The game has its own CommonUI action router, %s, so Native Web UI does not make one. For the gamepad's accept button ")
				TEXT("to reach Native Web UI pages, the game's router makes its cursor with TNativeWebUIAnalogCursor."), *Router->GetName());
			return false;
		}
	}
	return true;
}

TSharedRef<FCommonAnalogCursor> UNativeWebUIActionRouter::MakeAnalogCursor() const
{
	return FCommonAnalogCursor::CreateAnalogCursor<TNativeWebUIAnalogCursor<>>(*this);
}

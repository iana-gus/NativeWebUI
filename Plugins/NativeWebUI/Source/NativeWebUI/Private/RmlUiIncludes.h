// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

// Includes RmlUi without letting Unreal's macros leak into it. RmlUi stays private to this module.
THIRD_PARTY_INCLUDES_START
#pragma push_macro("check")
#undef check
#include "RmlUi/Core.h"
#include "RmlUi/Core/TextInputContext.h"
#include "RmlUi/Core/TextInputHandler.h"
#pragma pop_macro("check")
THIRD_PARTY_INCLUDES_END

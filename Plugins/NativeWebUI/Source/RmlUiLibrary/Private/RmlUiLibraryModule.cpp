// SPDX-License-Identifier: MIT

#include "Modules/ModuleManager.h"

// Also routes this module's C++ allocations through Unreal's allocator, so containers can safely cross DLL boundaries.
IMPLEMENT_MODULE(FDefaultModuleImpl, RmlUiLibrary)

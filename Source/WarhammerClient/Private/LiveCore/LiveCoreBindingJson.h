#pragma once

#include "CoreMinimal.h"

class FJsonObject;

namespace LiveCoreBindingJson
{
    // The caller has already bounded the tree and sorted its keys. Keep the
    // exact condensed representation used in internal projection and offer checks.
    FString Write(const TSharedRef<FJsonObject>& Object);
}

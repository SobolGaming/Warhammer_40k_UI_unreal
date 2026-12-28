#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

namespace LiveCoreTestJson
{
// The synthetic controls include explicit nulls. UE 5.8's generic JSON
// duplication can turn them into empty pointers inside objects and arrays.
inline TSharedPtr<FJsonValue> CopyValue(const TSharedPtr<FJsonValue>& Source);

inline TSharedPtr<FJsonObject> CopyObject(const TSharedPtr<const FJsonObject>& Source)
{
    if (!Source) { return nullptr; }
    auto Result = MakeShared<FJsonObject>();
    Result->Values.Reserve(Source->Values.Num());
    for (const auto& Field : Source->Values)
    {
        Result->SetField(Field.Key, CopyValue(Field.Value));
    }
    return Result;
}

inline TSharedPtr<FJsonValue> CopyValue(const TSharedPtr<FJsonValue>& Source)
{
    if (!Source) { return nullptr; }
    switch (Source->Type)
    {
    case EJson::Null:
        return MakeShared<FJsonValueNull>();
    case EJson::Number:
        // The strict boundary reader keeps numeric spellings such as 1.0.
        // Converting them to doubles here would alter the serialized wire.
        if (Source->PreferStringRepresentation()) { return MakeShared<FJsonValueNumberString>(Source->AsString()); }
        return MakeShared<FJsonValueNumber>(Source->AsNumber());
    case EJson::Object:
        return MakeShared<FJsonValueObject>(CopyObject(Source->AsObject()));
    case EJson::Array:
    {
        const auto& Items = Source->AsArray();
        TArray<TSharedPtr<FJsonValue>> Values;
        Values.Reserve(Items.Num());
        for (const auto& Item : Items) { Values.Add(CopyValue(Item)); }
        return MakeShared<FJsonValueArray>(MoveTemp(Values));
    }
    default:
        return FJsonValue::Duplicate(Source);
    }
}
}

#endif

#include "LiveCore/LiveCoreBindingJson.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace LiveCoreBindingJson
{
namespace
{
using FWriter = TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>;

bool WriteNode(FWriter& Writer, const FJsonValue& Value, int32 Depth);

bool WriteObject(FWriter& Writer, const FJsonObject& Object, int32 Depth)
{
    Writer.WriteObjectStart();
    for (const auto& Pair : Object.Values)
    {
        // Use the same zero-terminated key as UE's default JSON serializer.
        Writer.WriteIdentifierPrefix(*Pair.Key);
        if (!Pair.Value || !WriteNode(Writer, *Pair.Value, Depth + 1)) { return false; }
    }
    Writer.WriteObjectEnd();
    return true;
}

bool WriteNode(FWriter& Writer, const FJsonValue& Value, int32 Depth)
{
    // E01 limits incoming JSON to 128 levels. Fall back to UE's iterative
    // serializer for deeper trees built by other callers.
    if (Depth > 128) { return false; }
    switch (Value.Type)
    {
    case EJson::Object:
        return WriteObject(Writer, *Value.AsObject(), Depth);
    case EJson::Array:
        Writer.WriteArrayStart();
        for (const auto& Item : Value.AsArray())
        {
            if (!Item || !WriteNode(Writer, *Item, Depth + 1)) { return false; }
        }
        Writer.WriteArrayEnd();
        return true;
    case EJson::String:
        Writer.WriteValue(Value.AsString());
        return true;
    case EJson::Number:
        // StoreNumbersAsStrings preserves validated number tokens. Only this
        // numeric variant may emit its original spelling without quotes.
        if (Value.PreferStringRepresentation()) { Writer.WriteRawJSONValue(Value.AsString()); }
        else { Writer.WriteValue(Value.AsNumber()); }
        return true;
    case EJson::Boolean:
        Writer.WriteValue(Value.AsBool());
        return true;
    case EJson::Null:
        Writer.WriteNull();
        return true;
    default:
        return false;
    }
}
}

// Traverse the existing containers without building key and value arrays
// and a shared stack element per field. UE still formats every scalar.
FString Write(const TSharedRef<FJsonObject>& Object)
{
    FString Text;
    {
        const auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
        if (WriteObject(*Writer, *Object, 1) && Writer->Close()) { return Text; }
    }

    Text.Reset();
    const auto Fallback = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
    FJsonSerializer::Serialize(Object, Fallback);
    return Text;
}
}

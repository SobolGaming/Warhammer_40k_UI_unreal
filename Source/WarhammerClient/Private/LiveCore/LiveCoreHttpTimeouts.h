#pragma once

namespace LiveCoreProtocol
{
// Core may commit a late turn without sending response bytes for over 30 seconds.
// A mutation must still finish within the total budget, even if data keeps arriving.
template <typename RequestType>
void ConfigureTimeouts(RequestType& Request, bool bMutation, bool bOptionalHistory)
{
    constexpr float MutationSeconds = 120.0f;
    Request.SetTimeout(bOptionalHistory ? 5.0f : (bMutation ? MutationSeconds : 30.0f));
    if (bMutation) { Request.SetActivityTimeout(MutationSeconds); }
}
}

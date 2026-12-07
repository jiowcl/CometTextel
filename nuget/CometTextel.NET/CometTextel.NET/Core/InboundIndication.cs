// CometTextel.NET - CometTextel API for .NET
// Copyright (c) 2026 Jiowcl. All rights reserved.

using CometTextel.NET.Core.Native;

namespace CometTextel.NET.Core;

/// <summary>
/// Parsed inbox / status-report storage indication.
/// </summary>
public sealed class InboundIndication
{
    /// <summary>
    /// Indication kind.
    /// </summary>
    public InboundIndicationKind Kind { get; init; }

    /// <summary>
    /// Storage index.
    /// </summary>
    public int Index { get; init; }

    /// <summary>
    /// Storage memory name.
    /// </summary>
    public string Memory { get; init; } = string.Empty;

    /// <summary>
    /// Builds a managed indication from the native struct.
    /// </summary>
    /// <param name="native">Native C ABI struct.</param>
    /// <returns>Managed indication.</returns>
    internal static InboundIndication FromNative(in CtInboundIndication native) => new()
    {
        Kind = (InboundIndicationKind)native.Kind,
        Index = native.Index,
        Memory = NativeMethods.Utf8Z(native.Memory)
    };
}

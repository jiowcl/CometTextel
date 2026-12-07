// CometTextel.NET - CometTextel API for .NET
// Copyright (c) 2026 Jiowcl. All rights reserved.

namespace CometTextel.NET.Core
{
    /// <summary>
    /// Kind of <c>+CMTI</c> / <c>+CDSI</c> storage indication.
    /// </summary>
    public enum InboundIndicationKind
    {
        /// <summary>New SMS stored in modem memory (<c>+CMTI</c>).</summary>
        MessageStored = 0,

        /// <summary>SMS-STATUS-REPORT stored in modem memory (<c>+CDSI</c>).</summary>
        StatusReportStored = 1
    }
}

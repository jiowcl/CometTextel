// CometTextel.NET - CometTextel API for .NET
// Copyright (c) 2026 Jiowcl. All rights reserved.

using System.Runtime.InteropServices;

namespace CometTextel.NET.Core.Native
{
    /// <summary>
    /// Blittable mirror of <c>ct_inbound_indication</c>.
    /// </summary>
    [StructLayout(LayoutKind.Sequential)]
    public struct CtInboundIndication
    {
        /// <summary>
        /// One of <c>ct_inbound_indication_kind</c>.
        /// </summary>
        public int Kind;

        /// <summary>
        /// Storage index from the indication line.
        /// </summary>
        public int Index;

        /// <summary>
        /// Storage memory name (for example SM / ME).
        /// </summary>
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 16)]
        public byte[] Memory;
    }
}
